# WebAssembly build: emcmake cmake -S . -B build-web && cmake --build build-web
# The map, the elevation grid, the textures and the fonts travel inside the .wasm file.
set(DATA ${CMAKE_SOURCE_DIR}/data)
set(STACK_OPTION STACK_SIZE)
if(EMSCRIPTEN_VERSION AND EMSCRIPTEN_VERSION VERSION_LESS 3.1.25)
  set(STACK_OPTION TOTAL_STACK)
endif()
target_compile_options(vila_verde PRIVATE -O3 -fno-exceptions -msimd128 -msse2)
target_link_options(vila_verde PRIVATE -O3 -fno-exceptions
  "SHELL:-s USE_GLFW=3" "SHELL:-s USE_WEBGL2=1" "SHELL:-s FULL_ES3=0" "SHELL:-s MIN_WEBGL_VERSION=2" "SHELL:-s MAX_WEBGL_VERSION=2"
  "SHELL:-s ALLOW_MEMORY_GROWTH=1" "SHELL:-s INITIAL_MEMORY=402653184" "SHELL:-s ${STACK_OPTION}=5242880"
  --no-entry "SHELL:-s ENVIRONMENT=web" "SHELL:-s ASSERTIONS=0"
  "SHELL:--embed-file ${DATA}/fonts@/data/fonts" "SHELL:--embed-file ${DATA}/textures@/data/textures")
foreach(NAME vila_verde.osm terrain_srtm1.asc buildings.geojson landuse.geojson traced.geojson centre.geojson heights.csv fronts.txt stories.json people.bin figures.bin)
  if(NAME IN_LIST VV_SQUEEZED)
    target_link_options(vila_verde PRIVATE "SHELL:--embed-file ${VV_PACKED}/${NAME}.z@/data/${NAME}.z")
  elseif(EXISTS ${DATA}/${NAME})
    target_link_options(vila_verde PRIVATE "SHELL:--embed-file ${DATA}/${NAME}@/data/${NAME}")
  endif()
endforeach()
set_target_properties(vila_verde PROPERTIES LINK_DEPENDS "${VV_PACK_TO}")
set_target_properties(vila_verde PROPERTIES SUFFIX ".js" OUTPUT_NAME "vila_verde")
set(WEB ${CMAKE_SOURCE_DIR}/web)
set(FONTS ${DATA}/fonts/Inter-Medium-latin.ttf ${DATA}/fonts/Inter-SemiBold-latin.ttf)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/index.html
  COMMAND ${CMAKE_COMMAND} -DWEB=${WEB} -DDATA=${DATA} -DOUT=${CMAKE_BINARY_DIR} -P ${WEB}/page.cmake
  DEPENDS vila_verde ${WEB}/index.html ${WEB}/page.cmake ${DATA}/history.json ${DATA}/embroidery.json ${DATA}/arms.png ${FONTS})
add_custom_target(page ALL DEPENDS ${CMAKE_BINARY_DIR}/index.html)
