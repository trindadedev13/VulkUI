cmake_minimum_required(VERSION 3.22)
project(vulkui VERSION 0.3.0 LANGUAGES C)

# With add_subdirectory(), link one of these:
#   vulkui::app     the library, and what opens a window in each system
#   vulkui::vulkui  only the library, for who already has a window
option(VULKUI_APP "Build vulkui::app" ON)
option(VULKUI_EXAMPLES "Build the examples" OFF)
option(VULKUI_TESTS "Build the tests" OFF)
option(VULKUI_DOCS "Build the site, with Emscripten: see docs/CMakeLists.txt" OFF)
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

if(EMSCRIPTEN) # a browser has WebGPU, not Vulkan
  set(RENDERER src/webgpu.c)
else()
  set(RENDERER
    src/gpu_capture.c
    src/gpu_commands.c
    src/gpu_device.c
    src/gpu_frame.c
    src/gpu_memory.c
    src/gpu_pipeline.c
    src/gpu_swapchain.c
    src/gpu_texture.c)
endif()
add_library(vulkui STATIC
  ${RENDERER}
  src/color.c
  src/color_picker.c
  src/context.c
  src/draw.c
  src/edit.c
  src/font.c
  src/hct.c
  src/image.c
  src/input.c
  src/layer.c
  src/layout.c
  src/m3/app_bar.c
  src/m3/button.c
  src/m3/card.c
  src/m3/carousel.c
  src/m3/chip.c
  src/m3/common.c
  src/m3/date.c
  src/m3/dialog.c
  src/m3/drawer.c
  src/m3/fab.c
  src/m3/gestures.c
  src/m3/icon_button.c
  src/m3/list.c
  src/m3/loading.c
  src/m3/menu.c
  src/m3/navigation.c
  src/m3/progress.c
  src/m3/search.c
  src/m3/selection.c
  src/m3/slider.c
  src/m3/snackbar.c
  src/m3/tabs.c
  src/m3/text_field.c
  src/m3/time.c
  src/m3/toolbar.c
  src/m3/tooltip.c
  src/modal.c
  src/pager.c
  src/path.c
  src/shapes.c
  src/spring.c
  src/state.c
  src/text.c
  src/theme.c
  src/widgets.c)
add_library(vulkui::vulkui ALIAS vulkui)
vulkui_library(vulkui)
target_include_directories(vulkui PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_include_directories(vulkui PRIVATE src)
target_include_directories(vulkui SYSTEM PRIVATE third_party)
if(EMSCRIPTEN)
  include(cmake/Web.cmake)
  vulkui_web_library(vulkui)
else()
  vulkui_find_vulkan_headers(vulkui)
endif()
target_link_libraries(vulkui PUBLIC ${CMAKE_DL_LIBS})
if(UNIX)
  target_link_libraries(vulkui PUBLIC m)
endif()

if(VULKUI_APP)
  if(ANDROID)
    add_library(vulkui_app STATIC
      src/app/app.c
      src/app/android/activity.c
      src/app/android/events.c
      src/app/android/float.c
      src/app/android/font.c
      src/app/android/jni.c
      src/app/android/keyboard.c
      src/app/android/loop.c
      src/app/android/windows.c)
    target_link_libraries(vulkui_app PUBLIC android log)
    # nothing in the program calls it, only Android
    target_link_options(vulkui_app INTERFACE -Wl,-u,ANativeActivity_onCreate)
  elseif(EMSCRIPTEN)
    add_library(vulkui_app STATIC
      src/app/app.c
      src/app/web/web.c)
    vulkui_web_app(vulkui_app)
  else()
    vulkui_find_glfw()
    add_library(vulkui_app STATIC
      src/app/app.c
      src/app/desktop/desktop.c
      src/app/desktop/events.c
      src/app/desktop/font.c
      src/app/desktop/loop.c)
    find_package(Threads REQUIRED)
    target_link_libraries(vulkui_app PUBLIC glfw Threads::Threads)
  endif()
  add_library(vulkui::app ALIAS vulkui_app)
  vulkui_library(vulkui_app)
  target_link_libraries(vulkui_app PUBLIC vulkui)
endif()

if(VULKUI_INSTALL)
  include(cmake/Install.cmake)
endif()
if(VULKUI_EXAMPLES OR VULKUI_DOCS)
  add_subdirectory(examples/gallery)
  add_subdirectory(examples/floating)
  add_subdirectory(examples/docs)
endif()
if(VULKUI_TESTS AND NOT ANDROID AND NOT EMSCRIPTEN) # it uses vulkui_headless
  enable_testing()
  add_subdirectory(tests)
endif()
if(VULKUI_DOCS AND EMSCRIPTEN)
  add_subdirectory(docs)
endif()
