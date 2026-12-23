#!/bin/bash
# Makes the two downloads of the version written in VERSION and puts them on GitHub under that number.
#
#   tools/release.sh           build, test, create the release, download both files again and compare them
#   tools/release.sh --build   only build and test; the files stay in dist/
#
# Before a new version: raise the number in VERSION, describe it in CHANGELOG.md with its two links, commit and push.
# Runs on Ubuntu, also inside Windows (WSL), and needs:
#   sudo apt install build-essential cmake ninja-build libglfw3-dev emscripten g++-mingw-w64-x86-64 python3 gh
# If Wine is installed, the Windows program is started as well.
set -euo pipefail
cd "$(dirname "$0")/.."

BROWSER=vila-verde-browser.html
WINDOWS=vila-verde-windows.exe
V=$(<VERSION)
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
stop() { echo "release.sh: $*" >&2; exit 1; }

[[ $V =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || stop "VERSION must hold a number like 1.2.0, not '$V'"
awk -v v="$V" '/^## /{on = $2 == v; next} on' CHANGELOG.md > "$TMP/notes.md"
for F in $BROWSER $WINDOWS; do
  grep -q "/releases/download/v$V/$F" "$TMP/notes.md" || stop "CHANGELOG.md has no section '## $V' with a link to v$V/$F"
done
if [[ ${1:-} != --build ]]; then
  [[ -z $(git status --porcelain) ]] || stop "there are changes that are not committed"
  git fetch -q origin main
  [[ $(git rev-parse HEAD) == $(git rev-parse origin/main) ]] || stop "this is not what is on GitHub in main: push first"
  if gh release view "v$V" >/dev/null 2>&1; then stop "version $V is already on GitHub: raise the number in VERSION"; fi
fi

echo "== Vila Verde 3D $V: scale check"
cmake -S . -B build-check -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-check
ctest --test-dir build-check --output-on-failure

echo "== Browser"
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-web
python3 tools/standalone.py build-web "dist/$BROWSER"

echo "== Windows"
cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release -DVV_STANDALONE=ON \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/windows/mingw.cmake" >/dev/null
cmake --build build-windows
cp build-windows/vila_verde.exe "dist/$WINDOWS"
if x86_64-w64-mingw32-objdump -p "dist/$WINDOWS" | grep -iE "DLL Name: (lib|vcruntime|msvcp)"; then
  stop "the Windows program needs a library that is not part of Windows"
fi
if command -v wine >/dev/null && WINEDEBUG=-all wine cmd /c ver >/dev/null 2>&1; then
  cp "dist/$WINDOWS" "$TMP"  # alone in a folder, as after a download
  (cd "$TMP" && WINEDEBUG=-all wine "$WINDOWS" --version | tr -d '\r' | grep -qx "Version $V") || stop "the Windows program does not start"
  (cd "$TMP" && WINEDEBUG=-all wine "$WINDOWS" --check) || stop "the Windows program fails the scale check"
else
  echo "Wine is not here: the Windows program was built but not started."
fi
ls -l dist
[[ ${1:-} != --build ]] || exit 0

echo "== GitHub"
gh release create "v$V" "dist/$BROWSER" "dist/$WINDOWS" --target "$(git rev-parse HEAD)" --title "Vila Verde 3D $V" \
  --notes-file "$TMP/notes.md"
mkdir "$TMP/again"
gh release download "v$V" --dir "$TMP/again"
for F in $BROWSER $WINDOWS; do cmp "dist/$F" "$TMP/again/$F"; done
echo "Version $V is on GitHub, and both downloads are identical to the files built here:"
echo "  https://github.com/JoelAzevedo/vila-verde-3d-render/releases/download/v$V/$BROWSER"
echo "  https://github.com/JoelAzevedo/vila-verde-3d-render/releases/download/v$V/$WINDOWS"
