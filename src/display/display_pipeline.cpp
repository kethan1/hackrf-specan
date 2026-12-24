#include "display/display_pipeline.hpp"

#include <algorithm>
#include <utility>

#include "core/dsp/kernels.hpp"
#include "display/noise_floor.hpp"
#include "display/peak_finder.hpp"

namespace specan {
namespace {

// Slightly shorter than a frame at 60 Hz, so that no frame has to wait for the one after.
constexpr std::chrono::milliseconds PUBLISH_INTERVAL{15};

constexpr std::size_t MAX_PEAKS = 8;
constexpr float PEAK_EXCURSION_DB = 6.0F;

} // namespace

DisplayPipeline::DisplayPipeline(std::function<void()> on_frame) : on_frame_(std::move(on_frame)) {}

void DisplayPipeline::apply(const DisplaySettings& settings) {
    const std::lock_guard lock(pending_mutex_);
    pending_settings_ = settings;
}

void DisplayPipeline::restart_traces() {
    const std::lock_guard lock(pending_mutex_);
    pending_restart_ = true;
}

const DisplayFrame* DisplayPipeline::take_frame() noexcept {
    return frames_.update() ? &frames_.front() : nullptr;
}

void DisplayPipeline::begin(std::shared_ptr<const SpectrumLayout> layout) {
    adopt_settings();
    if (layout == layout_) {
        return;
    }
    layout_ = std::move(layout);
    reset_spur_filter();
    traces_.resize(layout_->bin_count);
    waterfall_.resize(layout_->bin_count);
    rebuild_view();
}

void DisplayPipeline::update(std::uint32_t first_bin, std::span<const float> power) {
    if (settings_.frozen) {
        return;
    }
    if (spur_filter_) {
        power = spur_filter_->apply(first_bin, power);
    }
    traces_.update(first_bin, power);
    waterfall_.update(first_bin, power);

    const BinRange bins{first_bin, first_bin + power.size()};
    changed_bins_ = changed_bins_.size() == 0 ? bins
                                              : BinRange{std::min(changed_bins_.first, bins.first),
                                                         std::max(changed_bins_.last, bins.last)};
}

void DisplayPipeline::end_sweep(TimePoint time) {
    if (settings_.frozen) {
        return;
    }
    if (spur_filter_) {
        spur_filter_->end_sweep();
    }
    traces_.end_sweep();
    waterfall_.end_sweep(time);
}

void DisplayPipeline::flush(TimePoint /*time*/) {
    adopt_settings();

    const auto now = Clock::now();
    const bool has_news = changed_bins_.size() > 0 && now - last_publish_ >= PUBLISH_INTERVAL;
    if (layout_ && (must_publish_ || has_news)) {
        last_publish_ = now;
        publish();
    }
}

void DisplayPipeline::adopt_settings() {
    std::optional<DisplaySettings> settings;
    bool restart = false;
    {
        const std::lock_guard lock(pending_mutex_);
        settings = std::exchange(pending_settings_, std::nullopt);
        restart = std::exchange(pending_restart_, false);
    }

    if (restart) {
        traces_.restart();
        redraw();
    }
    if (!settings) {
        return;
    }
    const bool same_view =
        settings->viewport == settings_.viewport && settings->traces == settings_.traces;
    const bool same_filter = settings->reject_spurs == settings_.reject_spurs;
    settings_ = *settings;

    if (!same_filter) {
        reset_spur_filter();
        traces_.restart();
    }
    traces_.select(settings_.traces);
    traces_.set_average_length(settings_.average_length);
    waterfall_.set_interval(std::chrono::duration_cast<WaterfallHistory::Clock::duration>(
        std::chrono::duration<double>(1.0 / settings_.waterfall_rows_per_second)));
    same_view ? redraw() : rebuild_view();
}

void DisplayPipeline::reset_spur_filter() {
    spur_filter_.reset();
    if (settings_.reject_spurs && layout_) {
        spur_filter_.emplace(*layout_);
    }
}

void DisplayPipeline::rebuild_view() {
    if (!layout_) {
        return;
    }
    view_ = ColumnReducer(*layout_, settings_.viewport);
    waterfall_.set_view(view_);

    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        columns_[n].resize(settings_.traces[n] ? view_.columns() : 0);
    }
    redraw();
}

void DisplayPipeline::redraw() {
    if (layout_) {
        changed_bins_ = {0, layout_->bin_count};
        must_publish_ = true;
    }
}

void DisplayPipeline::reduce_changed_columns() {
    const BinRange columns = view_.columns_showing(changed_bins_);
    changed_bins_ = {0, 0};
    if (columns.first >= columns.last) {
        return;
    }

    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        if (!settings_.traces[n]) {
            continue;
        }
        const auto kind = static_cast<TraceKind>(n);
        view_.reduce(traces_.power(kind),
                     kind == TraceKind::min_hold ? Extreme::minimum : Extreme::maximum, columns,
                     columns_[n]);
        const auto changed = std::span(columns_[n]).subspan(columns.first, columns.size());
        kernels::to_decibels(changed, changed);
    }
}

void DisplayPipeline::publish() {
    must_publish_ = false;
    reduce_changed_columns();

    DisplayFrame& frame = frames_.back();
    frame.layout = layout_;
    frame.viewport = settings_.viewport;
    frame.traces = columns_;
    frame.peaks = find_peaks();
    frame.noise_floor_db = estimate_noise_floor(columns_[static_cast<std::size_t>(choose_trace(
        {TraceKind::live, TraceKind::average, TraceKind::max_hold, TraceKind::min_hold}))]);
    waterfall_.draw(frame.waterfall);
    frames_.publish();

    if (on_frame_) {
        on_frame_();
    }
}

TraceKind DisplayPipeline::choose_trace(std::initializer_list<TraceKind> preferred) const {
    const auto* const found = std::ranges::find_if(preferred, [this](TraceKind kind) {
        return settings_.traces[static_cast<std::size_t>(kind)];
    });
    return found == preferred.end() ? TraceKind::live : *found;
}

std::vector<Peak> DisplayPipeline::find_peaks() const {
    // Bursts come and go in the live trace faster than anyone can read.
    const TraceKind source = choose_trace({TraceKind::max_hold, TraceKind::average});
    const DisplayFrame::Trace& levels = columns_[static_cast<std::size_t>(source)];

    std::vector<Peak> peaks;
    for (const PeakColumn& peak : specan::find_peaks(levels, MAX_PEAKS, PEAK_EXCURSION_DB)) {
        const BinRange bins = view_.bins(peak.column);
        const auto power = traces_.power(source).subspan(bins.first, bins.size());
        const auto strongest = std::ranges::max_element(power) - power.begin();
        peaks.push_back({layout_->frequency_at(static_cast<double>(bins.first) +
                                               static_cast<double>(strongest)),
                         peak.level_db});
    }
    return peaks;
}

} // namespace specan
