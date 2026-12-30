# A program that touches itself in the simulator: see run.sh.
cmake_minimum_required(VERSION 3.22)
project(vulkui_ios_test LANGUAGES C OBJC)

add_subdirectory(../.. vulkui)
add_executable(ios_test main.c finger.m)
set_source_files_properties(finger.m PROPERTIES COMPILE_OPTIONS -fobjc-arc)
vulkui_ios_app(ios_test dev.trindade.vulkui.test)
target_link_libraries(ios_test PRIVATE vulkui::app vulkui::md3)
