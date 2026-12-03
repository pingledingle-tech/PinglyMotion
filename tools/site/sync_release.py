#!/usr/bin/env python3
"""Keeps the download links of the website on one release.

docs/site/release.json holds the version the download buttons point to (for example "0.3.0-beta.3").
The front pages take it from there (tools/site/build_front.py). This script puts the same version into the
download links and the first sentence of docs/download.html, in every language. Texts that name an older
version on purpose (for example "Version 0.3.0-beta.2 does not tell you ...") are left alone.

To switch the site to a new release: edit docs/site/release.json, then run
    python3 tools/site/sync_release.py && python3 tools/site/build_front.py
tests/test_site_release.py fails when the pages and release.json disagree, or when a link points at a file
name the release does not have.

Usage: python3 tools/site/sync_release.py          write docs/download.html
       python3 tools/site/sync_release.py --check  exit 1 when it is not up to date
"""

import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "..", "docs")
VER = r"\d+\.\d+\.\d+(?:-[a-z]+\.\d+)?"
# the three places on the download page that must name the offered release
PATTERNS = [
    (re.compile(r"/releases/download/v%s/PinglyMotion-v%s-" % (VER, VER)),
     lambda v: "/releases/download/v%s/PinglyMotion-v%s-" % (v, v)),
    (re.compile(r"/releases/tag/v%s\"" % VER), lambda v: "/releases/tag/v%s\"" % v),
    (re.compile(r"<p>PinglyMotion %s" % VER), lambda v: "<p>PinglyMotion %s" % v),
]


def release():
    with open(os.path.join(DOCS, "site", "release.json"), encoding="utf-8") as f:
        return json.load(f)["version"]


def synced(text, version):
    for pat, rep in PATTERNS:
        text = pat.sub(lambda m: rep(version), text)
    return text


def main(argv):
    path = os.path.join(DOCS, "download.html")
    with open(path, encoding="utf-8") as f:
        old = f.read()
    new = synced(old, release())
    if new == old:
        return 0
    if "--check" in argv:
        print("docs/download.html is not up to date (run python3 tools/site/sync_release.py)")
        return 1
    with open(path, "w", encoding="utf-8") as f:
        f.write(new)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
