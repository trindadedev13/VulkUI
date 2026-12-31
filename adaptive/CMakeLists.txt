# The widgets of md3.h with the look of each system. It joins the other two, that do
# not know each other.
add_library(vulkui_adaptive STATIC
  src/adaptive.c
  src/buttons.c
  src/dates.c
  src/lists.c
  src/over.c
  src/page.c
  src/search.c
  src/widgets.c)
add_library(vulkui::adaptive ALIAS vulkui_adaptive)
vulkui_library(vulkui_adaptive)
target_include_directories(vulkui_adaptive PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
# internal.h, m3.h and lg.h
target_include_directories(vulkui_adaptive PRIVATE ../core/src ../md3/src ../glass/src)
target_link_libraries(vulkui_adaptive PUBLIC vulkui_md3 vulkui_glass)
