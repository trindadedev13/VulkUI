include(CMakeFindDependencyMacro)

# the package has GLFW too, if it was not in the system that built it
if(NOT ANDROID AND NOT EMSCRIPTEN AND NOT TARGET glfw)
  get_filename_component(_vulkui_lib "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
  find_dependency(glfw3 3.3 HINTS "${_vulkui_lib}/cmake/glfw3")
endif()
if(NOT ANDROID AND NOT EMSCRIPTEN)
  find_dependency(Threads)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/vulkui-targets.cmake")
