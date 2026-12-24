add_library(specan-display STATIC
  column_reducer.cpp
  display_pipeline.cpp
  noise_floor.cpp
  peak_finder.cpp
  spectrum_axis.cpp
  trace_set.cpp
  waterfall_history.cpp
)
specan_configure_target(specan-display)
target_link_libraries(specan-display PUBLIC specan-core)
