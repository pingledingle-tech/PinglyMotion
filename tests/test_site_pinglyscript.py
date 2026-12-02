#!/usr/bin/env python3
"""The website page about pinglyscript (docs/pinglyscript.html): six languages like the other pages, the
facts it must say (a simulation, not Second Life; glibc 2.35; --version; the download script for Claude
sessions), links only to this repository, published by the page builder, linked from the front page.
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
REPO = "https://github.com/pingledingle-tech/PinglyMotion"
CODES = ["en", "no", "de", "pl", "nl", "ja"]
sys.path.insert(0, os.path.join(ROOT, "tools", "site"))


def read(*parts):
    with open(os.path.join(DOCS, *parts), encoding="utf-8") as f:
        return f.read()


def article(page, code):
    m = re.search(r'<article id="%s".*?</article>' % code, page, re.S)
    return m.group(0) if m else ""


class Page(unittest.TestCase):
    page = read("pinglyscript.html")

    def test_six_languages_and_their_texts(self):
        self.assertEqual(re.findall(r'<article id="(\w+)"', self.page), CODES)
        m = json.loads(re.search(r'<script type="application/json" id="i18n">(.*?)</script>', self.page, re.S).group(1))
        self.assertEqual(sorted(m), sorted(CODES))
        for code in CODES:
            a = article(self.page, code)
            for section in ("what", "who", "does", "not", "dl", "use", "ver", "safe"):
                self.assertIn('<section aria-labelledby="%s-%s">' % (code, section), a, (code, section))
            # the AI translations say so; English and Norwegian are the owner's languages
            self.assertEqual("draft-note" in a, code in ("de", "pl", "nl", "ja"), code)
            self.assertIn('href="%s"' % ("index.html" if code == "en" else "index.%s.html" % code), a, code)

    def test_facts_in_every_language(self):
        for code in CODES:
            a = article(self.page, code)
            for fact in ("glibc 2.35", "pinglyscript --version", "0.3.0-beta.3-12-e92f9e2", "tools/get_pinglyscript.sh",
                         "--keep tests/bin", "pinglyscript check hud.lsl", "SLua", "514",
                         "releases/download/latest/PinglyMotion-latest-windows.zip",
                         "releases/download/latest/pinglyscript-latest-linux.tar.gz",
                         "blob/main/docs/VSCODE.md", "blob/main/docs/SCRIPT_CLI.md"):
                self.assertIn(fact, a, (code, fact))
        en = article(self.page, "en")
        self.assertIn("The sandbox is a simulation, not Second Life.", en)
        self.assertIn("there is no certificate", en)
        self.assertIn("not signed", en)

    def test_no_claims_we_must_not_make(self):
        low = self.page.lower()
        for word in ("aurora", "iso ", "certified", "guarantee", "endorsed by linden"):
            self.assertNotIn(word, low, word)

    def test_one_style_file_no_outside_requests(self):
        self.assertIn('<link rel="stylesheet" href="site.css">', self.page)
        self.assertNotIn("<style", self.page)
        self.assertEqual(re.findall(r'<script src="([^"]*)"', self.page), ["site.js"])
        self.assertEqual(re.findall(r'\bsrc="([^"]*)"', self.page), ["site.js"])
        for url in re.findall(r'href="(https?://[^"]+)"', self.page):
            self.assertTrue(url.startswith(REPO), url)

    def test_no_personal_data(self):
        self.assertIsNone(re.search(r"[\w.+-]+@[\w-]+\.[\w.]+", self.page))
        self.assertIsNone(re.search(r"C:\\Users|/home/|/Users/", self.page))

    def test_published_and_linked(self):
        import build_status as b
        self.assertIn("pinglyscript.html", b.EXTRA_FILES)
        self.assertIn("docs/pinglyscript.html", read("..", ".github", "workflows", "pages.yml"))
        for code in CODES:
            front = read("index.html" if code == "en" else "index.%s.html" % code)
            self.assertIn('href="pinglyscript.html#%s"' % code, front, code)

    def test_code_blocks_scroll_inside(self):
        css = read("site.css")
        self.assertRegex(css, r"\npre\{[^}]*overflow-x:auto")


if __name__ == "__main__":
    unittest.main()
