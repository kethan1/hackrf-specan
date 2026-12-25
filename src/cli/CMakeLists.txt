add_library(specan-cli-options STATIC options.cpp)
specan_configure_target(specan-cli-options)
target_link_libraries(specan-cli-options PUBLIC hackrf-device)

add_executable(specan-cli csv_writer.cpp main.cpp sweep_printer.cpp)
specan_configure_target(specan-cli)
set_target_properties(specan-cli PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
target_link_libraries(specan-cli PRIVATE specan-cli-options hackrf-engine specan::recording)
install(TARGETS specan-cli RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
