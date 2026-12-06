#!/usr/bin/env python3
"""PinglyMotion in the browser (WP-05): the front page's "Try it in your browser" opens the real program at app/,
put together by tools/site/build_tryweb.py from docs/tryweb/ and the web build, and published by the Pages workflow.
The browser test of the page itself is tools/web/tryweb/app_test.mjs (run by .github/workflows/web.yml).
Run: python3 tests/test_site_tryweb.py"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from html.parser import HTMLParser

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
DOCS = os.path.join(ROOT, "docs")
TRY = os.path.join(DOCS, "tryweb")
BUILDER = os.path.join(ROOT, "tools", "site", "build_tryweb.py")
LANGS = ["en", "no", "de", "pl", "nl", "ja"]


class Scripts(HTMLParser):
    """Every <script> element of a page: its src (None when it has none) and whether it holds code."""

    def __init__(self, page):
        super().__init__()
        self.found = []
        self.inside = False
        self.feed(page)

    def handle_starttag(self, tag, attrs):
        if tag == "script":
            self.found.append([dict(attrs).get("src"), False])
            self.inside = True

    def handle_endtag(self, tag):
        if tag == "script":
            self.inside = False

    def handle_data(self, data):
        if self.inside and data.strip():
            self.found[-1][1] = True


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def front(lang):
    return read("docs", "index.html" if lang == "en" else "index.%s.html" % lang)


def about(lang):
    return read("docs", "about.html" if lang == "en" else "about.%s.html" % lang)


def try_section(lang):
    # on the About page since the shorter front page (6 Dec 2026); the front page keeps its top button to app/
    return re.search(r'<section class="block split" id="try".*?</section>', about(lang), re.S).group(0)


class FrontPage(unittest.TestCase):
    def test_every_language_opens_the_program_in_its_language(self):
        labels = set()
        for lang in LANGS:
            sec = try_section(lang)
            m = re.search(r'<a class="btn" href="app/\?lang=%s">([^<]+)</a>' % lang, sec)
            self.assertIsNotNone(m, lang)
            labels.add(m.group(1))
            self.assertIn("PinglyMotion", m.group(1), lang)
            # what is sent where comes before the button
            self.assertLess(sec.index('id="try-sent"'), m.start(), lang)
            # the real program comes first, the mockup after it
            self.assertLess(m.start(), sec.index('href="mockup/"'), lang)
            self.assertEqual(sec.count('href="app/'), 1, lang)
        self.assertEqual(len(labels), len(LANGS))

    def test_what_is_sent_where_says_it_plainly(self):
        sent = re.search(r'<p class="note" id="try-sent">(.*?)</p>', try_section("en"), re.S).group(1)
        for needle in ("What is sent where", "nothing you make leaves your computer", "from this website once",
                       "about 45 MB", "ordinary download", "anything you did not save is gone",
                       "browser's own storage", "No tracking, no cookies"):
            self.assertIn(needle, sent, needle)
        for lang in LANGS:
            sent = re.search(r'<p class="note" id="try-sent">(.*?)</p>', try_section(lang), re.S)
            self.assertIsNotNone(sent, lang)
            self.assertIn("45 MB", sent.group(1), lang)
            self.assertIn("<strong>", sent.group(1), lang)

    def test_limits_and_aurora_said_honestly(self):
        w = try_section("en")
        for needle in ("WebGL 2", "not made for phones", "The program is in English", "Aurora (an experiment)",
                       "AI helper"):
            self.assertIn(needle, w, needle)
        for lang in LANGS:
            self.assertIn("Auror", try_section(lang), lang)
            self.assertIn("WebGL 2", try_section(lang), lang)

    def test_no_compliance_claims(self):
        for lang in LANGS:
            sec = try_section(lang)
            for word in ("GDPR", "ISO", "certified", "compliant", "guarantee"):
                self.assertNotIn(word, sec, (lang, word))


class AppPage(unittest.TestCase):
    def setUp(self):
        self.app = read("docs", "tryweb", "app.html")
        self.missing = read("docs", "tryweb", "unavailable.html")
        self.js = read("docs", "tryweb", "app.js")

    def csp(self, page):
        m = re.search(r'<meta http-equiv="Content-Security-Policy" content="([^"]+)">', page)
        self.assertIsNotNone(m)
        return dict((p.split()[0], p.split()[1:]) for p in m.group(1).split(";") if p.strip())

    def test_the_page_may_only_reach_this_website(self):
        csp = self.csp(self.app)
        self.assertEqual(csp["default-src"], ["'none'"])
        self.assertEqual(csp["connect-src"], ["'self'"])
        self.assertEqual(csp["script-src"], ["'self'", "'unsafe-eval'", "'wasm-unsafe-eval'"])
        self.assertEqual(csp["form-action"], ["'none'"])
        csp = self.csp(self.missing)
        self.assertEqual(csp["default-src"], ["'none'"])
        self.assertEqual(csp["script-src"], ["'self'"])
        self.assertNotIn("connect-src", csp)

    def test_only_own_scripts_in_order(self):
        self.assertEqual(Scripts(self.app).found,
                         [["app.js", False], ["PinglyMotion.js", False], ["qtloader.js", False]])
        self.assertEqual(Scripts(self.missing).found, [["app.js", False]])
        for page in (self.app, self.missing):
            # no inline event handlers (the policy would block them, and they are scripts)
            self.assertIsNone(re.search(r"<[^>]*\son[a-z]+=", page))
            self.assertIsNone(re.search(r'(src|href)="(https?:)?//', page))
            self.assertIn('<meta name="referrer" content="no-referrer">', page)

    def test_six_languages_with_the_same_words(self):
        blocks = dict(re.findall(r"\n    (en|no|de|pl|nl|ja): \{(.*?)\n    \}", self.js, re.S))
        self.assertEqual(sorted(blocks), sorted(LANGS))
        keys = {lang: re.findall(r"^\s+(\w+): '", body, re.M) for lang, body in blocks.items()}
        for lang in LANGS:
            self.assertEqual(keys[lang], keys["en"], lang)
        used = set(re.findall(r'data-t="(\w+)"', self.app + self.missing))
        self.assertTrue(used <= set(keys["en"]), used - set(keys["en"]))
        for lang in LANGS:
            self.assertIn("45 MB", blocks[lang], lang)

    def test_the_script_sends_nothing(self):
        for word in ("fetch(", "XMLHttpRequest", "sendBeacon", "WebSocket", "http://", "https://", "localStorage",
                     "document.cookie", "innerHTML"):
            self.assertNotIn(word, self.js, word)


class Builder(unittest.TestCase):
    def run_builder(self, build, out):
        return subprocess.run([sys.executable, BUILDER, build, out], capture_output=True, text=True, check=True).stdout

    def test_without_a_build_the_note_is_published(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = os.path.join(tmp, "app")
            self.assertEqual(self.run_builder("-", out).strip(), "tryweb: unavailable")
            self.assertEqual(sorted(os.listdir(out)), ["app.css", "app.js", "index.html"])
            with open(os.path.join(out, "index.html"), encoding="utf-8") as f:
                self.assertIn('id="missing"', f.read())

    def make_build(self, tmp, entry="PinglyMotion_entry", skip=None):
        build = os.path.join(tmp, "build")
        os.makedirs(build)
        for name in ("PinglyMotion.js", "PinglyMotion.wasm", "PinglyMotion.data", "qtloader.js"):
            if name != skip:
                with open(os.path.join(build, name), "w") as f:
                    f.write("x")
        with open(os.path.join(build, "PinglyMotion.html"), "w") as f:
            f.write("entryFunction: window.%s,\n" % entry)
        with open(os.path.join(build, "qtlogo.svg"), "w") as f:
            f.write("<svg/>")
        return build

    def test_with_a_build_our_page_and_the_program(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = self.make_build(tmp)
            out = os.path.join(tmp, "app")
            self.assertEqual(self.run_builder(build, out).strip(), "tryweb: program")
            self.assertEqual(sorted(os.listdir(out)), ["PinglyMotion.data", "PinglyMotion.js", "PinglyMotion.wasm",
                                                       "app.css", "app.js", "index.html", "qtloader.js"])
            with open(os.path.join(out, "index.html"), encoding="utf-8") as f:
                page = f.read()
            self.assertIn('<html lang="en" data-entry="PinglyMotion_entry">', page)
            self.assertIn("Content-Security-Policy", page)

    def test_only_a_plain_entry_name_is_written(self):
        for entry, html in (('x"><script>', '<html lang="en" data-entry="x">'), ("1x", '<html lang="en">')):
            with tempfile.TemporaryDirectory() as tmp:
                build = self.make_build(tmp, entry=entry)
                out = os.path.join(tmp, "app")
                self.run_builder(build, out)
                with open(os.path.join(out, "index.html"), encoding="utf-8") as f:
                    page = f.read()
                self.assertIn(html, page, entry)
                self.assertNotIn("<script>", page, entry)

    def test_an_incomplete_build_is_not_published(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = self.make_build(tmp, skip="PinglyMotion.wasm")
            self.assertEqual(self.run_builder(build, os.path.join(tmp, "app")).strip(), "tryweb: unavailable")


class Workflows(unittest.TestCase):
    def test_pages_publishes_app_even_when_the_web_build_failed(self):
        pages = read(".github", "workflows", "pages.yml")
        self.assertIn("uses: ./.github/workflows/web.yml", pages)
        self.assertIn("needs: [scriptlab, app]", pages)
        self.assertIn("if: ${{ !cancelled() && needs.scriptlab.result == 'success' }}", pages)
        self.assertIn("if: needs.app.outputs.tryweb == 'success'", pages)
        self.assertIn("python3 tools/site/build_tryweb.py - _site/app", pages)
        for path in ("docs/tryweb/**", "tools/web/tryweb/**", ".github/workflows/web.yml"):
            self.assertIn("      - %s\n" % path, pages, path)

    def test_web_build_tests_the_page_before_it_is_handed_on(self):
        web = read(".github", "workflows", "web.yml")
        self.assertIn("workflow_call:", web)
        self.assertIn("value: ${{ jobs.web.outputs.tryweb }}", web)
        self.assertIn("tryweb: ${{ steps.tryweb.outcome }}", web)
        self.assertIn('node "$RUNNER_TEMP/pw/app_test.mjs" tryweb-site web-tryweb', web)
        self.assertIn('files.mjs" tryweb-site/app web-tryweb-files examples index.html', web)
        up = web[web.index("name: tryweb-app") - 200:web.index("name: tryweb-app")]
        self.assertIn("steps.tryweb.outcome == 'success'", up)
        for path in ("'docs/tryweb/**'", "'tools/site/build_tryweb.py'"):
            self.assertIn(path, web)

    def test_browser_test_checks_what_the_page_promises(self):
        test = read("tools", "web", "tryweb", "app_test.mjs")
        for needle in ("every request stays on this website", "Content-Security-Policy blocked nothing",
                       "securitypolicyviolation", "?lang=no", "program starts on the page"):
            self.assertIn(needle, test, needle)


if __name__ == "__main__":
    unittest.main()
