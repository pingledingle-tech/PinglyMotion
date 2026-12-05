#!/usr/bin/env python3
"""The website's library page (docs/library.html, WP-18): its clip list matches library/index.json and holds only
clips from sources whose licence allows passing them on, every listed file exists, the website build copies exactly
those files, the page has six languages with the licence facts it must say, and the front page links to it.
The page in a browser (search, filters, preview, download) is tested by tools/web/library/page_test.mjs.
Licensed under the GNU General Public License version 2 or later."""
import copy
import json
import os
import re
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
CODES = ["en", "no", "de", "pl", "nl", "ja"]
sys.path.insert(0, os.path.join(ROOT, "tools", "site"))
import build_library  # noqa: E402


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def article(page, code):
    m = re.search(r'<article id="%s".*?</article>' % code, page, re.S)
    return m.group(0) if m else ""


class ClipList(unittest.TestCase):
    index = build_library.load_index()
    data = json.loads(read("docs", "library_page", "clips.json"))

    def test_up_to_date(self):
        self.assertEqual(read("docs", "library_page", "clips.json"), build_library.render(build_library.build(self.index)),
                         "run python3 tools/site/build_library.py")

    def test_only_allowed_sources(self):
        # a new source needs a licence check in docs/packages/WP-18-library-page.md and a change here
        self.assertEqual(sorted(build_library.ALLOWED), ["cmu", "mesh2motion"])
        self.assertEqual(sorted(self.data["sources"]), ["cmu", "mesh2motion"])
        for c in self.data["clips"]:
            self.assertIn(c["source"], build_library.ALLOWED, c["id"])
            self.assertTrue(c["file"].startswith(c["source"] + "/") and c["file"].endswith(".bvh"), c["id"])

    def test_every_clip_of_the_library_is_listed_once(self):
        self.assertEqual(sorted(c["id"] for c in self.data["clips"]), sorted(c["id"] for c in self.index["clips"]))
        self.assertEqual(len(self.data["clips"]), 531)

    def test_files_exist(self):
        for c in self.data["clips"]:
            path = os.path.join(ROOT, "library", *c["file"].split("/"))
            self.assertTrue(os.path.isfile(path), c["file"])
            self.assertEqual(os.path.getsize(path), c["bytes"], c["file"])

    def test_credit_and_licence_per_source(self):
        s = self.data["sources"]
        self.assertEqual(s["mesh2motion"]["licence"], "CC0 1.0")
        self.assertIn("NSF EIA-0196217", s["cmu"]["credit"])
        self.assertIn("no formal licence text", s["cmu"]["licence"])
        for k, v in s.items():
            self.assertTrue(v["licence_url"].startswith(("https://", "http://mocap.cs.cmu.edu/")), k)
            self.assertTrue(v["credit"], k)

    def test_an_unknown_source_stops_the_build(self):
        bad = copy.deepcopy(self.index)
        bad["clips"][0]["source"] = "kimodo"
        bad["clips"][0]["file"] = "kimodo/x.bvh"
        with self.assertRaises(build_library.BuildError):
            build_library.build(bad)

    def test_a_path_outside_the_source_folder_stops_the_build(self):
        for path in ("cmu/../private/x.bvh", "/etc/passwd", "mesh2motion/x.bvh", "cmu/x.anim"):
            bad = copy.deepcopy(self.index)
            first = next(c for c in bad["clips"] if c["source"] == "cmu")
            first["file"] = path
            with self.assertRaises(build_library.BuildError, msg=path):
                build_library.build(bad)

    def test_site_copy_holds_exactly_the_listed_files(self):
        with tempfile.TemporaryDirectory() as site:
            self.assertEqual(build_library.copy_site(self.data, site, self.index), len(self.data["clips"]))
            found = set()
            for base, _dirs, files in os.walk(os.path.join(site, "library", "bvh")):
                for f in files:
                    found.add(os.path.relpath(os.path.join(base, f), os.path.join(site, "library", "bvh")).replace(os.sep, "/"))
            self.assertEqual(found, {c["file"] for c in self.data["clips"]})
            self.assertTrue(os.path.isfile(os.path.join(site, "library", "clips.json")))
            self.assertTrue(os.path.isfile(os.path.join(site, "library", "library.js")))


class Page(unittest.TestCase):
    page = read("docs", "library.html")
    script = read("docs", "library_page", "library.js")

    def test_six_languages(self):
        self.assertEqual(re.findall(r'<article id="(\w+)"', self.page), CODES)
        m = json.loads(re.search(r'<script type="application/json" id="i18n">(.*?)</script>', self.page, re.S).group(1))
        self.assertEqual(sorted(m), sorted(CODES))
        keys = set(m["en"])
        for code in CODES:
            self.assertEqual(set(m[code]), keys, code)
            a = article(self.page, code)
            self.assertEqual("draft-note" in a, code in ("de", "pl", "nl", "ja"), code)
            self.assertIn('href="%s"' % ("index.html" if code == "en" else "index.%s.html" % code), a, code)
            self.assertIn('href="library.html#%s" aria-current="page"' % code, a, code)

    def test_every_text_the_script_asks_for_exists(self):
        m = json.loads(re.search(r'<script type="application/json" id="i18n">(.*?)</script>', self.page, re.S).group(1))
        asked = set(re.findall(r"t\('(lib_\w+)'", self.script)) | set(re.findall(r'data-t="(lib_\w+)"', self.page))
        asked |= {"lib_" + v["key"] for v in json.loads(read("docs", "library_page", "clips.json"))["sources"].values()}
        for k in asked:
            self.assertIn(k, m["en"], k)

    def test_licence_facts_in_every_language(self):
        n = str(len(json.loads(read("docs", "library_page", "clips.json"))["clips"]))
        for code in CODES:
            a = article(self.page, code)
            for fact in (n, "CC0 1.0", "may be copied, modified, or redistributed without permission", "Mesh2Motion",
                         "CMU Graphics Lab Motion Capture Database", "BVH", "/blob/main/CREDITS.md", "/tree/main/library"):
                self.assertIn(fact, a, (code, fact))
        en = article(self.page, "en")
        self.assertIn("We are hobbyists", en)
        self.assertIn("not legal advice", en)
        self.assertIn("There is no formal licence text", en)

    def test_no_claims_or_sources_we_must_not_name(self):
        low = self.page.lower() + self.script.lower()
        for word in ("aurora", "iso ", "certified", "certificate", "guarantee", "endorsed by linden", "kimodo",
                     "100style", "quaternius", "mixamo", "for sale"):
            self.assertNotIn(word, low, word)

    def test_only_this_repository_and_the_sources_are_linked(self):
        allowed = ("https://github.com/pingledingle-tech/PinglyMotion", "https://creativecommons.org/", "http://mocap.cs.cmu.edu",
                   "https://github.com/Mesh2Motion/mesh2motion-app")
        for url in re.findall(r'href="(https?://[^"]+)"', self.page):
            self.assertTrue(url.startswith(allowed), url)

    def test_the_script_fetches_only_from_this_site(self):
        for url in re.findall(r"fetch\(([^)]*)\)", self.script):
            self.assertTrue(url.startswith(("'library/", "\"library/")), url)

    def test_published_and_linked(self):
        self.assertIn('"library.html"', read("tools", "site", "build_status.py"))
        pages = read(".github", "workflows", "pages.yml")
        self.assertIn("python3 tools/site/build_library.py --site _site", pages)
        self.assertIn("- library/**", pages)
        for code in CODES:
            front = read("docs", "index.html" if code == "en" else "index.%s.html" % code)
            self.assertIn('href="library.html#%s"' % code, front, code)


if __name__ == "__main__":
    unittest.main()
