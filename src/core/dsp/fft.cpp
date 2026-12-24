#include "core/dsp/fft.hpp"

#include <fftw3.h>

#include <mutex>
#include <new>
#include <stdexcept>

namespace specan {
namespace {

// Measuring finds plans up to twice as fast as estimating, but its cost grows with the size.
constexpr double PLANNING_LIMIT_SECONDS = 0.2;

// Everything in FFTW except executing a plan shares global state.
std::mutex& planner_mutex() {
    static std::mutex mutex;
    return mutex;
}

struct FftwDeleter {
    void operator()(fftwf_complex* buffer) const {
        fftwf_free(buffer);
    }
};
using Buffer = std::unique_ptr<fftwf_complex[], FftwDeleter>;

Buffer allocate(std::size_t size) {
    Buffer buffer(fftwf_alloc_complex(size));
    if (!buffer) {
        throw std::bad_alloc();
    }
    return buffer;
}

} // namespace

struct Fft::Plan {
    Plan(std::size_t size, FftDirection direction) : input(allocate(size)), output(allocate(size)) {
        const std::lock_guard lock(planner_mutex());
        fftwf_set_timelimit(PLANNING_LIMIT_SECONDS);
        handle =
            fftwf_plan_dft_1d(static_cast<int>(size), input.get(), output.get(),
                              direction == FftDirection::forward ? FFTW_FORWARD : FFTW_BACKWARD,
                              FFTW_MEASURE | FFTW_DESTROY_INPUT);
        if (handle == nullptr) {
            throw std::runtime_error("FFTW could not plan the transform");
        }
    }

    ~Plan() {
        const std::lock_guard lock(planner_mutex());
        fftwf_destroy_plan(handle);
    }

    Plan(const Plan&) = delete;
    Plan& operator=(const Plan&) = delete;

    Buffer input;
    Buffer output;
    fftwf_plan handle = nullptr;
};

Fft::Fft(std::size_t size, FftDirection direction)
    : size_(size), plan_(std::make_unique<Plan>(size, direction)) {}

Fft::~Fft() = default;
Fft::Fft(Fft&&) noexcept = default;
Fft& Fft::operator=(Fft&&) noexcept = default;

std::span<std::complex<float>> Fft::input() noexcept {
    return {reinterpret_cast<std::complex<float>*>(plan_->input.get()), size_};
}

std::span<const std::complex<float>> Fft::output() const noexcept {
    return {reinterpret_cast<const std::complex<float>*>(plan_->output.get()), size_};
}

void Fft::execute() noexcept {
    fftwf_execute(plan_->handle);
}

} // namespace specan
