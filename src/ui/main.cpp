#include "device/hackrf_radio.hpp"
#include "device/simulated_radio.hpp"
#include "specan/ui/application.hpp"
#include "ui/hackrf_receiver.hpp"

int main(int argc, char* argv[]) {
    using namespace specan;

    const auto make_receiver = [](SpectrumConsumer& consumer, const QSettings& store,
                                  const QCommandLineParser& arguments) {
        const RadioFactory open_radio = arguments.isSet(ui::SIMULATE_OPTION)
                                            ? RadioFactory([] { return make_simulated_radio(); })
                                            : open_hackrf;
        return std::make_unique<ui::HackrfReceiver>(open_radio, ui::load_radio_settings(store),
                                                    consumer);
    };
    return ui::run(argc, argv,
                   {.name = "hackrf-specan",
                    .title = "HackRF Specan",
                    .version = SPECAN_VERSION,
                    .description = "Spectrum analyzer for the HackRF One.",
                    .options = {},
                    .make_receiver = make_receiver});
}
