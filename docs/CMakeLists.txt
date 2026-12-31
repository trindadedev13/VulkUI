# Alone, or with -DVULKUI_EXAMPLES=ON in the library. It needs Python 3.8, to take
# the docs out of the source.
cmake_minimum_required(VERSION 3.22)
project(vulkui_docs_app LANGUAGES C)

find_package(Python3 3.8 COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
  message(STATUS "Without the app of the docs: it needs Python 3.8")
  return()
endif()

if(NOT TARGET vulkui)
  add_subdirectory(.. vulkui)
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

get_filename_component(ROOT .. ABSOLUTE)
file(GLOB HEADERS ${ROOT}/core/include/vulkui/*.h ${ROOT}/md3/include/vulkui/*.h
  ${ROOT}/glass/include/vulkui/*.h ${ROOT}/adaptive/include/vulkui/*.h)
file(GLOB PICTURES ${CMAKE_CURRENT_SOURCE_DIR}/pictures/*.png)
set(MADE ${CMAKE_CURRENT_BINARY_DIR}/made)
file(MAKE_DIRECTORY ${MADE})
add_custom_command(
  OUTPUT ${MADE}/content.h ${MADE}/data.h ${MADE}/examples_list.h
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/content.py
          ${MADE} ${MONO}
  DEPENDS content.py source.py examples.h ${PICTURES}
          ${ROOT}/README.md ${HEADERS} ${MONO}
  VERBATIM)

set(SOURCES address.c content.c examples.c home.c icons.c main.c page.c text.c
  ${MADE}/content.h ${MADE}/data.h ${MADE}/examples_list.h)
if(ANDROID)
  add_library(vulkui_docs SHARED ${SOURCES})
  target_link_options(vulkui_docs PRIVATE
    -Wl,-z,max-page-size=16384 -Wl,--no-undefined -Wl,--gc-sections -s)
  set_target_properties(vulkui_docs PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
else()
  add_executable(vulkui_docs WIN32 ${SOURCES})
endif()
if(EMSCRIPTEN) # it has a page of its own
  foreach(file index.html icon.svg)
    configure_file(${file} ${file} COPYONLY)
  endforeach()
endif()
target_include_directories(vulkui_docs PRIVATE ${MADE})
if(IOS)
  vulkui_ios_app(vulkui_docs dev.trindade.vulkui.docs)
endif()
target_link_libraries(vulkui_docs PRIVATE vulkui::app vulkui::md3)
set_target_properties(vulkui_docs PROPERTIES C_STANDARD 11)
