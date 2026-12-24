# Puts the page together: cmake -DWEB=web -DDATA=data -DOUT=build-web -P web/page.cmake
# The facts and the embroidery of the start screen and the size of the program go into it; the fonts and the arms lie next to it.
file(READ ${WEB}/index.html PAGE)
file(READ ${DATA}/history.json HISTORY)
string(REGEX REPLACE "^[ \n]*\\[|\\][ \n]*$" "" HISTORY "${HISTORY}")
string(REGEX REPLACE "\n *" "" HISTORY "${HISTORY}")
file(READ ${DATA}/embroidery.json STITCHES)
string(REGEX REPLACE "\n *" "" STITCHES "${STITCHES}")
file(SIZE ${OUT}/vila_verde.wasm BYTES)
string(REPLACE "/*history*/" "${HISTORY}" PAGE "${PAGE}")
string(REPLACE "/*embroidery*/{}" "${STITCHES}" PAGE "${PAGE}")
string(REPLACE "@WASM_BYTES@" "${BYTES}" PAGE "${PAGE}")
file(WRITE ${OUT}/index.html "${PAGE}")
file(COPY ${DATA}/fonts/Inter-Medium-latin.ttf ${DATA}/fonts/Inter-SemiBold-latin.ttf ${DATA}/arms.png DESTINATION ${OUT})
