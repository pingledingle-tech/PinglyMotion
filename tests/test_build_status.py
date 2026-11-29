#!/usr/bin/env python3
"""Tests for tools/site/build_status.py. Run: python3 tests/test_build_status.py"""

import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "site"))

import build_status as b  # noqa: E402

class Tests(unittest.TestCase):
    def test_build_section(self):
        numbers = {"days": 7, "runs_read": 3, "median_minutes": {"linux": 12.0, "<b>x</b>": 25.0},
                   "wasted_runs": 2, "wasted_minutes": 17.0, "cache": (4 * 1024 ** 3, 7)}
        out = b.render_build(numbers)
        self.assertIn("<li>linux: 12 min</li>", out)
        self.assertIn("&lt;b&gt;x&lt;/b&gt;", out)
        self.assertNotIn("<b>x</b>", out)
        self.assertIn("4.0 GiB of 10 GiB used (40%), 7 caches", out)
        self.assertIn("17 min in 2 builds", out)
        self.assertIn("could not be loaded", b.render_build(None))
        self.assertIn("Could not be read", b.render_build(dict(numbers, cache=None)))
        self.assertIn("No finished builds", b.render_build(dict(numbers, median_minutes={})))

    def test_build_section_into_real_page(self):
        with open(os.path.join(HERE, "..", "docs", "index.html"), encoding="utf-8") as f:
            page = f.read()
        self.assertEqual(page.count(b.BUILD_START), 1)
        out = b.insert_build(page, b.render_build(None))
        self.assertEqual(out.count(b.BUILD_START), 1)
        self.assertIn("Build status", out)
        self.assertLess(out.index("Build status"), out.index("</main>"))
        self.assertEqual(b.insert_build("<p></p>", "x"), "<p></p>")

    def test_site_pages(self):
        import re
        import tempfile
        docs = os.path.join(HERE, "..", "docs")
        for name in b.FRONT_PAGES + b.EXTRA_FILES:
            self.assertTrue(os.path.exists(os.path.join(docs, name)), name)
        def read(name):
            with open(os.path.join(docs, name), encoding="utf-8") as f:
                return f.read()
        for name in ["index.html", "download.html", "privacy.html"]:
            page = read(name)
            # download and privacy: six languages, each with the footer links to the policy pages;
            # the front page has one file per language (index.no.html and so on)
            if name == "index.html":
                self.assertIn('href="privacy.html#en"', page)
                self.assertIn('href="index.no.html"', page)
            else:
                self.assertEqual(len(re.findall(r"<article id=", page)), 6, name)
                self.assertEqual(page.count("privacy.html#") >= 5, True, name)
            # nothing is loaded from another site
            self.assertIsNone(re.search(r'(src|href)="https?://(?!github\.com/pingledingle-tech|docs\.github\.com|huggingface)[^"]*"[^>]*rel="stylesheet"', page))
            self.assertNotIn("<script src=\"http", page)
        for name in ["index.html", "download.html", "privacy.html"]:
            self.assertNotIn("code-signing", read(name), name)
        with tempfile.TemporaryDirectory() as out:
            old_build = b.fetch_build
            b.fetch_build = lambda repo, token: None
            try:
                self.assertEqual(b.main(["build_status.py", out]), 0)
            finally:
                b.fetch_build = old_build
            for name in b.FRONT_PAGES + b.EXTRA_FILES:
                self.assertTrue(os.path.exists(os.path.join(out, name)), name)

if __name__ == "__main__":
    unittest.main()
