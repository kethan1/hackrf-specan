find_package(Threads REQUIRED)

add_library(specan-recording STATIC
  format.cpp
  player.cpp
  reader.cpp
  recorder.cpp
  recording_tap.cpp
)
specan_configure_target(specan-recording)
target_link_libraries(specan-recording PUBLIC specan-core Threads::Threads)
