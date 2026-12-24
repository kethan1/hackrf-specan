add_library(hackrf-ui STATIC
  gain_panel.cpp
  hackrf_receiver.cpp
  radio_settings.cpp
  sweep_panel.cpp
)
specan_configure_target(hackrf-ui)
set_target_properties(hackrf-ui PROPERTIES AUTOMOC ON)
target_link_libraries(hackrf-ui PUBLIC hackrf-engine specan::ui)

add_executable(${PROJECT_NAME} main.cpp)
specan_configure_target(${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
target_compile_definitions(${PROJECT_NAME} PRIVATE SPECAN_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE hackrf-ui)
install(TARGETS ${PROJECT_NAME})
