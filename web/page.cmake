# Puts the page together: cmake -DWEB=web -DDATA=data -DOUT=build-web -P web/page.cmake
# The facts of the start screen and the size of the program go into it; the fonts lie next to it.
file(READ ${WEB}/index.html PAGE)
file(READ ${DATA}/history.json HISTORY)
string(REGEX REPLACE "^[ \n]*\\[|\\][ \n]*$" "" HISTORY "${HISTORY}")
string(REGEX REPLACE "\n *" "" HISTORY "${HISTORY}")
file(SIZE ${OUT}/vila_verde.wasm BYTES)
string(REPLACE "/*history*/" "${HISTORY}" PAGE "${PAGE}")
string(REPLACE "@WASM_BYTES@" "${BYTES}" PAGE "${PAGE}")
file(WRITE ${OUT}/index.html "${PAGE}")
file(COPY ${DATA}/fonts/Inter-Medium-latin.ttf ${DATA}/fonts/Inter-SemiBold-latin.ttf DESTINATION ${OUT})
