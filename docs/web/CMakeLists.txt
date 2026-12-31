# The site is docs/ in a browser, with the examples next to it:
#
#   emcmake cmake -B build-web -DVULKUI_DOCS=ON
#   cmake --build build-web
#   python3 -m http.server -d build-web/site
set(site ${PROJECT_BINARY_DIR}/site)
foreach(name gallery floating glass adaptive)
  if(TARGET ${name}) # the last two need VULKUI_GLASS
    set_target_properties(${name} PROPERTIES OUTPUT_NAME index
      RUNTIME_OUTPUT_DIRECTORY ${site}/examples/${name})
  endif()
endforeach()
# where these two were before
foreach(name gallery floating)
  configure_file(moved.html ${site}/${name}/index.html @ONLY)
endforeach()
set_target_properties(vulkui_docs PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${site})
foreach(file 404.html ../index.html ../icon.svg)
  get_filename_component(name ${file} NAME)
  configure_file(${file} ${site}/${name} COPYONLY)
endforeach()
