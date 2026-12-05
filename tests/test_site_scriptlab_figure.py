#!/usr/bin/env python3
"""The figure on the Script Lab web page (WP-28, docs/scriptlab/figure.js, tools/site/build_scriptlab_figure.py).

- docs/scriptlab/figureclips.js is up to date with library/ and holds only Mesh2Motion clips (CC0 1.0); the builder
  refuses any other source, so private or training clips can never reach the website through it. Every animation
  name a clip answers is lower case and used once; the first clip (the rest) answers "stand".
- The page has the figure section (canvas with a name for screen readers, Play run, turning, the time slider, the
  privacy note for own .bvh files, the credit) and loads figure.js; scriptlab.js tells the figure about each run.
- figure.js fetches nothing and names no address outside the site; it starts stopped for prefers-reduced-motion.
- The Pages workflow publishes figure.js, figureclips.js and figure.css with the page (*.js, *.css of docs/scriptlab).
The browser test is tools/web/scriptlab/figure_test.mjs (workflow scriptlab-web.yml).
Run: python3 tests/test_site_scriptlab_figure.py"""

import importlib.util
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


BF = load("build_scriptlab_figure", os.path.join(ROOT, "tools", "site", "build_scriptlab_figure.py"))


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def clip_file():
    text = read("docs", "scriptlab", "figureclips.js")
    start = text.index("export default ") + len("export default ")
    return json.loads(text[start:].rstrip().rstrip(";"))


class ClipFile(unittest.TestCase):
    def test_up_to_date(self):
        self.assertEqual(BF.main(["--check"]), 0, "run python3 tools/site/build_scriptlab_figure.py")

    def test_only_public_cc0_clips(self):
        data = clip_file()
        index = dict((c["id"], c) for c in json.loads(read("library", "index.json"))["clips"])
        self.assertEqual([c["id"] for c in data["clips"]], [c for c, _ in BF.CLIPS])
        for c in data["clips"]:
            self.assertEqual(index[c["id"]]["source"], "mesh2motion", c["id"])
            self.assertEqual(c["licence"], "CC0 1.0", c["id"])
            self.assertIn("Mesh2Motion", c["credit"])

    def test_refuses_other_sources(self):
        with self.assertRaises(SystemExit):
            BF.build_preview.clip_data({"id": "x", "source": "100style", "file": "none.bvh"})

    def test_names(self):
        seen = set()
        for clip_id, names in BF.CLIPS:
            for n in names:
                self.assertEqual(n, n.lower(), n)
                self.assertNotIn(n, seen, n)
                seen.add(n)
        self.assertIn("stand", BF.CLIPS[0][1])
        for n in ["wave", "dance", "dance1", "dance8", "sit", "sit_ground", "walk", "kneel", "clap"]:
            self.assertIn(n, seen, n)

    def test_small(self):
        self.assertLess(os.path.getsize(os.path.join(ROOT, "docs", "scriptlab", "figureclips.js")), 400 * 1024)


class Page(unittest.TestCase):
    def setUp(self):
        self.html = read("docs", "scriptlab", "index.html")

    def test_section(self):
        for needle in ['id="figure-box"', 'id="figure"', 'role="img"', 'aria-label="Figure, standing"', 'id="figure-play"',
                       'id="figure-left"', 'id="figure-right"', 'id="figure-time"', 'id="figure-now"', 'id="figure-anims"',
                       'id="figure-file"', 'href="figure.css"', '<script type="module" src="figure.js"></script>']:
            self.assertIn(needle, self.html, needle)

    def test_texts(self):
        self.assertIn("Your own .bvh files are read only in this browser: they are not sent anywhere and not saved.", self.html)
        self.assertRegex(self.html, r"Stand-in motions: <a href=\"https://github.com/Mesh2Motion/mesh2motion-app\">Mesh2Motion</a>, CC0 1\.0")
        self.assertIn("not Second Life", self.html[self.html.index('id="figure-box"'):])

    def test_run_is_sent_to_the_figure(self):
        js = read("docs", "scriptlab", "scriptlab.js")
        self.assertIn("new CustomEvent('scriptlab:run', { detail: result.answer || null })", js)
        self.assertIn("new CustomEvent('scriptlab:reset')", js)


class Script(unittest.TestCase):
    def setUp(self):
        self.js = read("docs", "scriptlab", "figure.js")

    def test_fetches_nothing(self):
        for word in ["fetch(", "XMLHttpRequest", "sendBeacon", "WebSocket", "localStorage", "sessionStorage", "indexedDB"]:
            self.assertNotIn(word, self.js, word)
        self.assertEqual(re.findall(r"https?://", self.js), [])
        imports = re.findall(r"^import .* from '([^']+)';", self.js, re.M)
        self.assertEqual(imports, ["./figureclips.js", "../sharelink/share.js"])

    def test_less_motion(self):
        self.assertIn("prefers-reduced-motion: reduce", self.js)
        self.assertRegex(self.js, r"setPlaying\(hasRun && !reduced")

    def test_published(self):
        pages = read(".github", "workflows", "pages.yml")
        self.assertIn("cp docs/scriptlab/index.html docs/scriptlab/*.js docs/scriptlab/*.css _site/scriptlab/", pages)
        self.assertIn("cp docs/sharelink/share.js", pages)

    def test_browser_test_in_workflow(self):
        wf = read(".github", "workflows", "scriptlab-web.yml")
        self.assertIn("figure_test.mjs", wf)


if __name__ == "__main__":
    unittest.main()
