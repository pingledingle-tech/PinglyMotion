#!/usr/bin/env python3
"""The website links to the clickable mockup, in every language: the front page explains it first in a section
of its own ("Try it in your browser", website part 2b). Since front page job 4 (5 Dec 2026) the one menu of every page
leads to the real program in the browser (app/), and the mockup is reached from that section.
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


def about(lang):
    # the section that explains the mockup is on the About page since the shorter front page (6 Dec 2026)
    return read("about.html" if lang == "en" else "about.%s.html" % lang)


class MockupLink(unittest.TestCase):
    def test_mockup_page_exists(self):
        self.assertTrue(os.path.isfile(os.path.join(DOCS, "mockup", "index.html")))

    def test_explained_on_every_front_page(self):
        labels = []
        for lang in LANGS:
            page = about(lang)
            sec = re.search(r'<section class="block split" id="try".*?</section>', page, re.S)
            self.assertIsNotNone(sec, lang)
            m = re.search(r'<a class="btn quiet" href="mockup/">([^<]+)</a>', sec.group(0))
            self.assertIsNotNone(m, lang)
            labels.append(m.group(1))
            # the explanation comes before the button
            self.assertLess(sec.group(0).index('class="note"'), m.start(), lang)
            self.assertIn('<li><a href="app/?lang=%s">' % lang, page, lang)
        self.assertEqual(len(set(labels)), len(LANGS))

    def test_menu_leads_to_the_real_program(self):
        for page in ("download.html", "privacy.html"):
            html = read(page)
            for lang in LANGS:
                nav = re.search(r'<article id="%s".*?<nav class="site".*?</nav>' % lang, html, re.S).group(0)
                self.assertIn('<a href="app/?lang=%s">' % lang, nav, (page, lang))

if __name__ == "__main__":
    unittest.main()
