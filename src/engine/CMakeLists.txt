add_library(hackrf-engine STATIC
  engine.cpp
  processing_thread.cpp
  radio_supervisor.cpp
)
specan_configure_target(hackrf-engine)
target_link_libraries(hackrf-engine PUBLIC hackrf-device)
