# Needs a Vulkan driver with VK_EXT_headless_surface (lavapipe), the validation
# layers and a .ttf:
#   cmake -B build -DVULKUI_TESTS=ON -DVULKUI_TEST_FONT=/path/Roboto-Regular.ttf
set(VULKUI_TEST_FONT "" CACHE FILEPATH "Font for the tests")
add_library(vulkui_headless STATIC headless.c)
target_link_libraries(vulkui_headless PUBLIC vulkui::vulkui)
target_include_directories(vulkui_headless PUBLIC .)

set(GALLERY actions basics content feedback gallery inputs modals)
list(TRANSFORM GALLERY PREPEND ../examples/gallery/)
list(TRANSFORM GALLERY APPEND .c)
add_executable(vulkui_test vulkui_test.c ${GALLERY})
target_include_directories(vulkui_test PRIVATE ../examples/gallery)
target_compile_options(vulkui_test PRIVATE -Wall -Wextra)
target_link_libraries(vulkui_test PRIVATE vulkui_headless)
if(VULKUI_TEST_FONT)
  add_test(NAME vulkui COMMAND vulkui_test ${VULKUI_TEST_FONT} ${CMAKE_CURRENT_BINARY_DIR})
  set_tests_properties(vulkui PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL;VUID;[Vv]alidation")
endif()
