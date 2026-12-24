find_package(Threads REQUIRED)
pkg_check_modules(HACKRF REQUIRED IMPORTED_TARGET libhackrf)

add_library(specan-device STATIC
  gain_settings.cpp
  hackrf_radio.cpp
  signal_scene.cpp
  simulated_radio.cpp
)
specan_configure_target(specan-device)
target_link_libraries(specan-device
  PUBLIC specan-core Threads::Threads
  PRIVATE PkgConfig::HACKRF
)
