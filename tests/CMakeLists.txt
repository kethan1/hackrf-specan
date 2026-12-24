include(SpecanTests)

specan_add_tests(hackrf-core-tests
  SOURCES
    core/band_scan_test.cpp
    core/spectrum_assembler_test.cpp
    core/sweep_plan_test.cpp
  LIBRARIES hackrf-core
)
target_include_directories(hackrf-core-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

specan_add_tests(hackrf-device-tests
  SOURCES device/simulated_radio_test.cpp
  LIBRARIES hackrf-device
)

specan_add_tests(hackrf-engine-tests
  SOURCES
    engine/engine_test.cpp
    engine/spsc_ring_test.cpp
  LIBRARIES hackrf-engine
)

specan_add_tests(specan-cli-tests
  SOURCES cli/options_test.cpp
  LIBRARIES specan-cli-options
)

if (SPECAN_BUILD_GUI)
  specan_add_tests(hackrf-ui-tests
    SOURCES
      ui/panel_test.cpp
      ui/radio_settings_test.cpp
      ui/session_test.cpp
    LIBRARIES hackrf-ui
    ENVIRONMENT QT_QPA_PLATFORM=offscreen
  )
endif()
