set(QT_COMPONENTS Core Gui Widgets)
find_package(Qt6 REQUIRED COMPONENTS ${QT_COMPONENTS})
pkg_check_modules(HACKRF REQUIRED IMPORTED_TARGET libhackrf libusb-1.0)

add_executable(${PROJECT_NAME}
  dataset_spectrum.cpp
  hackrf_controller.cpp
  hackrf_gain_state.cpp
  main.cpp
  main_window.cpp
  thermal_color_map.cpp
  usb_hotplug_watcher.cpp
  waterfall_raster_data.cpp
)
set_target_properties(${PROJECT_NAME} PROPERTIES
  AUTOMOC ON
  RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}
)
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(${PROJECT_NAME} PRIVATE hackrf_sweeper qwt Qt6::Widgets PkgConfig::HACKRF)
