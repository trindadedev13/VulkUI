cmake_minimum_required(VERSION 3.22)
project(vulkui VERSION 0.4.0 LANGUAGES C)

# With add_subdirectory(), link what is used:
#   vulkui::vulkui  the core, without any widget; the other ones bring it
#   vulkui::app     what opens a window in each system
#   vulkui::md3     Material 3: its theme, its shapes and its components
#   vulkui::glass   the widgets of iOS 26, made of Liquid Glass
#   vulkui::adaptive  one or the other, by the system
option(VULKUI_APP "Build vulkui::app" ON)
option(VULKUI_MD3 "Build vulkui::md3" ON)
option(VULKUI_GLASS "Build vulkui::glass" ON)
option(VULKUI_EXAMPLES "Build the examples" OFF)
option(VULKUI_TESTS "Build the tests" OFF)
option(VULKUI_DOCS "Build the site, with Emscripten: see docs/web/CMakeLists.txt" OFF)
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
  set(VULKUI_TOP_LEVEL ON)
else()
  set(VULKUI_TOP_LEVEL OFF)
endif()
option(VULKUI_INSTALL "Let cmake --install make a package" ${VULKUI_TOP_LEVEL})

if(VULKUI_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(cmake/Dependencies.cmake)

function(vulkui_library name)
  set_target_properties(${name} PROPERTIES
    C_STANDARD 11
    C_EXTENSIONS ON
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON)
  if(MSVC)
    target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wshadow)
  endif()
endfunction()

# here, so that what is found can also be seen by who links them
if(VULKUI_APP AND APPLE)
  enable_language(OBJC)
endif()
if(VULKUI_APP AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT IOS)
  vulkui_find_glfw()
  find_package(Threads REQUIRED)
endif()
add_subdirectory(core)
if(VULKUI_MD3)
  add_subdirectory(md3)
endif()
if(VULKUI_GLASS)
  add_subdirectory(glass)
endif()
if(VULKUI_MD3 AND VULKUI_GLASS)
  add_subdirectory(adaptive)
endif()

if(VULKUI_INSTALL)
  include(cmake/Install.cmake)
endif()
if(NOT VULKUI_MD3 AND (VULKUI_EXAMPLES OR VULKUI_DOCS))
  message(FATAL_ERROR "The examples need VULKUI_MD3")
endif()
if(VULKUI_EXAMPLES OR VULKUI_DOCS)
  add_subdirectory(examples/gallery)
  if(NOT IOS) # where nothing floats
    add_subdirectory(examples/floating)
  endif()
  if(VULKUI_GLASS)
    add_subdirectory(examples/glass)
    add_subdirectory(examples/adaptive)
  endif()
  add_subdirectory(docs)
endif()
if(VULKUI_TESTS AND NOT ANDROID AND NOT EMSCRIPTEN AND NOT IOS) # it uses vulkui_headless
  enable_testing()
  add_subdirectory(tests)
endif()
if(VULKUI_DOCS AND EMSCRIPTEN)
  add_subdirectory(docs/web)
endif()
