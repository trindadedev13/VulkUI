# The core, vulkui::vulkui, and what opens a window in each system, vulkui::app.
if(EMSCRIPTEN) # a browser has WebGPU, not Vulkan
  set(RENDERER src/webgpu.c)
else()
  set(RENDERER
    src/gpu_backdrop.c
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
  src/backdrop.c
  src/color.c
  src/context.c
  src/draw.c
  src/edit.c
  src/font.c
  src/image.c
  src/input.c
  src/layer.c
  src/layout.c
  src/pager.c
  src/path.c
  src/popup.c
  src/spring.c
  src/text.c
  src/typing.c)
add_library(vulkui::vulkui ALIAS vulkui)
vulkui_library(vulkui)
target_include_directories(vulkui PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
target_include_directories(vulkui PRIVATE src)
target_include_directories(vulkui SYSTEM PRIVATE ../third_party)
if(EMSCRIPTEN)
  include(../cmake/Web.cmake)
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
      src/app/android/clipboard.c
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
  elseif(IOS)
    set(VULKUI_IOS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/app/ios
      CACHE INTERNAL "for vulkui_ios_app()")
    include(../cmake/Ios.cmake)
    include(../cmake/IosBuild.cmake)
    add_library(vulkui_app STATIC
      src/app/app.c
      src/app/ios/ios.m
      src/app/ios/keyboard.m
      src/app/ios/loop.c)
    set_source_files_properties(src/app/ios/ios.m src/app/ios/keyboard.m
      PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    set_target_properties(vulkui_app PROPERTIES
      OBJC_STANDARD 11 OBJC_VISIBILITY_PRESET hidden)
    vulkui_ios_library(vulkui_app)
  else()
    add_library(vulkui_app STATIC
      src/app/app.c
      src/app/desktop/desktop.c
      src/app/desktop/events.c
      src/app/desktop/font.c
      src/app/desktop/loop.c)
    target_link_libraries(vulkui_app PUBLIC glfw Threads::Threads)
    if(NOT WIN32 AND NOT APPLE)
      target_sources(vulkui_app PRIVATE src/app/desktop/linux.c)
    endif()
    if(WIN32)
      target_sources(vulkui_app PRIVATE src/app/desktop/windows.c)
      target_link_libraries(vulkui_app PUBLIC advapi32 dwmapi shell32)
    endif()
    if(APPLE)
      target_sources(vulkui_app PRIVATE src/app/desktop/macos.m)
      set_source_files_properties(src/app/desktop/macos.m
        PROPERTIES COMPILE_OPTIONS -fobjc-arc)
      target_link_libraries(vulkui_app PUBLIC "-framework Cocoa" "-framework QuartzCore")
    endif()
  endif()
  add_library(vulkui::app ALIAS vulkui_app)
  vulkui_library(vulkui_app)
  target_link_libraries(vulkui_app PUBLIC vulkui)
endif()
