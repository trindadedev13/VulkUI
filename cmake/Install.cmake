# cmake --install: headers, libraries and what find_package(vulkui) needs.
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(VULKUI_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/vulkui)

install(TARGETS vulkui EXPORT vulkui)
if(VULKUI_APP)
  set_target_properties(vulkui_app PROPERTIES EXPORT_NAME app)
  install(TARGETS vulkui_app EXPORT vulkui)
endif()
if(VULKUI_MD3)
  set_target_properties(vulkui_md3 PROPERTIES EXPORT_NAME md3)
  install(TARGETS vulkui_md3 EXPORT vulkui)
  install(DIRECTORY md3/include/vulkui DESTINATION include)
endif()
if(VULKUI_GLASS)
  set_target_properties(vulkui_glass PROPERTIES EXPORT_NAME glass)
  install(TARGETS vulkui_glass EXPORT vulkui)
  install(DIRECTORY glass/include/vulkui DESTINATION include)
endif()
if(TARGET vulkui_adaptive)
  set_target_properties(vulkui_adaptive PROPERTIES EXPORT_NAME adaptive)
  install(TARGETS vulkui_adaptive EXPORT vulkui)
  install(DIRECTORY adaptive/include/vulkui DESTINATION include)
endif()
install(EXPORT vulkui FILE vulkui-targets.cmake NAMESPACE vulkui::
  DESTINATION ${VULKUI_CMAKE_DIR})
install(DIRECTORY core/include/vulkui DESTINATION include)
install(FILES LICENSE LICENSE-APACHE DESTINATION .)

write_basic_package_version_file(${PROJECT_BINARY_DIR}/vulkui-config-version.cmake
  COMPATIBILITY SameMinorVersion)
if(IOS)
  install(FILES cmake/Ios.cmake DESTINATION ${VULKUI_CMAKE_DIR})
endif()
install(FILES cmake/vulkui-config.cmake
  ${PROJECT_BINARY_DIR}/vulkui-config-version.cmake
  DESTINATION ${VULKUI_CMAKE_DIR})
