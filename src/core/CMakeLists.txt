include(CheckCXXSourceCompiles)

add_library(specan-core STATIC
  acquisition/spectrum_assembler.cpp
  acquisition/sweep_block.cpp
  bandplan/band_plan.cpp
  dsp/fft.cpp
  dsp/kernels.cpp
  dsp/welch.cpp
  dsp/window.cpp
  filter/spur_filter.cpp
  plan/spectrum_layout.cpp
  plan/sweep_plan.cpp
  text/frequency_text.cpp
)
specan_configure_target(specan-core)
target_link_libraries(specan-core PRIVATE PkgConfig::FFTW3F)

check_cxx_source_compiles("
  __attribute__((target_clones(\"arch=haswell\", \"default\"))) int f(int x) { return x + 1; }
  int main(int argc, char**) { return f(argc); }"
  SPECAN_HAS_TARGET_CLONES)

if (NOT MSVC)
  set_source_files_properties(dsp/kernels.cpp PROPERTIES COMPILE_OPTIONS "-O3;-ffast-math")
endif()

# Sanitizer runtimes are not ready yet when the loader resolves cloned functions.
if (SPECAN_HAS_TARGET_CLONES AND NOT SPECAN_SANITIZE)
  target_compile_definitions(specan-core PRIVATE SPECAN_MULTIARCH)
endif()
