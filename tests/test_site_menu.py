#!/usr/bin/env python3
"""One menu on every page of the website (front page job 4, 5 Dec 2026): the same eight entries in the same order,
in the page's language, and the open page marked. Run: python3 tests/test_site_menu.py"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "docs")
sys.path.insert(0, os.path.join(HERE, "..", "tools", "site"))
import build_menu as BM  # noqa: E402


def read(name):
    with open(os.path.join(DOCS, name), encoding="utf-8") as f:
        return f.read()


def menu_links(block):
    return re.findall(r'<li><a href="([^"]+)"( aria-current="page")?>', block)


class Menu(unittest.TestCase):
    def test_hand_pages_up_to_date(self):
        self.assertEqual(BM.main(["--check"]), 0, "run python3 tools/site/build_menu.py")

    def test_eight_entries_with_labels_in_every_language(self):
        for code in BM.CODES:
            site, names = BM.labels(code)
            self.assertTrue(site)
            self.assertEqual(len(names), 8, code)
            self.assertTrue(all(names), code)

    def test_front_pages(self):
        for code in BM.CODES:
            page = read("index.html" if code == "en" else "index.%s.html" % code)
            ul = re.search(r'<ul class="menu">(.*?)</ul>', page, re.S).group(1)
            links = menu_links(ul)
            self.assertEqual([h for h, _ in links], BM.hrefs(code), code)
            self.assertEqual([h for h, cur in links if cur], [BM.hrefs(code)[0]], code)

    def test_hand_pages(self):
        for path, prefix, current in BM.PAGES:
            page = read(path)
            marks = BM.MARK.findall(page)
            self.assertTrue(marks, path)
            for m in re.finditer(r"<!--MENU (\w\w)-->(.*?)<!--/MENU-->", page, re.S):
                code = m.group(1)
                links = menu_links(m.group(2))
                self.assertEqual([h for h, _ in links], [prefix + h for h in BM.hrefs(code)], (path, code))
                want = [prefix + BM.hrefs(code)[BM.KEYS.index(current)]] if current else []
                self.assertEqual([h for h, cur in links if cur], want, (path, code))

    def test_six_languages_on_the_pages_that_have_them(self):
        for path in ("download.html", "privacy.html", "library.html", "pinglyscript.html"):
            self.assertEqual(re.findall(r"<!--MENU (\w\w)-->", read(path)), BM.CODES, path)

    def test_manual_pages(self):
        for code in BM.MANUAL_LANGS:
            page = read("manual.html" if code == "en" else "manual.%s.html" % code)
            nav = re.search(r'<nav class="site" aria-label="[^"]+"><ul>(.*?)</ul></nav>', page, re.S).group(1)
            links = menu_links(nav)
            self.assertEqual([h for h, _ in links], BM.hrefs(code), code)
            self.assertEqual([h for h, cur in links if cur], [BM.hrefs(code)[-1]], code)

    def test_no_old_mockup_name_in_the_menu(self):
        # the mockup used to be called "Try in browser" in the menu; that name now means the real program
        for code in BM.CODES:
            self.assertEqual(BM.hrefs(code)[1], "app/?lang=%s" % code)


if __name__ == "__main__":
    unittest.main()
