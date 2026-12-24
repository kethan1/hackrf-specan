find_package(Catch2 3 REQUIRED)
include(Catch)

add_executable(core-tests
  core/spectrum_assembler_test.cpp
  core/sweep_plan_test.cpp
  core/welch_test.cpp
  core/window_test.cpp
)
specan_configure_target(core-tests)
target_include_directories(core-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(core-tests PRIVATE specan-core Catch2::Catch2WithMain)

catch_discover_tests(core-tests)

add_executable(device-tests
  device/simulated_radio_test.cpp
)
specan_configure_target(device-tests)
target_include_directories(device-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(device-tests PRIVATE specan-device Catch2::Catch2WithMain)

catch_discover_tests(device-tests)
