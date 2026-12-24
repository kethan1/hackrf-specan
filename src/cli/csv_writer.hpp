#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include "specan/core/spectrum/spectrum_layout.hpp"

namespace specan::cli {

// Prints one line per run of bins, laid out like the output of hackrf_sweep.
class CsvWriter {
  public:
    explicit CsvWriter(std::FILE* output) : output_(output) {}

    void write(const SpectrumLayout& layout, std::uint32_t first_bin, std::span<const float> power,
               std::chrono::system_clock::time_point time);

  private:
    std::FILE* output_;
    std::vector<float> decibels_;
    std::string line_;
};

} // namespace specan::cli
