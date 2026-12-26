#!/usr/bin/env python3
"""Packs the browser version into one .html file that opens with a double click: no web server, no installation, no network.

    python3 tools/standalone.py build-web dist/vila-verde-browser.html
"""
import base64
import gzip
import sys
import urllib.parse
from pathlib import Path

ICON = """<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64"><rect width="64" height="64" rx="13" fill="#6fb0d2"/>
<path d="M0 42q30-16 64 4v18H0z" fill="#33784a"/><path d="M15 57V31l17-13 17 13v26z" fill="#f7f2e6"/>
<path d="M12 34 32 17l20 17" fill="none" stroke="#ca4f33" stroke-width="6" stroke-linecap="round"/><path d="M28 43h8v14h-8z" fill="#295459"/></svg>"""


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    build, target = Path(sys.argv[1]), Path(sys.argv[2])
    version = (Path(__file__).resolve().parent.parent / "VERSION").read_text().strip()
    page = (build / "index.html").read_text(encoding="utf-8")
    parts = ""
    for kind in ("js", "wasm"):
        data = (build / f"vila_verde.{kind}").read_bytes()
        text = base64.b64encode(gzip.compress(data, 9, mtime=0)).decode()
        parts += f'<script type="text/plain" id="packed-{kind}">{text}</script>\n'
    mark, whole = "</script>\n</body>", "const whole=false;"
    assert page.count(mark) == 1 and page.count(whole) == 1 and page.count("</title>\n") == 1, "web/index.html has changed, adapt this script"
    for name in ("Inter-Medium-latin.ttf", "Inter-SemiBold-latin.ttf"):
        assert page.count(f"url({name})") == 1, "web/index.html has changed, adapt this script"
        font = base64.b64encode((build / name).read_bytes()).decode()
        page = page.replace(f"url({name})", f"url(data:font/ttf;base64,{font})")
    assert page.count('src="arms.png"') == 1, "web/index.html has changed, adapt this script"
    page = page.replace('src="arms.png"', f'src="data:image/png;base64,{base64.b64encode((build / "arms.png").read_bytes()).decode()}"')
    icon = urllib.parse.quote(ICON.replace("\n", ""), safe="/:=\" '")
    icon = icon.replace('"', "'")
    page = page.replace("</title>\n", f"</title>\n<meta name=\"version\" content=\"{version}\">\n<link rel=\"icon\" href=\"data:image/svg+xml,{icon}\">\n")
    # the program comes last, so that the opening screen need not wait until all of it has been read
    page = page.replace(whole, "const whole=true; ").replace(mark, "</script>\n" + parts + "</body>")
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(page, encoding="utf-8")
    print(f"{target}: version {version}, {target.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
