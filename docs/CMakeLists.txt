# The site: cmake -B build -DVULKUI_DOCS=ON -DVULKUI_DOCS_FONTS=/path/to/roboto
#           cmake --build build --target docs
# makes it in build/docs/site. It needs what the tests need, and Python 3.8.
set(VULKUI_DOCS_FONTS "" CACHE PATH "Folder with Roboto-Regular.ttf")
find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)

# a row for each EXAMPLE() of examples.h
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS examples.h)
file(STRINGS examples.h EXAMPLES REGEX "^EXAMPLE\\(")
list(TRANSFORM EXAMPLES REPLACE "^EXAMPLE\\(([a-z_]+).*" "EXAMPLE_ROW(\\1)")
list(JOIN EXAMPLES "\n" EXAMPLES)
file(CONFIGURE OUTPUT examples_list.h CONTENT "${EXAMPLES}\n" @ONLY)

set(GALLERY actions basics content feedback gallery inputs modals)
list(TRANSFORM GALLERY PREPEND ../examples/gallery/)
list(TRANSFORM GALLERY APPEND .c)
add_executable(vulkui_pictures pictures.c ${GALLERY})
target_include_directories(vulkui_pictures PRIVATE
  ../examples/gallery ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(vulkui_pictures PRIVATE vulkui_headless)
set_target_properties(vulkui_pictures PROPERTIES C_STANDARD 11)

set(PICTURES ${CMAKE_CURRENT_BINARY_DIR}/pictures)
file(MAKE_DIRECTORY ${PICTURES})
add_custom_target(docs
  COMMAND vulkui_pictures ${VULKUI_DOCS_FONTS} ${PICTURES}
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/build.py
          ${PICTURES} ${CMAKE_CURRENT_BINARY_DIR}/site
  VERBATIM)
