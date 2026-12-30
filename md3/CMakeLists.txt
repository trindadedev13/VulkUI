# Material 3, apart from the core: a program that does not link it has nothing of
# it.
add_library(vulkui_md3 STATIC
  src/app_bar.c
  src/button.c
  src/card.c
  src/carousel.c
  src/chip.c
  src/color_picker.c
  src/common.c
  src/date.c
  src/dialog.c
  src/drawer.c
  src/fab.c
  src/gestures.c
  src/hct.c
  src/icon_button.c
  src/list.c
  src/loading.c
  src/menu.c
  src/modal.c
  src/module.c
  src/navigation.c
  src/progress.c
  src/scrollbar.c
  src/search.c
  src/selection.c
  src/shapes.c
  src/slider.c
  src/snackbar.c
  src/state.c
  src/tabs.c
  src/text_field.c
  src/theme.c
  src/time.c
  src/toolbar.c
  src/tooltip.c
  src/widgets.c)
add_library(vulkui::md3 ALIAS vulkui_md3)
vulkui_library(vulkui_md3)
target_include_directories(vulkui_md3 PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_include_directories(vulkui_md3 PRIVATE ../core/src) # internal.h
target_link_libraries(vulkui_md3 PUBLIC vulkui)
