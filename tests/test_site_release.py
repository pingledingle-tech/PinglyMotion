#!/usr/bin/env python3
"""The website offers one release, named once in docs/site/release.json.

- The front pages (six languages) and docs/download.html (six languages) point at that release and at the file
  names the release workflow makes (PinglyMotion-v<version>-windows.zip, ...-linux-x86_64.AppImage).
- No download link on the site names another version.
- The pages are up to date with tools/site/build_front.py and tools/site/sync_release.py.
Run: python3 tests/test_site_release.py"""

import glob
import importlib.util
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
DOCS = os.path.join(ROOT, "docs")
REPO = "https://github.com/pingledingle-tech/PinglyMotion"


def load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(ROOT, "tools", "site", name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


VERSION = json.loads(read(os.path.join(DOCS, "site", "release.json")))["version"]
PAGES = ["index.html"] + ["index.%s.html" % c for c in ("no", "de", "pl", "nl", "ja")] + ["download.html"]


class SiteRelease(unittest.TestCase):
    def test_version_looks_right(self):
        self.assertRegex(VERSION, r"^\d+\.\d+\.\d+(-beta\.\d+)?$")

    def test_pages_offer_the_release(self):
        win = "%s/releases/download/v%s/PinglyMotion-v%s-windows.zip" % (REPO, VERSION, VERSION)
        lin = "%s/releases/download/v%s/PinglyMotion-v%s-linux-x86_64.AppImage" % (REPO, VERSION, VERSION)
        tag = "%s/releases/tag/v%s" % (REPO, VERSION)
        for name in PAGES:
            page = read(os.path.join(DOCS, name))
            self.assertIn(win, page, name)
            self.assertIn(lin, page, name)
            self.assertIn(tag, page, name)

    def test_no_download_link_to_another_version(self):
        for path in glob.glob(os.path.join(DOCS, "*.html")):
            page = read(path)
            for ver in re.findall(r"/releases/(?:download|tag)/v([^/\"]+)", page):
                self.assertEqual(ver, VERSION, os.path.basename(path))
            for a, b in re.findall(r"/releases/download/v([^/]+)/PinglyMotion-v([^-]+(?:-beta\.\d+)?)-", page):
                self.assertEqual(a, b, os.path.basename(path))

    def test_front_pages_up_to_date(self):
        self.assertEqual(load("build_front").main(["--check"]), 0)

    def test_download_page_up_to_date(self):
        self.assertEqual(load("sync_release").main(["--check"]), 0)


if __name__ == "__main__":
    unittest.main()
