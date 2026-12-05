#!/usr/bin/env python3
"""One menu for every page of the website (front page job 4, the project owner's front page wish of 5 Dec 2026).

The same eight entries, in the same order, in every language: Home, Try in the browser (the real program at app/),
Library, Script Lab, Script checker, Share as a link, Download, Manual. The labels come from the front page texts
(docs/site/<code>.json, keys menu_*). The front page and the manual put the menu in while they are built
(tools/site/build_front.py, tools/site/build_manual.py); the hand-written pages hold it between marks:

    <!--MENU en-->...<!--/MENU-->            (the language code after MENU; the page that is open is marked)

This script fills those marks in docs/download.html, privacy.html, library.html, pinglyscript.html, share.html and
scriptlab/index.html. tests/test_site_menu.py checks that every page is up to date and has the same entries.

Usage: python3 tools/site/build_menu.py          fill the marks
       python3 tools/site/build_menu.py --check  exit 1 when a page is not up to date
"""

import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "..", "docs")
SITE = os.path.join(DOCS, "site")

CODES = ["en", "no", "de", "pl", "nl", "ja"]
MANUAL_LANGS = ["en", "no", "de", "pl", "nl"]
KEYS = ["home", "try", "library", "scriptlab", "checker", "share", "download", "manual"]
# hand-written pages with menu marks: path below docs/, the way back to docs/, and which entry is the page itself
PAGES = [
    ("download.html", "", "download"),
    ("privacy.html", "", None),
    ("library.html", "", "library"),
    ("pinglyscript.html", "", "checker"),
    ("share.html", "", "share"),
    ("scriptlab/index.html", "../", "scriptlab"),
]
MARK = re.compile(r"<!--MENU (\w\w)-->.*?<!--/MENU-->", re.S)


def labels(code):
    with open(os.path.join(SITE, code + ".json"), encoding="utf-8") as f:
        t = json.load(f)
    return t["nav_site"], [t["menu_" + k] for k in KEYS]


def hrefs(code):
    home = "index.html" if code == "en" else "index.%s.html" % code
    manual = "manual.html" if code == "en" or code not in MANUAL_LANGS else "manual.%s.html" % code
    return [home, "app/?lang=%s" % code, "library.html#%s" % code, "scriptlab/", "pinglyscript.html#%s" % code,
            "share.html", "download.html#%s" % code, manual]


def items(code, prefix="", current=None):
    """The <li> entries of the menu; prefix leads back to docs/ (../ for scriptlab/)."""
    _, names = labels(code)
    out = []
    for key, name, href in zip(KEYS, names, hrefs(code)):
        mark = ' aria-current="page"' if key == current else ""
        out.append('<li><a href="%s%s"%s>%s</a></li>' % (prefix, href, mark, name))
    return out


def menu(code, prefix="", current=None):
    """The whole menu as the hand-written pages and the manual show it."""
    site, _ = labels(code)
    return '<nav class="site" aria-label="%s"><ul>%s</ul></nav>' % (site, "".join(items(code, prefix, current)))


def fill(text, prefix, current):
    return MARK.sub(lambda m: "<!--MENU %s-->%s<!--/MENU-->" % (m.group(1), menu(m.group(1), prefix, current)), text)


def main(argv):
    check = "--check" in argv
    stale = []
    for path, prefix, current in PAGES:
        full = os.path.join(DOCS, path)
        with open(full, encoding="utf-8") as f:
            old = f.read()
        if not MARK.search(old):
            raise SystemExit("%s has no <!--MENU xx--> mark" % path)
        new = fill(old, prefix, current)
        if new != old:
            if check:
                stale.append(path)
            else:
                with open(full, "w", encoding="utf-8") as f:
                    f.write(new)
    if stale:
        print("not up to date (run python3 tools/site/build_menu.py): " + ", ".join(stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
