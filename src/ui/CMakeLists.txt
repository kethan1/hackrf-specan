add_library(hackrf-ui STATIC
  gain_panel.cpp
  hackrf_receiver.cpp
  radio_settings.cpp
  sweep_panel.cpp
)
specan_configure_target(hackrf-ui)
set_target_properties(hackrf-ui PROPERTIES AUTOMOC ON)
target_link_libraries(hackrf-ui PUBLIC hackrf-engine specan::ui)

specan_add_program(${PROJECT_NAME}
  TITLE "HackRF Specan"
  COMMENT "Spectrum analyzer for the HackRF One"
  SOURCES main.cpp
  LIBRARIES hackrf-ui
)
