#include "cli/csv_writer.hpp"

#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <iterator>

#include "core/plan/radio_timing.hpp"
#include "specan/core/dsp/kernels.hpp"

namespace specan::cli {
namespace {

std::string timestamp(std::chrono::system_clock::time_point time_point) {
    using namespace std::chrono;
    const auto now = floor<microseconds>(time_point);
    const auto second = floor<seconds>(now);

    const std::time_t time = system_clock::to_time_t(second);
    const std::tm* const local = std::localtime(&time);
    return std::format("{:04}-{:02}-{:02}, {:02}:{:02}:{:02}.{:06}", local->tm_year + 1900,
                       local->tm_mon + 1, local->tm_mday, local->tm_hour, local->tm_min,
                       local->tm_sec, (now - second).count());
}

} // namespace

void CsvWriter::write(const SpectrumLayout& layout, std::uint32_t first_bin,
                      std::span<const float> power, std::chrono::system_clock::time_point time) {
    decibels_.resize(power.size());
    kernels::to_decibels(power, decibels_);

    const double start_hz = layout.frequency_at(first_bin);
    const double stop_hz = start_hz + static_cast<double>(power.size()) * layout.bin_width_hz;

    line_ = timestamp(time);
    std::format_to(std::back_inserter(line_), ", {:.0f}, {:.0f}, {:.2f}, {}", start_hz, stop_hz,
                   layout.bin_width_hz, std::lround(radio::SAMPLE_RATE_HZ / layout.bin_width_hz));
    for (const float value : decibels_) {
        std::format_to(std::back_inserter(line_), ", {:.2f}", value);
    }
    line_ += '\n';
    std::fwrite(line_.data(), 1, line_.size(), output_);
}

} // namespace specan::cli
