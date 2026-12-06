#!/usr/bin/env python3
"""The small moving figures on the front page (docs/preview/, tools/site/build_preview.py).

- docs/preview/clips.json is up to date with library/ and holds only Mesh2Motion clips (CC0 1.0); the builder refuses
  any other source, so private or training clips can never reach the website through it.
- Every front page (six languages) has the section with four figures, a text for screen readers on each, the
  pause button with both of its texts, the credit line and the script; every language has every text.
- The script stops the figures for prefers-reduced-motion and when they are out of sight, and fetches nothing but
  its own clip file.
- The Pages workflow copies the figures to the website.
The browser test is tools/web/preview/page_test.mjs (workflow site-front-preview.yml).
Run: python3 tests/test_site_front_preview.py"""

import importlib.util
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
DOCS = os.path.join(ROOT, "docs")
CODES = ["en", "no", "de", "pl", "nl", "ja"]
KEYS = ["mv_eyebrow", "mv_h", "mv_intro", "mv1", "mv2", "mv3", "mv4", "mv1_alt", "mv2_alt", "mv3_alt", "mv4_alt",
        "mv_pause", "mv_play", "mv_credit"]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


BP = load("build_preview", os.path.join(ROOT, "tools", "site", "build_preview.py"))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def page(code):
    # on the About page since the shorter front page (6 Dec 2026); the front page has the full-screen scenes instead
    return read("docs", "about.html" if code == "en" else "about.%s.html" % code)


class ClipFile(unittest.TestCase):
    def test_up_to_date(self):
        self.assertEqual(BP.main(["--check"]), 0, "run python3 tools/site/build_preview.py")

    def test_only_public_cc0_clips(self):
        data = json.loads(read("docs", "preview", "clips.json"))
        index = dict((c["id"], c) for c in json.loads(read("library", "index.json"))["clips"])
        self.assertEqual([c["id"] for c in data["clips"]], BP.CLIPS)
        for c in data["clips"]:
            self.assertEqual(index[c["id"]]["source"], "mesh2motion", c["id"])
            self.assertEqual(c["licence"], "CC0 1.0", c["id"])
            self.assertIn("Mesh2Motion", c["credit"])

    def test_refuses_other_sources(self):
        for source in ("100style", "kimodo", "private", "cmu"):
            with self.assertRaises(SystemExit):
                BP.clip_data({"id": "x", "source": source, "file": "nothing.bvh"})

    def test_shape(self):
        data = json.loads(read("docs", "preview", "clips.json"))
        for c in data["clips"]:
            n = len(c["parents"])
            self.assertEqual(c["parents"][0], -1)
            self.assertTrue(all(-1 <= p < i for i, p in enumerate(c["parents"])), c["id"])
            self.assertGreaterEqual(c["head"], 0, c["id"])
            self.assertGreater(len(c["frames"]), 10, c["id"])
            self.assertTrue(all(len(f) == n * 3 for f in c["frames"]), c["id"])
            self.assertEqual(min(f[k] for f in c["frames"] for k in range(1, n * 3, 3)), 0, "floor at 0: " + c["id"])
            self.assertEqual(c["fps"], 30)

    def test_small(self):
        self.assertLess(os.path.getsize(os.path.join(DOCS, "preview", "clips.json")), 120 * 1024)

    def test_no_reference_pose(self):
        # frame 0 of a Second Life BVH is the reference pose; the figures start with the move
        rows = [[0.0, 1.0, 2.0, 0.0], [0.0, 1.0, 2.0, 0.0], [0.0, 1.0, 2.0, 5.0]]
        self.assertEqual(BP.first_move_frame(rows), 2)


class FrontPages(unittest.TestCase):
    def test_texts_in_every_language(self):
        for code in CODES:
            t = json.loads(read("docs", "site", code + ".json"))
            for k in KEYS:
                self.assertTrue(t.get(k, "").strip(), "%s.json: %s" % (code, k))

    def test_section_on_every_page(self):
        for code in CODES:
            p = page(code)
            sec = re.search(r'<section class="block" id="moves".*?</section>', p, re.S)
            self.assertIsNotNone(sec, code)
            sec = sec.group(0)
            canv = re.findall(r'<canvas data-clip="([^"]+)" role="img" aria-label="([^"]+)"', sec)
            self.assertEqual([c for c, _ in canv], BP.CLIPS, code)
            self.assertTrue(all(a.strip() for _, a in canv), code)
            self.assertIn('data-clips="preview/clips.json"', sec)
            btn = re.search(r'<button type="button" class="btn quiet" id="moves-toggle" hidden '
                            r'data-pause="([^"]+)" data-play="([^"]+)">', sec)
            self.assertIsNotNone(btn, code)
            self.assertIn("Mesh2Motion", sec)
            self.assertIn("/blob/main/CREDITS.md", sec)
            self.assertIn("CC0 1.0", sec)
            self.assertIn('<script src="preview/preview.js" defer></script>', p)
            # after the three steps, before trying it in the browser
            self.assertLess(p.index('id="how"'), p.index('id="moves"'), code)
            self.assertLess(p.index('id="moves"'), p.index('id="try"'), code)


class Script(unittest.TestCase):
    def test_motion_rules(self):
        js = read("docs", "preview", "preview.js")
        self.assertIn("prefers-reduced-motion: reduce", js)
        self.assertIn("IntersectionObserver", js)
        self.assertIn("cancelAnimationFrame", js)
        # only its own clip file: no other address, no storage
        self.assertNotRegex(js, r"https?://")
        self.assertNotIn("localStorage", js)
        self.assertEqual(js.count("fetch("), 1)

    def test_no_script_shows_text_only(self):
        css = read("docs", "site.css")
        self.assertIn(".moves{display:none}", css)
        self.assertIn(".js .moves{display:grid", css)

    def test_pages_workflow_copies_it(self):
        wf = read(".github", "workflows", "pages.yml")
        self.assertIn("docs/preview/**", wf)
        self.assertIn("python3 tools/site/build_preview.py", wf)
        self.assertIn("cp docs/preview/clips.json docs/preview/preview.js _site/preview/", wf)


if __name__ == "__main__":
    unittest.main()
