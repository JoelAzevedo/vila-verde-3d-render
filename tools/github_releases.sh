#!/bin/bash
# Publishes what is missing among the releases on GitHub: one for every version in CHANGELOG.md whose files are in the branch
# "downloads". The text is the version's own part of CHANGELOG.md. Run by .github/workflows/releases.yml, which starts when a tag
# such as v2.15.0 is pushed; tools/release.sh does that at its end.
set -euo pipefail
cd "$(dirname "$0")/.."
git fetch -q origin downloads:refs/remotes/origin/downloads
files=$(mktemp -d)
there=$(gh release list --limit 500 --json tagName --jq '.[].tagName')
newest=$(grep -m1 -oP '^## \K[0-9.]+$' CHANGELOG.md)
grep -oP '^## \K[0-9.]+$' CHANGELOG.md | tac | while read -r v; do  # the oldest first
  grep -qxF "v$v" <<<"$there" && continue
  for f in "vila-verde-$v-windows.exe" "vila-verde-$v-browser.zip"; do
    git cat-file -e "origin/downloads:$v/$f" 2>/dev/null || continue 2
    git show "origin/downloads:$v/$f" >"$files/$f"
  done
  at=$(git log --reverse --format=%H main -- VERSION | while read -r c; do
    if [ "$(git show "$c:VERSION" 2>/dev/null | tr -d '[:space:]')" = "$v" ]; then echo "$c"; break; fi
  done || true)
  # its part of the list, without the links: the files are right below the text
  awk -v v="$v" '$0 == "## " v {on = 1; next} /^## / {on = 0} on' CHANGELOG.md |
    awk '/^20[0-9][0-9]-/ {print substr($0, 1, 10)} /^\*\*Portugu/ {on = 1; print ""} on' |
    awk '/^  [^ ]/ {printf " %s", substr($0, 3); next} {if (NR > 1) print ""; printf "%s", $0} END {print ""}' >"$files/notes.md"  # one line a point
  gh release create "v$v" "$files/vila-verde-$v-windows.exe" "$files/vila-verde-$v-browser.zip" --target "$at" \
    --title "Vila Verde 3D render $v" --notes-file "$files/notes.md" --latest="$([ "$v" = "$newest" ] && echo true || echo false)"
  rm -f "$files"/*
done
