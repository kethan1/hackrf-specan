add_executable(specan-bench signal_path.cpp)
specan_configure_target(specan-bench)
target_link_libraries(specan-bench PRIVATE hackrf-core specan::display)
