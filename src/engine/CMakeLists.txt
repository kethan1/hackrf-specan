add_library(specan-engine STATIC
  engine.cpp
  processing_thread.cpp
  radio_supervisor.cpp
)
specan_configure_target(specan-engine)
target_link_libraries(specan-engine PUBLIC specan-device)
