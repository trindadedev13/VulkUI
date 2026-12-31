# Liquid Glass, apart from the core: a program that does not link it has nothing of
# it. It does not need md3, but both can be used together.
add_library(vulkui_glass STATIC
  src/alert.c
  src/bar.c
  src/button.c
  src/field.c
  src/list.c
  src/menu.c
  src/module.c
  src/progress.c
  src/segments.c
  src/sheet.c
  src/slider.c
  src/surface.c
  src/switch.c
  src/tab_bar.c)
add_library(vulkui::glass ALIAS vulkui_glass)
vulkui_library(vulkui_glass)
target_include_directories(vulkui_glass PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_include_directories(vulkui_glass PRIVATE ../core/src) # internal.h
target_link_libraries(vulkui_glass PUBLIC vulkui)
