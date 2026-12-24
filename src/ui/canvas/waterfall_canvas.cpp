#include "ui/canvas/waterfall_canvas.hpp"

#include <algorithm>
#include <array>

namespace specan::ui {
namespace {

constexpr std::size_t HISTORY = 0;
constexpr std::size_t PALETTE = 1;
constexpr int HISTORY_ROWS = WaterfallHistory::HISTORY_ROWS;

// Mirrors the block in waterfall.frag.
struct alignas(16) Uniforms {
    std::array<float, 4> background;
    float bottom_db;
    float top_db;
    std::int32_t columns;
    std::int32_t visible_rows;
    std::int32_t stored_rows;
    std::int32_t newest_row;
    std::int32_t history_rows;
};

} // namespace

WaterfallCanvas::WaterfallCanvas(QWidget* parent)
    : ShaderCanvas("waterfall.frag", {QRhiTexture::R8, QRhiTexture::RGBA8}, sizeof(Uniforms),
                   parent) {}

void WaterfallCanvas::set_frame(const DisplayFrame* frame) {
    frame_ = frame;
    if (frame == nullptr) {
        // The next frame may come from another source, whose rows are counted separately.
        uploaded_generation_ = 0;
        uploaded_rows_ = 0;
    }
    update();
}

void WaterfallCanvas::set_levels(const LevelRange& levels) {
    levels_ = levels;
    update();
}

void WaterfallCanvas::set_palette(Palette palette) {
    palette_ = palette;
    palette_is_uploaded_ = false;
    update();
}

void WaterfallCanvas::forget_textures() {
    uploaded_rows_ = 0;
    uploaded_generation_ = 0;
    palette_is_uploaded_ = false;
}

void WaterfallCanvas::prepare(QRhiResourceUpdateBatch& updates) {
    if (!palette_is_uploaded_) {
        const QImage image = render_palette(palette_);
        resize_texture(PALETTE, image.size());
        updates.uploadTexture(&texture(PALETTE), image);
        // What has not been recorded yet looks like silence.
        background_ = image.pixelColor(0, 0);
        palette_is_uploaded_ = true;
    }
    if (frame_ != nullptr) {
        upload_new_rows(updates);
    }

    const int visible_rows = std::clamp(height(), 1, HISTORY_ROWS);
    const Uniforms uniforms{
        .background = {background_.redF(), background_.greenF(), background_.blueF(), 1.0F},
        .bottom_db = static_cast<float>(levels_.bottom_db),
        .top_db = static_cast<float>(levels_.top_db),
        .columns = texture(HISTORY).pixelSize().width(),
        .visible_rows = visible_rows,
        .stored_rows = static_cast<int>(std::min<std::uint64_t>(uploaded_rows_, HISTORY_ROWS)),
        .newest_row = static_cast<int>((uploaded_rows_ + HISTORY_ROWS - 1) % HISTORY_ROWS),
        .history_rows = HISTORY_ROWS,
    };
    upload_uniforms(updates, &uniforms);
}

void WaterfallCanvas::upload_new_rows(QRhiResourceUpdateBatch& updates) {
    const WaterfallImage& image = frame_->waterfall;
    const auto columns = static_cast<int>(image.columns);
    if (columns == 0) {
        return;
    }
    if (image.generation != uploaded_generation_) {
        resize_texture(HISTORY, QSize(columns, HISTORY_ROWS));
        uploaded_generation_ = image.generation;
        uploaded_rows_ = 0;
    }

    const std::uint64_t kept = std::min<std::uint64_t>(image.row_count, HISTORY_ROWS);
    std::uint64_t row = std::max(uploaded_rows_, image.row_count - kept);
    while (row < image.row_count) {
        const auto first = static_cast<int>(row % HISTORY_ROWS);
        const auto count = static_cast<int>(std::min<std::uint64_t>(
            image.row_count - row, static_cast<std::uint64_t>(HISTORY_ROWS - first)));

        QRhiTextureSubresourceUploadDescription upload(
            image.levels.data() + static_cast<std::ptrdiff_t>(first) * columns,
            static_cast<quint32>(count * columns));
        upload.setDataStride(static_cast<quint32>(columns));
        upload.setSourceSize(QSize(columns, count));
        upload.setDestinationTopLeft(QPoint(0, first));
        updates.uploadTexture(&texture(HISTORY),
                              QRhiTextureUploadDescription(QRhiTextureUploadEntry(0, 0, upload)));
        row += static_cast<std::uint64_t>(count);
    }
    uploaded_rows_ = image.row_count;
}

} // namespace specan::ui
