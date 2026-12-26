#!/usr/bin/env python3
"""Puts the web site together: the page, the program, the light edition for phones and the picture that links to the page show.

    python3 tools/site.py build-web dist/site [build-light]

tools/release.sh puts the result on the branch "gh-pages", from where GitHub Pages serves it.
"""
import shutil
import sys
import urllib.parse
from pathlib import Path

from standalone import ICON

ADDRESS = "https://joelazevedo.github.io/vila-verde-3d-render/"
NAME = "Vila Verde 3D render"
ABOUT = ("Ande a pé por Vila Verde (Braga), à escala real, sem instalar nada. "
         "Walk through Vila Verde (Braga, Portugal) at real scale, with nothing to install.")
HEAD = f"""<meta property="og:type" content="website">
<meta property="og:site_name" content="{NAME}">
<meta property="og:title" content="{NAME}">
<meta property="og:description" content="{ABOUT}">
<meta property="og:url" content="{ADDRESS}">
<meta property="og:image" content="{ADDRESS}preview.jpg">
<meta property="og:image:width" content="1200">
<meta property="og:image:height" content="630">
<meta property="og:locale" content="pt_PT">
<meta property="og:locale:alternate" content="en_GB">
<meta name="twitter:card" content="summary_large_image">
<meta name="theme-color" content="#d6c8ac">
<link rel="canonical" href="{ADDRESS}">
"""


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    root = Path(__file__).resolve().parent.parent
    build, target = Path(sys.argv[1]), Path(sys.argv[2])
    light = Path(sys.argv[3]) if len(sys.argv) == 4 else None
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    for name in ("vila_verde.js", "vila_verde.wasm", "arms.png", "Inter-Medium-latin.ttf", "Inter-SemiBold-latin.ttf"):
        shutil.copy(build / name, target)
    page = (build / "index.html").read_text(encoding="utf-8")
    if light:
        (target / "light").mkdir()
        for name in ("vila_verde.js", "vila_verde.wasm"):
            shutil.copy(light / name, target / "light")
        assert page.count("@LIGHT_BYTES@") == 1, "web/index.html has changed, adapt this script"
        page = page.replace("@LIGHT_BYTES@", str((light / "vila_verde.wasm").stat().st_size))
        page = page.replace("@VERSION@", (root / "VERSION").read_text().strip())
    icon = urllib.parse.quote(ICON.replace("\n", ""), safe="/:=\" '").replace('"', "'")
    assert page.count("</title>\n") == 1, "web/index.html has changed, adapt this script"
    page = page.replace("</title>\n", f"</title>\n<link rel=\"icon\" href=\"data:image/svg+xml,{icon}\">\n{HEAD}")
    (target / "index.html").write_text(page, encoding="utf-8")
    shutil.copy(root / "docs/images/preview.jpg", target)
    shutil.copy(root / "data/fonts/Inter-LICENSE.txt", target)
    (target / ".nojekyll").touch()  # GitHub is to serve the files as they are
    print(f"{target}: {sum(f.stat().st_size for f in target.rglob('*') if f.is_file()) / 1e6:.1f} MB")


main()
