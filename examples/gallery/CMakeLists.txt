# Alone, or with -DVULKUI_EXAMPLES=ON in the library.
cmake_minimum_required(VERSION 3.22)
project(vulkui_gallery LANGUAGES C)

option(GALLERY_FIND_VULKUI "Use a VulkUI package instead of the source" OFF)
if(GALLERY_FIND_VULKUI)
  find_package(vulkui REQUIRED)
elseif(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

set(SOURCES actions.c basics.c content.c feedback.c gallery.c inputs.c main.c
  modals.c)
if(ANDROID)
  add_library(gallery SHARED ${SOURCES})
  target_link_options(gallery PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(gallery PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(gallery WIN32 ${SOURCES})
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(gallery PROPERTIES SUFFIX .html)
endif()
if(IOS)
  vulkui_ios_app(gallery dev.vulkui.gallery)
endif()
target_link_libraries(gallery PRIVATE vulkui::app vulkui::md3)
set_target_properties(gallery PROPERTIES C_STANDARD 11)
