# To build the library for iOS, where Vulkan is MoltenVK, inside of the program.
include(GNUInstallDirs)

set(VULKUI_IOS_FONTS "" CACHE PATH
  "Folder with Roboto-Regular, -Medium and -Bold.ttf, for vulkui::app; if empty, it is downloaded")

function(vulkui_ios_library target)
  set(url https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2)
  if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator") # only the package of all the systems has it
    FetchContent_Declare(moltenvk
      URL ${url}/MoltenVK-all.tar
      URL_HASH SHA256=562a15a29bc358446a56a4091c5f7e08f604184187c1d34f712148b61ef17276)
    set(kind ios-arm64_x86_64-simulator)
  else()
    FetchContent_Declare(moltenvk
      URL ${url}/MoltenVK-ios.tar
      URL_HASH SHA256=b5d947b1660e6e9fed40b9cd2387e160aaab9e80b775c0cef7e14059405178c1)
    set(kind ios-arm64)
  endif()
  FetchContent_MakeAvailable(moltenvk)
  set(lib ${moltenvk_SOURCE_DIR}/MoltenVK/static/MoltenVK.xcframework/${kind}/libMoltenVK.a)
  target_link_libraries(${target} PUBLIC
    $<BUILD_INTERFACE:${lib}>
    $<INSTALL_INTERFACE:$<INSTALL_PREFIX>/${CMAKE_INSTALL_LIBDIR}/libMoltenVK.a>
    c++ "-framework CoreGraphics" "-framework Foundation" "-framework IOKit"
    "-framework IOSurface" "-framework Metal" "-framework QuartzCore"
    "-framework UIKit")

  # the fonts go inside of the program: see vulkui_ios_font()
  set(fonts ${VULKUI_IOS_FONTS})
  if(NOT fonts)
    vulkui_download_roboto(fonts)
  endif()
  set(here $<INSTALL_PREFIX>/${CMAKE_INSTALL_DATADIR}/vulkui)
  set(files ${VULKUI_IOS_DIR}/Info.plist.in)
  foreach(weight Regular Medium Bold)
    set(name Roboto-${weight}.ttf)
    if(EXISTS ${fonts}/${name})
      string(TOLOWER ${weight} section)
      list(APPEND files ${fonts}/${name})
      target_link_options(${target} INTERFACE
        "SHELL:-Wl,-sectcreate,__DATA,vulkui_${section},$<BUILD_INTERFACE:${fonts}/${name}>$<INSTALL_INTERFACE:${here}/${name}>")
    endif()
  endforeach()
  if(VULKUI_INSTALL)
    install(FILES ${files} DESTINATION ${CMAKE_INSTALL_DATADIR}/vulkui)
    install(FILES ${lib} DESTINATION ${CMAKE_INSTALL_LIBDIR})
  endif()
endfunction()
