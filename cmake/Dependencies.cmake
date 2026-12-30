# What the system does not have is downloaded, at a fixed version.
include(FetchContent)

# only the headers: libvulkan is loaded when the program runs
function(vulkui_find_vulkan_headers target)
  if(ANDROID) # the NDK has them
    return()
  endif()
  find_path(VULKUI_VULKAN_HEADERS vulkan/vulkan.h
    HINTS $ENV{VULKAN_SDK}/include $ENV{VULKAN_SDK}/Include)
  if(VULKUI_VULKAN_HEADERS)
    target_include_directories(${target} SYSTEM PUBLIC
      $<BUILD_INTERFACE:${VULKUI_VULKAN_HEADERS}>)
    return()
  endif()
  FetchContent_Declare(VulkanHeaders
    GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers
    GIT_TAG v1.3.275
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(VulkanHeaders)
  target_include_directories(${target} SYSTEM PUBLIC
    $<BUILD_INTERFACE:${vulkanheaders_SOURCE_DIR}/include>)
endfunction()

macro(vulkui_find_glfw)
  if(NOT TARGET glfw)
    find_package(glfw3 3.3 QUIET)
  endif()
  if(NOT TARGET glfw)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL ${VULKUI_INSTALL} CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw
      GIT_REPOSITORY https://github.com/glfw/glfw
      GIT_TAG 3.4
      GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glfw)
  endif()
endmacro()

# for the systems where a program can not use the fonts of the system
function(vulkui_download_roboto folder)
  FetchContent_Declare(roboto
    URL https://github.com/googlefonts/roboto-2/releases/download/v2.138/roboto-unhinted.zip
    URL_HASH SHA256=70f64c718510a601fbcf752aafe644314dacaeb85474dc689c89787c4a72a728)
  FetchContent_MakeAvailable(roboto)
  file(GLOB_RECURSE fonts ${roboto_SOURCE_DIR}/Roboto-Regular.ttf)
  list(FILTER fonts EXCLUDE REGEX __MACOSX)
  list(GET fonts 0 font)
  get_filename_component(font ${font} DIRECTORY)
  set(${folder} ${font} PARENT_SCOPE)
endfunction()
