# The site: cmake -B build -DVULKUI_DOCS=ON -DVULKUI_DOCS_FONTS=/path/to/roboto
#           cmake --build build --target docs
# makes it in build/docs/site. It needs what the tests need, and Python 3.8.
#
# For examples that run in the page, before that:
#           emcmake cmake -B build-web -DVULKUI_DOCS=ON
#           cmake --build build-web
# and then the first one also with -DVULKUI_DOCS_WEB=build-web/docs/web

# a row for each EXAMPLE() of examples.h
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS examples.h)
file(STRINGS examples.h EXAMPLES REGEX "^EXAMPLE\\(")
list(TRANSFORM EXAMPLES REPLACE "^EXAMPLE\\(([a-z_]+).*" "EXAMPLE_ROW(\\1)")
list(JOIN EXAMPLES "\n" EXAMPLES)
file(CONFIGURE OUTPUT examples_list.h CONTENT "${EXAMPLES}\n" @ONLY)

if(EMSCRIPTEN)
  add_executable(vulkui_live live.c)
  target_include_directories(vulkui_live PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
  target_link_libraries(vulkui_live PRIVATE vulkui::app)
  set_target_properties(vulkui_live PROPERTIES C_STANDARD 23
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/web/live)
  if(NOT VULKUI_EXAMPLES)
    foreach(name gallery floating docs)
      add_subdirectory(../examples/${name} ${name})
    endforeach()
  endif()
  set_target_properties(vulkui_docs PROPERTIES OUTPUT_NAME index
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/web/app)
  foreach(name gallery floating)
    set_target_properties(${name} PROPERTIES OUTPUT_NAME index
      RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/web/${name})
  endforeach()
  return()
endif()

set(VULKUI_DOCS_FONTS "" CACHE PATH "Folder with Roboto-Regular.ttf")
set(VULKUI_DOCS_WEB "" CACHE PATH "What was made with Emscripten, if any")
if(VULKUI_DOCS_WEB)
  get_filename_component(VULKUI_DOCS_WEB ${VULKUI_DOCS_WEB} ABSOLUTE
    BASE_DIR ${PROJECT_SOURCE_DIR})
endif()
find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)

set(GALLERY actions basics content feedback gallery inputs modals)
list(TRANSFORM GALLERY PREPEND ../examples/gallery/)
list(TRANSFORM GALLERY APPEND .c)
add_executable(vulkui_pictures pictures.c ${GALLERY})
target_include_directories(vulkui_pictures PRIVATE
  ../examples/gallery ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(vulkui_pictures PRIVATE vulkui_headless)
set_target_properties(vulkui_pictures PROPERTIES C_STANDARD 23)

set(PICTURES ${CMAKE_CURRENT_BINARY_DIR}/pictures)
file(MAKE_DIRECTORY ${PICTURES})
add_custom_target(docs
  COMMAND vulkui_pictures ${VULKUI_DOCS_FONTS} ${PICTURES}
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/build.py
          ${PICTURES} ${CMAKE_CURRENT_BINARY_DIR}/site ${VULKUI_DOCS_WEB}
  VERBATIM)
