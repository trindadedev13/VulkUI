# Material 3, apart from the core: a program that does not link it has nothing of
# it.
add_library(vulkui_md3 STATIC
  app_bar.c
  button.c
  card.c
  carousel.c
  chip.c
  color_picker.c
  common.c
  date.c
  dialog.c
  drawer.c
  fab.c
  gestures.c
  hct.c
  icon_button.c
  list.c
  loading.c
  menu.c
  modal.c
  module.c
  navigation.c
  progress.c
  search.c
  selection.c
  shapes.c
  slider.c
  snackbar.c
  state.c
  tabs.c
  text_field.c
  theme.c
  time.c
  toolbar.c
  tooltip.c
  widgets.c)
add_library(vulkui::md3 ALIAS vulkui_md3)
vulkui_library(vulkui_md3)
target_include_directories(vulkui_md3 PRIVATE ..)
target_link_libraries(vulkui_md3 PUBLIC vulkui)
