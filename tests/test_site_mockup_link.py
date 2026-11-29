#!/usr/bin/env python3
"""The website links to the clickable mockup, in every language: the front page explains it first in a section
of its own ("Try it in your browser", website part 2b), and the download and privacy pages have it in their menu.
Run: python3 tests/test_site_mockup_link.py"""

import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "docs")
LANGS = ["en", "no", "de", "pl", "nl", "ja"]


def read(name):
    with open(os.path.join(DOCS, name), encoding="utf-8") as f:
        return f.read()


def front(lang):
    return read("index.html" if lang == "en" else "index.%s.html" % lang)


class MockupLink(unittest.TestCase):
    def test_mockup_page_exists(self):
        self.assertTrue(os.path.isfile(os.path.join(DOCS, "mockup", "index.html")))

    def test_explained_on_every_front_page(self):
        labels = []
        for lang in LANGS:
            page = front(lang)
            sec = re.search(r'<section class="block split" id="try".*?</section>', page, re.S)
            self.assertIsNotNone(sec, lang)
            m = re.search(r'<a class="btn quiet" href="mockup/">([^<]+)</a>', sec.group(0))
            self.assertIsNotNone(m, lang)
            labels.append(m.group(1))
            # the explanation comes before the button
            self.assertLess(sec.group(0).index('class="note"'), m.start(), lang)
            self.assertIn('<li><a href="#try">', page, lang)
        self.assertEqual(len(set(labels)), len(LANGS))

    def test_nav_item_on_every_site_page(self):
        for page in ("download.html", "privacy.html"):
            html = read(page)
            for lang in LANGS:
                nav = re.search(r'<article id="%s".*?<nav class="site".*?</nav>' % lang, html, re.S).group(0)
                self.assertIn('<a href="mockup/">', nav, (page, lang))


if __name__ == "__main__":
    unittest.main()
