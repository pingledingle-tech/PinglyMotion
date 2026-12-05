#!/usr/bin/env python3
"""Puts "PinglyMotion in the browser" together for the website (WP-05, the front page's "Try it in your browser").

Copies the web build of the program (PinglyMotion.js, .wasm, .data and Qt's qtloader.js, from the web build
in .github/workflows/web.yml) next to our own page docs/tryweb/app.html, which becomes <out_dir>/index.html.
Qt's own page (PinglyMotion.html) is not published: ours has the six languages and a Content-Security-Policy
that lets the page load only its own files from this website (connect-src 'self'). From Qt's page it takes
only the name of the program's entry function.

Without a complete web build (the build failed), <out_dir>/index.html is docs/tryweb/unavailable.html, a short
note with links to the download and the mockup, so the front page's link never ends on a missing page.

Usage: python3 tools/site/build_tryweb.py <web build folder or "-"> <out_dir>
Prints "tryweb: program" or "tryweb: unavailable".
"""

import os
import re
import shutil
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PAGE_DIR = os.path.join(ROOT, "docs", "tryweb")
PROGRAM_FILES = ("PinglyMotion.js", "PinglyMotion.wasm", "PinglyMotion.data", "qtloader.js")
PAGE_FILES = ("app.js", "app.css")
ENTRY = re.compile(r"entryFunction:\s*window\.([A-Za-z_][A-Za-z0-9_]*)")
NAME = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


def entry_name(build):
    """The entry function Qt's page calls (window.<name>), or None."""
    path = os.path.join(build, "PinglyMotion.html")
    if not os.path.isfile(path):
        return None
    with open(path, encoding="utf-8") as f:
        m = ENTRY.search(f.read())
    return m.group(1) if m else None


def complete(build):
    return build != "-" and all(os.path.isfile(os.path.join(build, n)) and os.path.getsize(os.path.join(build, n)) > 0
                                for n in PROGRAM_FILES)


def build(build_dir, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for name in PAGE_FILES:
        shutil.copyfile(os.path.join(PAGE_DIR, name), os.path.join(out_dir, name))
    if not complete(build_dir):
        shutil.copyfile(os.path.join(PAGE_DIR, "unavailable.html"), os.path.join(out_dir, "index.html"))
        return "unavailable"
    for name in PROGRAM_FILES:
        shutil.copyfile(os.path.join(build_dir, name), os.path.join(out_dir, name))
    with open(os.path.join(PAGE_DIR, "app.html"), encoding="utf-8") as f:
        page = f.read()
    entry = entry_name(build_dir)
    if entry and NAME.match(entry):
        page = page.replace('<html lang="en">', '<html lang="en" data-entry="%s">' % entry, 1)
    with open(os.path.join(out_dir, "index.html"), "w", encoding="utf-8") as f:
        f.write(page)
    return "program"


def main(argv):
    if len(argv) != 3:
        print(__doc__.strip().splitlines()[-2], file=sys.stderr)
        return 2
    print("tryweb: " + build(argv[1], argv[2]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
