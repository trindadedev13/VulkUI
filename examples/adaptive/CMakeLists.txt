# Alone, or with -DVULKUI_EXAMPLES=ON in the library.
cmake_minimum_required(VERSION 3.22)
project(vulkui_adaptive_example LANGUAGES C)

option(ADAPTIVE_FIND_VULKUI "Use a VulkUI package instead of the source" OFF)
if(ADAPTIVE_FIND_VULKUI)
  find_package(vulkui REQUIRED)
elseif(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

if(ANDROID)
  add_library(adaptive_form SHARED form.c main.c)
  target_link_options(adaptive_form PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(adaptive_form PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(adaptive_form WIN32 form.c main.c)
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(adaptive_form PROPERTIES SUFFIX .html)
endif()
if(IOS)
  vulkui_ios_app(adaptive_form dev.trindade.vulkui.adaptive)
endif()
target_link_libraries(adaptive_form PRIVATE vulkui::app vulkui::adaptive)
set_target_properties(adaptive_form PROPERTIES C_STANDARD 11)
