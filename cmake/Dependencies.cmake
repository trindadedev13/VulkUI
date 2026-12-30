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
