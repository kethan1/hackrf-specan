add_library(hackrf-core STATIC
  acquisition/spectrum_assembler.cpp
  acquisition/sweep_block.cpp
  plan/sweep_plan.cpp
)
specan_configure_target(hackrf-core)
target_link_libraries(hackrf-core PUBLIC specan::core)
