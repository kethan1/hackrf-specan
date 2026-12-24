#include <QApplication>
#include <QCommandLineParser>

#include "device/hackrf_radio.hpp"
#include "device/simulated_radio.hpp"
#include "ui/main_window.hpp"
#include "ui/theme/theme.hpp"

int main(int argc, char* argv[]) {
    using namespace specan;

    QApplication app(argc, argv);
    QApplication::setOrganizationName("hackrf-specan");
    QApplication::setApplicationName("hackrf-specan");
    QApplication::setApplicationVersion(SPECAN_VERSION);
    ui::apply_theme();

    const QCommandLineOption simulate(
        "simulate", QCoreApplication::translate("main", "Use a simulated HackRF."));
    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "Spectrum analyzer for the HackRF One."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(simulate);
    parser.addPositionalArgument(
        "recording", QCoreApplication::translate("main", "Recording to open."), "[recording]");
    parser.process(app);

    const RadioFactory open_radio = parser.isSet(simulate)
                                        ? RadioFactory([] { return make_simulated_radio(); })
                                        : RadioFactory(open_hackrf);

    QSettings store;
    ui::MainWindow window(open_radio, ui::load_settings(store));
    window.resize(1280, 800);
    window.showMaximized();
    if (!parser.positionalArguments().isEmpty()) {
        window.open_recording(parser.positionalArguments().first());
    }

    const int result = QApplication::exec();
    ui::save_settings(store, window.settings());
    return result;
}
