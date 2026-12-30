# Alone, or with -DVULKUI_EXAMPLES=ON in the library. It needs Python 3.8, to take
# the docs out of the source, and a compiler with the nullptr of C23, for docs/examples.h.
cmake_minimum_required(VERSION 3.22)
project(vulkui_docs_app LANGUAGES C)

find_package(Python3 3.8 COMPONENTS Interpreter)
include(CheckCSourceCompiles)
set(CMAKE_REQUIRED_FLAGS -std=c2x)
check_c_source_compiles(
  "int main(void) { int *a = nullptr; return a != 0; }"
  VULKUI_HAVE_C23)
unset(CMAKE_REQUIRED_FLAGS)
if(NOT Python3_Interpreter_FOUND OR NOT VULKUI_HAVE_C23)
  message(STATUS "Without the app of the docs: it needs Python 3.8 and C23")
  return()
endif()

if(NOT TARGET vulkui)
  add_subdirectory(../.. vulkui)
endif()

# the letters of the code
include(FetchContent)
set(VULKUI_DOCS_MONO "" CACHE FILEPATH "Another font than Roboto Mono")
set(MONO ${VULKUI_DOCS_MONO})
if(NOT MONO)
  FetchContent_Declare(roboto_mono
    URL https://raw.githubusercontent.com/googlefonts/RobotoMono/v3.001/fonts/ttf/RobotoMono-Regular.ttf
    URL_HASH SHA256=af0bff7599c3df3831755c16e39b3c496df74b8c8d8a1161b14dc8461be17cb4
    DOWNLOAD_NO_EXTRACT TRUE)
  FetchContent_MakeAvailable(roboto_mono)
  set(MONO ${roboto_mono_SOURCE_DIR}/RobotoMono-Regular.ttf)
endif()

get_filename_component(ROOT ../.. ABSOLUTE)
file(GLOB HEADERS ${ROOT}/include/vulkui/*.h)
set(MADE ${CMAKE_CURRENT_BINARY_DIR}/made)
file(MAKE_DIRECTORY ${MADE})
add_custom_command(
  OUTPUT ${MADE}/content.h ${MADE}/mono.h ${MADE}/examples_list.h
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/content.py
          ${MADE} ${MONO}
  DEPENDS content.py ${ROOT}/docs/build.py ${ROOT}/docs/examples.h
          ${ROOT}/README.md ${HEADERS} ${MONO}
  VERBATIM)

set(SOURCES content.c examples.c main.c text.c
  ${MADE}/content.h ${MADE}/mono.h ${MADE}/examples_list.h)
if(ANDROID)
  add_library(vulkui_docs SHARED ${SOURCES})
  target_link_options(vulkui_docs PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(vulkui_docs PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(vulkui_docs WIN32 ${SOURCES})
endif()
if(EMSCRIPTEN) # a page, not only a script
  set_target_properties(vulkui_docs PROPERTIES SUFFIX .html)
endif()
target_include_directories(vulkui_docs PRIVATE ${MADE})
target_link_libraries(vulkui_docs PRIVATE vulkui::app)
set_target_properties(vulkui_docs PROPERTIES C_STANDARD 11)
set_source_files_properties(examples.c PROPERTIES COMPILE_OPTIONS -std=gnu2x)
