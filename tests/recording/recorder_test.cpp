#include "recording/recorder.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <fstream>
#include <iterator>
#include <random>

#include "recording/reader.hpp"
#include "recording/recording_tap.hpp"
#include "support/recordings.hpp"
#include "support/signals.hpp"
#include "support/spectrum_recorder.hpp"
#include "support/temporary_directory.hpp"

using namespace specan;
using namespace specan::recording;
using namespace std::chrono_literals;
using Catch::Matchers::WithinAbs;

namespace {

std::vector<char> read_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

void write_file(const std::filesystem::path& path, std::span<const char> bytes) {
    std::ofstream(path, std::ios::binary)
        .write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void read_everything(const std::filesystem::path& path) {
    Reader reader(path);
    for (std::size_t chunk = 0; chunk < reader.chunk_count(); ++chunk) {
        test::SpectrumRecorder consumer;
        reader.read(chunk, consumer, {});
    }
}

} // namespace

TEST_CASE("a recording gives back what was recorded", "[recording]") {
    const test::TemporaryDirectory directory;
    const auto path = directory / "a.specan";
    test::make_recording(path, 30);

    Reader reader(path);
    CHECK(reader.length() == 2900ms);
    CHECK(std::chrono::system_clock::now() - reader.started_at() < 1min);
    REQUIRE(reader.chunk_count() == 30);
    CHECK(reader.layout_of(0)->bands.front().start_hz == 100e6);
    CHECK(reader.layout_of(0)->carrier_half_width == 2);

    const std::size_t chunk = reader.chunk_at(1200ms);
    CHECK(reader.time_of(chunk) == 1200ms);
    test::SpectrumRecorder consumer;
    reader.read(chunk, consumer, {});
    CHECK(consumer.sweeps == 1);
    REQUIRE(consumer.power.size() == 20);
    for (const float power : consumer.power) {
        CHECK_THAT(test::decibels(power), WithinAbs(-12.0, 0.26));
    }
}

TEST_CASE("changes of the layout are part of the recording", "[recording]") {
    const test::TemporaryDirectory directory;
    const auto path = directory / "a.specan";
    {
        Recorder recorder(path);
        recorder.begin(test::small_layout(100e6));
        test::record_sweeps(recorder, 0, 5);
        recorder.begin(test::small_layout(900e6));
        test::record_sweeps(recorder, 5, 5);
    }

    const Reader reader(path);
    REQUIRE(reader.chunk_count() == 10);
    CHECK(reader.layout_of(4)->bands.front().start_hz == 100e6);
    CHECK(reader.layout_of(5)->bands.front().start_hz == 900e6);
    CHECK(reader.layout_of(5) == reader.layout_of(9));
}

TEST_CASE("quick updates share a chunk", "[recording]") {
    const test::TemporaryDirectory directory;
    const auto path = directory / "a.specan";
    {
        Recorder recorder(path);
        recorder.begin(test::small_layout());
        for (int n = 0; n < 1000; ++n) {
            const auto time = test::RECORDING_START + n * 1ms;
            recorder.update(0, std::vector<float>(20, 0.1F));
            recorder.end_sweep(time);
            recorder.flush(time);
        }
    }

    Reader reader(path);
    CHECK(reader.chunk_count() < 50);
    test::SpectrumRecorder consumer;
    for (std::size_t chunk = 0; chunk < reader.chunk_count(); ++chunk) {
        reader.read(chunk, consumer, {});
    }
    CHECK(consumer.sweeps == 1000);
}

TEST_CASE("a recording that was cut off is readable up to there", "[recording]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "whole.specan", 10);
    const std::vector<char> bytes = read_file(directory / "whole.specan");

    write_file(directory / "cut.specan", std::span(bytes).first(bytes.size() - 7));
    CHECK(Reader(directory / "cut.specan").chunk_count() == 9);
    write_file(directory / "header.specan", std::span(bytes).first(HEADER_BYTES));
    CHECK_THROWS_AS(Reader(directory / "header.specan"), RecordingError);
}

TEST_CASE("files that are not recordings are refused", "[recording]") {
    const test::TemporaryDirectory directory;
    write_file(directory / "empty.specan", {});
    write_file(directory / "text.specan", std::vector<char>(1000, 'x'));

    CHECK_THROWS_AS(Reader(directory / "empty.specan"), RecordingError);
    CHECK_THROWS_AS(Reader(directory / "text.specan"), RecordingError);
    CHECK_THROWS_AS(Reader(directory / "missing.specan"), RecordingError);
    CHECK_THROWS_AS(Recorder(directory / "missing/a.specan"), RecordingError);
}

TEST_CASE("damage is noticed or harmless", "[recording]") {
    const test::TemporaryDirectory directory;
    test::make_recording(directory / "whole.specan", 10);
    const std::vector<char> original = read_file(directory / "whole.specan");
    const auto path = directory / "damaged.specan";

    std::mt19937 random(1);
    int noticed = 0;
    for (int round = 0; round < 500; ++round) {
        std::vector<char> bytes = original;
        for (int n = 0; n < 3; ++n) {
            bytes[random() % bytes.size()] = static_cast<char>(random());
        }
        write_file(path, bytes);
        try {
            read_everything(path);
        } catch (const RecordingError&) {
            ++noticed;
        }
    }
    CHECK(noticed > 100);
}

TEST_CASE("a tap records from the moment it is told to", "[recording]") {
    const test::TemporaryDirectory directory;
    test::SpectrumRecorder consumer;
    RecordingTap tap(consumer);
    const auto sweep = [&tap](int n) {
        const auto time = test::RECORDING_START + n * 100ms;
        tap.update(0, std::vector<float>(20, 0.5F));
        tap.end_sweep(time);
        tap.flush(time);
    };

    tap.begin(test::small_layout());
    sweep(0);
    CHECK_FALSE(tap.status().has_value());

    tap.start(directory / "a.specan");
    sweep(1);
    sweep(2);
    CHECK(tap.status()->length == 100ms);
    tap.stop();
    sweep(3);

    CHECK_FALSE(tap.status().has_value());
    CHECK(consumer.sweeps == 4);
    CHECK(Reader(directory / "a.specan").chunk_count() == 2);
}
