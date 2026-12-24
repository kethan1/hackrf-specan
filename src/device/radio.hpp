#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>

#include "core/plan/sweep_plan.hpp"
#include "device/gain_settings.hpp"

namespace specan {

struct RadioInfo {
    std::string model;
    std::string firmware;
    std::string serial;
};

class RadioError : public std::runtime_error {
  public:
    enum class Kind {
        not_found,
        access_denied,
        failed,
    };

    RadioError(Kind kind, const std::string& message) : std::runtime_error(message), kind_(kind) {}

    [[nodiscard]] Kind kind() const noexcept {
        return kind_;
    }

  private:
    Kind kind_;
};

class TransferSink {
  public:
    virtual ~TransferSink() = default;

    // Runs on the driver's thread, which cannot receive anything else in the meantime.
    virtual void on_transfer(std::span<const std::byte> transfer) noexcept = 0;
};

// An open receiver. Every function may block on the hardware and throws RadioError if it fails.
class Radio {
  public:
    static constexpr std::size_t MAX_TRANSFER_BYTES = 262'144;

    virtual ~Radio() = default;

    [[nodiscard]] virtual RadioInfo info() const = 0;
    virtual void set_gain(const GainSettings& gain) = 0;

    virtual void start(const SweepPlan& plan, TransferSink& sink) = 0;
    // Once this returns, the sink is no longer called.
    virtual void stop() = 0;
    [[nodiscard]] virtual bool is_streaming() const = 0;

    // Reboots the receiver. It has to be opened again afterwards.
    virtual void reset() = 0;
};

using RadioFactory = std::function<std::unique_ptr<Radio>()>;

} // namespace specan
