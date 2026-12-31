# Needs a Vulkan driver with VK_EXT_headless_surface (lavapipe), the validation
# layers and a .ttf:
#   cmake -B build -DVULKUI_TESTS=ON -DVULKUI_TEST_FONT=/path/Roboto-Regular.ttf
set(VULKUI_TEST_FONT "" CACHE FILEPATH "Font for the tests")
add_library(vulkui_headless STATIC headless.c)
target_link_libraries(vulkui_headless PUBLIC vulkui::vulkui)
target_include_directories(vulkui_headless PUBLIC .)

function(vulkui_add_test name program)
  target_compile_options(${program} PRIVATE -Wall -Wextra)
  target_link_libraries(${program} PRIVATE vulkui_headless ${ARGN})
  if(VULKUI_TEST_FONT)
    add_test(NAME ${name}
      COMMAND ${program} ${VULKUI_TEST_FONT} ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL;VUID;[Vv]alidation")
  endif()
endfunction()

add_executable(core_test core_test.c)
vulkui_add_test(core core_test)

if(VULKUI_MD3)
  set(GALLERY actions basics content feedback gallery inputs modals)
  list(TRANSFORM GALLERY PREPEND ../examples/gallery/)
  list(TRANSFORM GALLERY APPEND .c)
  add_executable(vulkui_test vulkui_test.c ${GALLERY})
  target_include_directories(vulkui_test PRIVATE ../examples/gallery)
  vulkui_add_test(vulkui vulkui_test vulkui::md3)
endif()

if(VULKUI_GLASS)
  add_executable(glass_test glass_test.c ../examples/glass/demo.c)
  target_include_directories(glass_test PRIVATE ../examples/glass ../core/src)
  vulkui_add_test(glass glass_test vulkui::glass)
endif()

if(TARGET vulkui_adaptive)
  add_executable(adaptive_test adaptive_test.c ../examples/adaptive/form.c)
  target_include_directories(adaptive_test PRIVATE ../examples/adaptive)
  vulkui_add_test(adaptive adaptive_test vulkui::adaptive)
endif()
