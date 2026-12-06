#!/usr/bin/env python3
"""The full-screen scenes at the top of the front page (design 13 "Fullskjerm-reise", chosen by the project owner on
6 Dec 2026).

- Six scenes in every language, in this order: space (the program), sea (the AI helper), sunset (the library),
  blueprint (Script Lab), neon beach (share as a link) and northern lights (made for Second Life, download).
- Every scene has a short kicker, one big headline lower left, one short sentence and one button (the top has two:
  the download first, then the real program in the browser); the moving figure is a picture only (aria-hidden).
- One pause button for all figures, with both of its texts, hidden until the script runs.
- The scene texts are plain words: no short forms such as LSL, RLV, BVH or .anim; no Aurora claims; "we" is Pingle
  together with the maid and butler Claude.
- The script (docs/site.js) stops the figures for less motion and out of sight, and fetches nothing.
- The style: colours only as tokens, white text with WCAG AA contrast on the colour behind it, the figure above the
  text on phones, and no font or file from another site.
The browser test is tools/web/preview/page_test.mjs (workflow site-front-preview.yml).
Run: python3 tests/test_site_front_scenes.py"""

import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "docs")
CODES = ["en", "no", "de", "pl", "nl", "ja"]
SCENES = ["sc-space", "sc-sea", "sc-sunset", "sc-blueprint", "sc-neon", "sc-aurora"]
KEYS = ["h1", "lead", "hero_eyebrow", "btn_download", "btn_try", "proof", "sc_pause", "sc_play"] + \
    ["sc%d_%s" % (i, k) for i in range(2, 7) for k in ("kick", "h", "p", "btn")] + ["sc4_more"]


def read(*parts):
    with open(os.path.join(DOCS, *parts), encoding="utf-8") as f:
        return f.read()


def page(code):
    return read("index.html" if code == "en" else "index.%s.html" % code)


def texts(code):
    return json.loads(read("site", code + ".json"))


def scenes(p):
    return re.findall(r'<section class="scene (sc-[\w-]+)"[^>]*>(.*?)</section>', p, re.S)


def luminance(hex_colour):
    h = hex_colour.lstrip("#")[:6]
    out = []
    for i in (0, 2, 4):
        c = int(h[i:i + 2], 16) / 255
        out.append(c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4)
    return 0.2126 * out[0] + 0.7152 * out[1] + 0.0722 * out[2]


def ratio(a, b):
    la, lb = luminance(a), luminance(b)
    return (max(la, lb) + 0.05) / (min(la, lb) + 0.05)


class Scenes(unittest.TestCase):
    def test_six_scenes_in_order(self):
        for code in CODES:
            self.assertEqual([s[0] for s in scenes(page(code))], SCENES, code)

    def test_one_headline_one_sentence_one_button(self):
        for code in CODES:
            p = page(code)
            t = texts(code)
            for i, (name, body) in enumerate(scenes(p)):
                head = re.findall(r'<(h[12]) id="([^"]+)">', body)
                self.assertEqual(len(head), 1, (code, name))
                self.assertEqual(head[0][0], "h1" if i == 0 else "h2", (code, name))
                self.assertIn('aria-labelledby="%s"' % head[0][1], p, (code, name))
                self.assertEqual(body.count('<p class="scene-kick">'), 1, (code, name))
                buttons = re.findall(r'<a class="btn[^"]*" href="([^"]+)">', body)
                self.assertEqual(len(buttons), 2 if i == 0 else 1, (code, name))
                # the moving figure is a picture only, and comes before the text
                self.assertIn('<div class="scene-fig', body, (code, name))
                self.assertRegex(body, r'<div class="scene-fig[^"]*" aria-hidden="true">', (code, name))
                self.assertLess(body.index("scene-fig"), body.index("scene-txt"), (code, name))
                for c in re.findall(r"data-fig='([^']+)'", body):
                    self.assertIn(json.loads(c)["motion"], ("dance", "wave", "jump"), (code, name))
            for n in range(2, 7):
                self.assertIn(t["sc%d_h" % n], p, (code, n))
                self.assertIn(t["sc%d_p" % n], p, (code, n))
                self.assertIn(t["sc%d_btn" % n], p, (code, n))

    def test_sentences_are_short(self):
        # one short sentence (two at most) under each headline, and headlines that fit a big font
        for code in CODES:
            t = texts(code)
            for n in range(2, 7):
                self.assertLessEqual(len(t["sc%d_h" % n]), 48, (code, n))
                self.assertLessEqual(len(t["sc%d_p" % n]), 170, (code, n))
            self.assertLessEqual(len(t["h1"]), 40, code)

    def test_pause_button(self):
        for code in CODES:
            p = page(code)
            t = texts(code)
            self.assertIn('<button type="button" class="scene-toggle" id="scene-toggle" hidden data-pause="%s" data-play="%s">%s</button>'
                          % (t["sc_pause"], t["sc_play"], t["sc_pause"]), p, code)
            self.assertLess(p.index('id="scene-toggle"'), p.index('id="top-h"'), code)

    def test_plain_words_and_public_text_rules(self):
        for code in CODES:
            t = texts(code)
            for key in KEYS:
                for short in ("LSL", "RLV", "BVH", ".anim", "Bento", "SLua", "AppImage", "telemetry", "MCP"):
                    self.assertNotIn(short, t[key], (code, key, short))
                self.assertNotIn("Aurora", t[key], (code, key))
            self.assertIn("Pingle", t["sc6_p"], code)
            self.assertIn("Claude", t["sc6_p"], code)

    def test_every_scene_text_in_every_language(self):
        for code in CODES:
            t = texts(code)
            for key in KEYS:
                self.assertTrue(t.get(key), (code, key))


class Script(unittest.TestCase):
    def setUp(self):
        js = read("site.js")
        self.js = js[js.index("canvas[data-fig]") - 200:]

    def test_less_motion_out_of_sight_and_pause(self):
        self.assertIn('matchMedia("(prefers-reduced-motion: reduce)")', self.js)
        self.assertIn("var playing=!(mq&&mq.matches)", self.js)
        self.assertIn("IntersectionObserver", self.js)
        self.assertIn('btn.getAttribute(playing?"data-pause":"data-play")', self.js)
        self.assertIn("btn.hidden=false", self.js)

    def test_fetches_nothing(self):
        for bad in ("fetch(", "XMLHttpRequest", "innerHTML", "eval(", "localStorage", "sendBeacon", "WebSocket", "import("):
            self.assertNotIn(bad, self.js, bad)


class Style(unittest.TestCase):
    def setUp(self):
        self.css = read("site.css")
        self.tokens = self.css[:self.css.index("/* ---- Base ---- */")]

    def test_white_text_has_aa_contrast(self):
        text = re.search(r"--sc-text:(#\w+)", self.tokens).group(1)
        muted = re.search(r"--sc-muted:(#\w+)", self.tokens).group(1)
        floors = dict(re.findall(r"--sc-([a-z]+)-floor:(#\w+)", self.tokens))
        self.assertEqual(sorted(floors), sorted(s[3:] for s in SCENES))
        for name, floor in floors.items():
            self.assertGreaterEqual(ratio(text, floor), 4.5, name)
            self.assertGreaterEqual(ratio(muted, floor), 4.5, name)
        # the lower part of every scene is dimmed, so the text never sits on a bright sky
        self.assertIn(".scene::after{", self.css)
        self.assertIn("background:linear-gradient(transparent,var(--sc-shade))", self.css)

    def test_figure_above_the_text_on_phones(self):
        phone = self.css[self.css.index("/* phones and narrow windows: the figure above the text"):]
        phone = phone[:phone.index("\n}\n")]
        self.assertIn("@media (max-width:56rem)", phone)
        self.assertIn("position:relative", phone)
        self.assertIn(".scene-fig", phone)

    def test_no_font_or_file_from_another_site(self):
        for text in [self.css] + [page(c) for c in CODES]:
            for bad in ("@font-face", "@import", "fonts.googleapis", "fonts.gstatic", "url("):
                self.assertNotIn(bad, text, bad)

    def test_figures_hidden_without_script(self):
        self.assertIn(".scene-fig{display:none;", self.css)
        self.assertIn(".js .scene-fig{display:flex}", self.css)


if __name__ == "__main__":
    unittest.main()
