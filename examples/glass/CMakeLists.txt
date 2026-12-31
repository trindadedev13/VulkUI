# Alone, or with -DVULKUI_EXAMPLES=ON in the library.
cmake_minimum_required(VERSION 3.22)
project(vulkui_glass_example LANGUAGES C)

option(GLASS_FIND_VULKUI "Use a VulkUI package instead of the source" OFF)
if(GLASS_FIND_VULKUI)
  find_package(vulkui REQUIRED)
elseif(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

option(GLASS_TOUR "It goes through all of it by itself: see tests/pictures" OFF)
set(SOURCES demo.c)
if(GLASS_TOUR)
  list(APPEND SOURCES ../../tests/pictures/glass.c
    ../../tests/pictures/view.c)
  include_directories(.)
else()
  list(APPEND SOURCES main.c)
endif()
if(ANDROID)
  add_library(glass SHARED ${SOURCES})
  target_link_options(glass PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(glass PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(glass WIN32 ${SOURCES})
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(glass PROPERTIES SUFFIX .html)
endif()
if(IOS)
  vulkui_ios_app(glass dev.trindade.vulkui.glass)
endif()
target_link_libraries(glass PRIVATE vulkui::app vulkui::glass)
set_target_properties(glass PROPERTIES C_STANDARD 11)
