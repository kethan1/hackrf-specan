#include "device/hackrf_radio.hpp"

#include <hackrf.h>

#include <array>
#include <cstdio>
#include <string_view>

#include "core/plan/radio_timing.hpp"

namespace specan {
namespace {

static_assert(BYTES_PER_BLOCK == radio::BLOCK_BYTES);
static_assert(MAX_SWEEP_RANGES == radio::SWEEP_RANGE_LIMIT);

void check(int result, std::string_view action) {
    if (result != HACKRF_SUCCESS) {
        throw RadioError(RadioError::Kind::failed,
                         "Could not " + std::string(action) + ": " +
                             hackrf_error_name(static_cast<hackrf_error>(result)));
    }
}

// Keeps libhackrf initialized from its first use until the process ends.
void ensure_library() {
    static const struct Library {
        Library() {
            check(hackrf_init(), "initialize libhackrf");
        }
        ~Library() {
            hackrf_exit();
        }
    } library;
}

struct DeviceListDeleter {
    void operator()(hackrf_device_list_t* list) const {
        hackrf_device_list_free(list);
    }
};

struct DeviceDeleter {
    void operator()(hackrf_device* device) const {
        hackrf_close(device);
    }
};
using DeviceHandle = std::unique_ptr<hackrf_device, DeviceDeleter>;

// libhackrf says "not found" for a device that it is not allowed to open, but still lists it.
bool is_any_connected() {
    const std::unique_ptr<hackrf_device_list_t, DeviceListDeleter> list(hackrf_device_list());
    return list && list->devicecount > 0;
}

DeviceHandle open_first_device() {
    ensure_library();

    hackrf_device* device = nullptr;
    const int result = hackrf_open(&device);
    if (result == HACKRF_ERROR_NOT_FOUND) {
        if (is_any_connected()) {
            throw RadioError(RadioError::Kind::access_denied,
                             "No permission to use the HackRF. Install libhackrf's udev rules, "
                             "then unplug it and plug it in again.");
        }
        throw RadioError(RadioError::Kind::not_found, "No HackRF is connected.");
    }
    check(result, "open the HackRF");
    return DeviceHandle(device);
}

RadioInfo read_info(hackrf_device* device) {
    RadioInfo info;

    std::uint8_t board_id = BOARD_ID_UNDETECTED;
    check(hackrf_board_id_read(device, &board_id), "identify the HackRF");
    info.model = hackrf_board_id_name(static_cast<hackrf_board_id>(board_id));

    std::array<char, 255> version{};
    check(hackrf_version_string_read(device, version.data(), version.size() - 1),
          "read the firmware version");
    info.firmware = version.data();

    read_partid_serialno_t identity{};
    check(hackrf_board_partid_serialno_read(device, &identity), "read the serial number");
    std::array<char, 33> serial{};
    std::snprintf(serial.data(), serial.size(), "%08x%08x%08x%08x", identity.serial_no[0],
                  identity.serial_no[1], identity.serial_no[2], identity.serial_no[3]);
    info.serial = serial.data();

    return info;
}

class HackRfRadio final : public Radio {
  public:
    HackRfRadio() : device_(open_first_device()), info_(read_info(device_.get())) {}

    [[nodiscard]] RadioInfo info() const override {
        return info_;
    }

    void set_gain(const GainSettings& gain) override {
        const GainSettings supported = gain.supported();
        check(hackrf_set_amp_enable(device_.get(), supported.amp ? 1 : 0), "switch the amplifier");
        check(hackrf_set_antenna_enable(device_.get(), supported.antenna_power ? 1 : 0),
              "switch the antenna power");
        check(hackrf_set_lna_gain(device_.get(), static_cast<std::uint32_t>(supported.lna_db)),
              "set the LNA gain");
        check(hackrf_set_vga_gain(device_.get(), static_cast<std::uint32_t>(supported.vga_db)),
              "set the VGA gain");
    }

    void start(const SweepPlan& plan, TransferSink& sink) override {
        check(hackrf_set_sample_rate_manual(device_.get(), radio::SAMPLE_RATE_HZ, 1),
              "set the sample rate");
        check(hackrf_set_baseband_filter_bandwidth(device_.get(), radio::BASEBAND_FILTER_HZ),
              "set the baseband filter");

        if (plan.hops) {
            request_sweep(*plan.hops, plan.dwell_blocks);
            check(hackrf_start_rx_sweep(device_.get(), &HackRfRadio::on_transfer, &sink),
                  "start the sweep");
        } else {
            check(hackrf_set_freq(device_.get(), plan.center_hz), "tune the HackRF");
            check(hackrf_start_rx(device_.get(), &HackRfRadio::on_transfer, &sink),
                  "start receiving");
        }
    }

    void stop() override {
        check(hackrf_stop_rx(device_.get()), "stop receiving");
    }

    [[nodiscard]] bool is_streaming() const override {
        return hackrf_is_streaming(device_.get()) == HACKRF_TRUE;
    }

    void reset() override {
        check(hackrf_reset(device_.get()), "reset the HackRF");
    }

  private:
    void request_sweep(const HopSequence& hops, std::uint32_t dwell_blocks) {
        std::vector<std::uint16_t> frequencies;
        for (const HopSequence::Range& range : hops.ranges) {
            frequencies.push_back(range.start_mhz);
            frequencies.push_back(range.stop_mhz);
        }
        check(hackrf_init_sweep(device_.get(), frequencies.data(),
                                static_cast<int>(hops.ranges.size()),
                                dwell_blocks * BYTES_PER_BLOCK, hops.step_width_hz,
                                hops.lo_offset_hz, hops.interleaved ? INTERLEAVED : LINEAR),
              "set up the sweep");
    }

    static int on_transfer(hackrf_transfer* transfer) {
        static_cast<TransferSink*>(transfer->rx_ctx)
            ->on_transfer(std::as_bytes(
                std::span(transfer->buffer, static_cast<std::size_t>(transfer->valid_length))));
        return 0;
    }

    DeviceHandle device_;
    RadioInfo info_;
};

} // namespace

std::unique_ptr<Radio> open_hackrf() {
    return std::make_unique<HackRfRadio>();
}

} // namespace specan
