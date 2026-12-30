# The site is examples/docs in a browser, with the other examples next to it:
#
#   emcmake cmake -B build-web -DVULKUI_DOCS=ON
#   cmake --build build-web
#   python3 -m http.server -d build-web/site
set(site ${PROJECT_BINARY_DIR}/site)
foreach(name gallery floating)
  set_target_properties(${name} PROPERTIES OUTPUT_NAME index
    RUNTIME_OUTPUT_DIRECTORY ${site}/${name})
endforeach()
set_target_properties(vulkui_docs PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${site})
foreach(file 404.html ../examples/docs/index.html ../examples/docs/icon.svg)
  get_filename_component(name ${file} NAME)
  configure_file(${file} ${site}/${name} COPYONLY)
endforeach()
