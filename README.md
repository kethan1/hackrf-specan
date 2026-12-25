# HackRF Specan

A native spectrum analyzer for the [HackRF One](https://greatscottgadgets.com/hackrf/one).

- Sweeps up to 6 GHz in 0.74 s, or 0.49 s in fast mode
- Receives ranges of up to 15 MHz in real time, without gaps
- Averages every sample the HackRF delivers, not one FFT per tuning
- Live, average, max hold and min hold traces, density, waterfall, zoom, peak labels
- Several frequency ranges side by side
- Marks the bands of cellular networks, Wi-Fi, broadcast, aviation and others for the US and Europe, and scans only those if you like
- Rejects most of the carriers that the HackRF produces by itself
- Records at full resolution and plays back with seeking
- `specan-cli` for sweeping without a GUI

## Downloads

Every [build of `main`](https://github.com/kethan1/hackrf-specan/actions/workflows/build.yml?query=branch%3Amain) comes with packages, at the bottom of its page. GitHub only offers them to users who are logged in.

| System | |
| --- | --- |
| Linux | An AppImage for x86-64 and any distribution since about 2018 (glibc 2.28). Make it executable with `chmod +x` |
| Windows 10 and 11 | A folder with `hackrf-specan.exe` |
| macOS 13.3 and later | Disk images for Apple silicon and Intel. They are not signed, so allow the program under Privacy & Security after the first attempt |

## Building

You need CMake 3.21, a C++20 compiler, Qt 6.8, libhackrf and FFTW 3. On Ubuntu 26.04:

```sh
git submodule update --init
sudo apt install build-essential cmake pkg-config qt6-base-dev qt6-base-private-dev \
    qt6-shadertools-dev libhackrf-dev libfftw3-dev catch2

cmake -B build
cmake --build build -j"$(nproc)"
ctest --test-dir build
```

| Option | Default | |
| --- | --- | --- |
| `SPECAN_BUILD_GUI` | `ON` | Without it, Qt is not needed |
| `SPECAN_BUILD_TESTS` | `ON` | Without it, Catch2 is not needed |
| `SPECAN_BUILD_BENCH` | `OFF` | Builds `specan-bench` |
| `SPECAN_SANITIZE` | | For example `thread` or `address,undefined` |

[`extern/specan/packaging`](https://github.com/kethan1/specan/tree/main/packaging) has the scripts that build the packages for all systems.

## Usage

```sh
./build/hackrf-specan
./build/specan-cli --range 2.4G:2.5G --bin-width 100k --sweeps 10 > sweep.csv
./build/specan-cli --bands cellular --sweeps 10 > cellular.csv
```

Both take `--simulate` to run without a HackRF.

Recordings go to `HackRF Specan` in your documents folder. Open one from the toolbar, with `hackrf-specan FILE`, or with `specan-cli --play FILE`.

Scroll to zoom, drag to pan, and double-click to see everything again.

If you have no permission to use the HackRF, install the udev rules (`sudo apt install libhackrf0`) and plug it in again.

## Code

Each layer only uses the ones below it.

| Directory | |
| --- | --- |
| `src/ui`, `src/cli` | The two programs |
| `src/engine` | Threads, radio supervision |
| `src/device` | HackRF and simulated radio |
| `src/core` | Sweep planning and assembly |
| `extern/specan` | Signal processing, display, recordings and most of the window, [shared](https://github.com/kethan1/specan) with [bladeRF-specan](https://github.com/kethan1/bladeRF-specan) |

Run `./format.sh` before you commit.

## Acknowledgements

Inspired by [hackrf_sweep](https://github.com/greatscottgadgets/hackrf) and [hackrf-spectrum-analyzer](https://github.com/pavsa/hackrf-spectrum-analyzer). Built with [Qt](https://www.qt.io) and [FFTW](https://www.fftw.org).
