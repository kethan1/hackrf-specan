find_package(Threads REQUIRED)
pkg_check_modules(HACKRF REQUIRED IMPORTED_TARGET libhackrf)

add_library(hackrf-device STATIC
  gain_settings.cpp
  hackrf_radio.cpp
  signal_scene.cpp
  simulated_radio.cpp
)
specan_configure_target(hackrf-device)
target_link_libraries(hackrf-device
  PUBLIC hackrf-core Threads::Threads
  PRIVATE PkgConfig::HACKRF
)
