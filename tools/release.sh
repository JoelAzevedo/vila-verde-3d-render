#!/bin/bash
# Makes the two downloads of the version written in VERSION and the web page, and puts them on GitHub.
#
#   tools/release.sh           build, test and push the files to the branches "downloads" and "gh-pages"
#   tools/release.sh --build   only build and test; the files stay in dist/
#
# The branch "downloads" has a history of its own, apart from the code. It holds one folder for each version and the folder
# "latest" with the newest one, so the links to the newest version never change.
# The branch "gh-pages" holds only the newest page, which GitHub Pages shows at https://joelazevedo.github.io/vila-verde-3d-render/
#
# Before a new version: raise the number in VERSION, describe it in CHANGELOG.md with its two links, commit and push.
# Runs on Ubuntu, also inside Windows (WSL), and needs:
#   sudo apt install build-essential cmake ninja-build libglfw3-dev emscripten g++-mingw-w64-x86-64 python3 python3-pil git
# If Wine is installed, the Windows program is started as well.
set -euo pipefail
cd "$(dirname "$0")/.."

V=$(<VERSION)
LINKS=https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads
BROWSER=vila-verde-$V-browser.zip
WINDOWS=vila-verde-$V-windows.exe
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
stop() { echo "release.sh: $*" >&2; exit 1; }

[[ $V =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || stop "VERSION must hold a number like 1.2.0, not '$V'"
awk -v v="$V" '/^## /{on = $2 == v; next} on' CHANGELOG.md > "$TMP/notes.md"
for F in "$BROWSER" "$WINDOWS"; do
  grep -qF "$LINKS/$V/$F" "$TMP/notes.md" || stop "CHANGELOG.md needs a section '## $V' with the link $LINKS/$V/$F"
done
EARLIER=
if [[ ${1:-} != --build ]]; then
  [[ -z $(git status --porcelain) ]] || stop "there are changes that are not committed"
  git fetch -q origin main
  [[ $(git rev-parse HEAD) == $(git rev-parse FETCH_HEAD) ]] || stop "this is not what is on GitHub in main: push first"
  if git fetch -q origin downloads 2>/dev/null; then
    EARLIER=$(git rev-parse FETCH_HEAD)
    if git cat-file -e "$EARLIER:$V" 2>/dev/null; then stop "version $V is already on GitHub: raise the number in VERSION"; fi
  fi
fi

echo "== Vila Verde 3D render $V: scale check"
cmake -S . -B build-check -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-check
ctest --test-dir build-check --output-on-failure

echo "== Browser"
rm -rf dist
emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build build-web
python3 tools/standalone.py build-web "dist/${BROWSER%.zip}.html"
(cd dist && python3 -m zipfile -c "$BROWSER" "${BROWSER%.zip}.html")  # GitHub would show an .html as text instead of saving it

echo "== Light edition for phones, and the web page with both"
emcmake cmake -S . -B build-light -G Ninja -DCMAKE_BUILD_TYPE=Release -DVV_LIGHT=ON >/dev/null
cmake --build build-light
python3 tools/site.py build-web dist/site build-light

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
export GIT_INDEX_FILE=$TMP/index  # puts the commit together without touching the working folder
[[ -z $EARLIER ]] || git read-tree "$EARLIER"
put() { git update-index --add --cacheinfo "100644,$1,$2"; }
B=$(git hash-object -w --no-filters "dist/$BROWSER")
W=$(git hash-object -w --no-filters "dist/$WINDOWS")
put "$B" "$V/$BROWSER"
put "$W" "$V/$WINDOWS"
put "$B" latest/vila-verde-browser.zip
put "$W" latest/vila-verde-windows.exe
put "$(git hash-object -w --stdin <<END
# Descarregar / Download

Versões prontas a usar do [Vila Verde 3D render](https://github.com/JoelAzevedo/vila-verde-3d-render), uma pasta por versão.
A pasta \`latest\` tem a mais recente, que é a $V.<br>
Ready-to-use versions of [Vila Verde 3D render](https://github.com/JoelAzevedo/vila-verde-3d-render), one folder each.
The folder \`latest\` holds the newest, which is $V.

[O que mudou em cada versão / What changed in each version](https://github.com/JoelAzevedo/vila-verde-3d-render/blob/main/CHANGELOG.md)
END
)" README.md
COMMIT=$(git commit-tree "$(git write-tree)" ${EARLIER:+-p "$EARLIER"} -m "Version $V")
rm -f "$GIT_INDEX_FILE"
while read -r F; do put "$(git hash-object -w --no-filters "dist/site/$F")" "$F"; done < <(cd dist/site && find . -type f -printf '%P\n')
PAGE=$(git commit-tree "$(git write-tree)" -m "Web page, version $V")  # without the earlier ones, which nobody needs
unset GIT_INDEX_FILE
git push -q origin "$COMMIT:refs/heads/downloads"
git push -q --force origin "$PAGE:refs/heads/gh-pages"
# the tag starts .github/workflows/releases.yml, which gives the version its release
git tag "v$V" 2>/dev/null || true
git push -q origin "v$V" 2>/dev/null || echo "The tag v$V could not be pushed. The release has to be made by hand on GitHub."
echo "Version $V is on GitHub:"
echo "  $LINKS/$V/$BROWSER"
echo "  $LINKS/$V/$WINDOWS"
echo "The web page follows in a minute or two: https://joelazevedo.github.io/vila-verde-3d-render/"
