# What Emscripten has to know, for the library and for the programs that link it.

include(GNUInstallDirs)

set(VULKUI_WEB_FONTS "" CACHE PATH
  "Folder with Roboto-Regular, -Medium and -Bold.ttf, for vulkui::app; if empty, it is downloaded")

# the port has webgpu.h, and turns it into the WebGPU of the browser
function(vulkui_web_library target)
  target_compile_options(${target} PUBLIC --use-port=emdawnwebgpu)
  target_link_options(${target} PUBLIC --use-port=emdawnwebgpu -sDEFAULT_TO_CXX)
endfunction()

function(vulkui_web_app target)
  set(web ${PROJECT_SOURCE_DIR}/core/src/app/web)
  set(fonts ${VULKUI_WEB_FONTS})
  if(NOT fonts) # a page can not use the ones of the system
    FetchContent_Declare(roboto
      URL https://github.com/googlefonts/roboto-2/releases/download/v2.138/roboto-unhinted.zip
      URL_HASH SHA256=70f64c718510a601fbcf752aafe644314dacaeb85474dc689c89787c4a72a728)
    FetchContent_MakeAvailable(roboto)
    file(GLOB_RECURSE fonts ${roboto_SOURCE_DIR}/Roboto-Regular.ttf)
    list(FILTER fonts EXCLUDE REGEX __MACOSX)
    list(GET fonts 0 fonts)
    get_filename_component(fonts ${fonts} DIRECTORY)
  endif()
  set(here $<INSTALL_PREFIX>/${CMAKE_INSTALL_DATADIR}/vulkui)
  target_link_options(${target} INTERFACE
    # each window has a stack that can be left and continued
    -sASYNCIFY -sSTACK_SIZE=256KB -sALLOW_MEMORY_GROWTH
    "SHELL:--js-library $<BUILD_INTERFACE:${web}/web.js>$<INSTALL_INTERFACE:${here}/web.js>"
    # for who makes a page, and not only a .js
    $<$<STREQUAL:$<TARGET_PROPERTY:SUFFIX>,.html>:--shell-file=$<BUILD_INTERFACE:${web}/shell.html>$<INSTALL_INTERFACE:${here}/shell.html>>)
  set(files ${web}/web.js ${web}/shell.html)
  set_property(TARGET ${target} PROPERTY INTERFACE_LINK_DEPENDS
    $<BUILD_INTERFACE:${web}/web.js> $<BUILD_INTERFACE:${web}/shell.html>)
  foreach(weight Regular Medium Bold)
    set(name Roboto-${weight}.ttf)
    if(EXISTS ${fonts}/${name})
      list(APPEND files ${fonts}/${name})
      target_link_options(${target} INTERFACE
        "SHELL:--embed-file $<BUILD_INTERFACE:${fonts}/${name}>$<INSTALL_INTERFACE:${here}/${name}>@/vulkui/${name}")
    endif()
  endforeach()
  if(VULKUI_INSTALL)
    install(FILES ${files} DESTINATION ${CMAKE_INSTALL_DATADIR}/vulkui)
  endif()
endfunction()
