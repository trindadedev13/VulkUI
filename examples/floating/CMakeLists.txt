# Alone, or with -DVULKUI_EXAMPLES=ON in the library.
cmake_minimum_required(VERSION 3.22)
project(vulkui_floating LANGUAGES C)

option(FLOATING_FIND_VULKUI "Use a VulkUI package instead of the source" OFF)
if(FLOATING_FIND_VULKUI)
  find_package(vulkui REQUIRED)
elseif(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

if(ANDROID)
  add_library(floating SHARED main.c)
  target_link_options(floating PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(floating PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(floating WIN32 main.c)
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(floating PROPERTIES SUFFIX .html)
endif()
if(IOS)
  vulkui_ios_app(floating dev.trindade.vulkui.floating)
endif()
target_link_libraries(floating PRIVATE vulkui::app vulkui::md3)
set_target_properties(floating PROPERTIES C_STANDARD 11)
if(MSVC) # for stdatomic.h
  target_compile_options(floating PRIVATE /experimental:c11atomics)
endif()
