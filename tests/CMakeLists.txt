find_package(Catch2 3 REQUIRED)
include(Catch)

function(specan_add_tests name)
  cmake_parse_arguments(PARSE_ARGV 1 TEST "" "" "SOURCES;LIBRARIES;ENVIRONMENT")
  add_executable(${name} ${TEST_SOURCES})
  specan_configure_target(${name})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(${name} PRIVATE ${TEST_LIBRARIES} Catch2::Catch2WithMain)
  catch_discover_tests(${name} PROPERTIES ENVIRONMENT "${TEST_ENVIRONMENT}")
endfunction()

specan_add_tests(core-tests
  SOURCES
    core/band_plan_test.cpp
    core/frequency_text_test.cpp
    core/spectrum_assembler_test.cpp
    core/spur_filter_test.cpp
    core/sweep_plan_test.cpp
    core/welch_test.cpp
    core/window_test.cpp
  LIBRARIES specan-core
)

specan_add_tests(device-tests
  SOURCES device/simulated_radio_test.cpp
  LIBRARIES specan-device
)

specan_add_tests(display-tests
  SOURCES
    display/column_reducer_test.cpp
    display/display_pipeline_test.cpp
    display/noise_floor_test.cpp
    display/peak_finder_test.cpp
    display/spectrum_axis_test.cpp
    display/trace_set_test.cpp
    display/waterfall_history_test.cpp
  LIBRARIES specan-display
)

specan_add_tests(engine-tests
  SOURCES
    engine/engine_test.cpp
    engine/spsc_ring_test.cpp
  LIBRARIES specan-engine
)

specan_add_tests(recording-tests
  SOURCES
    recording/player_test.cpp
    recording/recorder_test.cpp
  LIBRARIES specan-recording
)

specan_add_tests(cli-tests
  SOURCES cli/options_test.cpp
  LIBRARIES specan-cli-options
)

if (SPECAN_BUILD_GUI)
  specan_add_tests(ui-tests
    SOURCES
      ui/panel_test.cpp
      ui/session_test.cpp
      ui/settings_test.cpp
      ui/theme_test.cpp
      ui/view_state_test.cpp
    LIBRARIES specan-ui
    ENVIRONMENT QT_QPA_PLATFORM=offscreen
  )
endif()
