# Alone, or with -DVULKUI_EXAMPLES=ON in the library.
cmake_minimum_required(VERSION 3.22)
project(vulkui_adaptive_example LANGUAGES C)

option(ADAPTIVE_FIND_VULKUI "Use a VulkUI package instead of the source" OFF)
if(ADAPTIVE_FIND_VULKUI)
  find_package(vulkui REQUIRED)
elseif(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

option(ADAPTIVE_TOUR "It goes through all of it by itself: see tests/pictures" OFF)
set(SOURCES form.c)
if(ADAPTIVE_TOUR)
  list(APPEND SOURCES ../../tests/pictures/adaptive.c
    ../../tests/pictures/view.c)
  include_directories(.)
else()
  list(APPEND SOURCES main.c)
endif()
if(ANDROID)
  add_library(adaptive SHARED ${SOURCES})
  target_link_options(adaptive PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(adaptive PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(adaptive WIN32 ${SOURCES})
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(adaptive PROPERTIES SUFFIX .html)
endif()
if(IOS)
  vulkui_ios_app(adaptive dev.trindade.vulkui.adaptive)
endif()
target_link_libraries(adaptive PRIVATE vulkui::app vulkui::adaptive)
set_target_properties(adaptive PROPERTIES C_STANDARD 11)
