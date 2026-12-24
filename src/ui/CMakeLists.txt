# QRhiWidget is public, but the QRhi classes it hands out are only declared in private headers.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Gui GuiPrivate ShaderTools Widgets)

add_library(specan-ui STATIC
  canvas/palette.cpp
  canvas/shader_canvas.cpp
  canvas/spectrum_canvas.cpp
  canvas/waterfall_canvas.cpp
  main_window.cpp
  panels/band_panel.cpp
  panels/display_panel.cpp
  panels/frequency_edit.cpp
  panels/gain_panel.cpp
  panels/range_list.cpp
  panels/section.cpp
  panels/sweep_panel.cpp
  plot/playback_bar.cpp
  plot/plot_overlay.cpp
  plot/plot_text.cpp
  plot/spectrum_plot.cpp
  plot/view_state.cpp
  plot/waterfall_plot.cpp
  session.cpp
  settings.cpp
  theme/colors.cpp
  theme/control_style.cpp
  theme/icons.cpp
  theme/theme.cpp
)
specan_configure_target(specan-ui)
set_target_properties(specan-ui PROPERTIES AUTOMOC ON)
target_link_libraries(specan-ui
  PUBLIC specan-display specan-engine specan-recording Qt6::Widgets
  PRIVATE Qt6::GuiPrivate
)

add_executable(${PROJECT_NAME} main.cpp)
specan_configure_target(${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR})
target_compile_definitions(${PROJECT_NAME} PRIVATE SPECAN_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE specan-ui)

qt_add_shaders(${PROJECT_NAME} specan-shaders
  PREFIX "/shaders"
  BASE shaders
  GLSL "300es,330"
  HLSL 50
  MSL 12
  FILES
    shaders/canvas.vert
    shaders/spectrum.frag
    shaders/waterfall.frag
)
install(TARGETS ${PROJECT_NAME})
