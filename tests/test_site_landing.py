#!/usr/bin/env python3
"""The front page (docs/index.html): the new English homepage (website job 1).

- Plain English first. The joke "mare" script is a small optional button, off at start; it uses the same letters and
  readable words as the mare manual (tools/site/build_manual.py) and keeps the plain text for screen readers.
- The owner-approved content: Made for Second Life, three steps, Script Lab, the optional helpers (531 clips, the Aurora
  preview as an experiment with our own fork, not approved by the Aurora team, the AI helper local and off at start),
  "Afraid to download? Fair.", a short roadmap, the Pingle story ("a friend", no name), thanks (QAvimator and friends in
  Second Life, no names), "Standards and checks" without certificate claims, and the build status section.
- One shared style file (docs/site.css), no inline style block, nothing loaded from another site, no personal data.
- The other languages have their own pages (docs/index.<code>.html, tests/test_site_front_i18n.py); old links to
  index.html#no etc. are sent there.
- The download and privacy pages no longer say the update check cannot find betas (true only for 0.3.0-beta.2).
Run: python3 tests/test_site_landing.py"""

import html
import importlib.util
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
DOCS = os.path.join(ROOT, "docs")
LANGS = ["en", "no", "de", "pl", "nl"]
REPO = "https://github.com/pingledingle-tech/PinglyMotion"
with open(os.path.join(DOCS, "site", "release.json"), encoding="utf-8") as _f:
    VERSION = re.search(r'"version":\s*"([^"]+)"', _f.read()).group(1)  # the offered release (docs/site/release.json)
RELEASE = REPO + "/releases/tag/v" + VERSION
WINDOWS_ZIP = REPO + "/releases/download/v%s/PinglyMotion-v%s-windows.zip" % (VERSION, VERSION)
LINUX_APPIMAGE = REPO + "/releases/download/v%s/PinglyMotion-v%s-linux-x86_64.AppImage" % (VERSION, VERSION)
SIGNED = "Signed updates are new: we are testing them with beta.3."


def read(*parts):
    with open(os.path.join(DOCS, *parts), encoding="utf-8") as f:
        return f.read()


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def text(fragment):
    fragment = re.sub(r"<(script|style)\b.*?</\1>", " ", fragment, flags=re.S)
    return re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", fragment)))


def article(page, lang):
    return re.search(r'<article id="%s".*?</article>' % lang, page, re.S).group(0)


class FrontPage(unittest.TestCase):
    def setUp(self):
        self.page = read("index.html")
        self.main = re.search(r"<main.*?</main>", self.page, re.S).group(0)
        self.words = text(self.page)
        # what moved off the shorter front page (6 Dec 2026) is on the About page
        self.about = read("about.html")
        self.all_words = self.words + " " + text(self.about)

    def test_english_only_plain_first(self):
        self.assertIn('<html lang="en">', self.page)
        self.assertNotIn("<article", self.page)
        self.assertIn('<body class="front">', self.page)  # not "mare": plain text at start
        self.assertNotIn('class="m"', self.page)

    def test_owner_content(self):
        for needle in ("Made for Second Life", "with an AI helper on your own computer if you want one",
                       "Three steps", "Script Lab", "531 free moves", "our own test version (a fork) of the Aurora viewer",
                       "It is not an official Aurora feature and has not been approved by the Aurora team",
                       "off every time the program starts", "Afraid to download? Fair.", "Where is this going?",
                       "Who is Pingle?", "A friend", "Made with AI help, checked by Pingle.", "No AI was harmed.",
                       "QAvimator, by Zi Ree and the QAvimator team", "Friends in Second Life", "Standards and checks",
                       "We are hobbyists and have no certificate", "a code review with Antigravity has been done",
                       "In your browser: the program itself, a library of 531 free moves, Script Lab with a moving figure, and sharing an animation as a link",
                       "Linden Research, Inc."):
            self.assertIn(needle, self.all_words, needle)

    def test_no_certificate_claims(self):
        # ISO and other frameworks only as themes we checked against, with the plain "not a certification" sentence
        # (the project owner, 29 Nov: list them honestly; never "compliant", "certified" or "follows ISO")
        rest = self.words.replace("ISO/IEC 27001 and 27002, ISO/IEC 42001", "")
        self.assertNotIn("ISO", rest)
        self.assertIn("we checked the project against the themes of NIST, ISO/IEC 27001", self.words)
        self.assertIn("This is not a certification and not an audit by an outside party", self.words)
        for bad in ("certified", "compliant", "follows iso", "conforms"):
            self.assertNotIn(bad, self.words.lower(), bad)
        self.assertNotIn("hand-tested", self.words)

    def test_order_of_sections(self):
        # the shorter front page (6 Dec 2026), and the About page with what moved there
        order = ["top-h", 'id="tools"', 'id="ai"', 'id="download"', 'id="words"', 'id="std-h"']
        where = [self.page.index(n) for n in order]
        self.assertEqual(where, sorted(where))
        order = ['id="about-h"', 'id="how"', 'id="moves"', 'id="try"', 'id="roadmap"', 'id="pingle"', "<!--BUILD-->", 'id="std-h"']
        where = [self.about.index(n) for n in order]
        self.assertEqual(where, sorted(where))

    def test_build_section_kept_inside_main(self):
        self.assertNotIn("<!--BUILD-->", self.page)
        self.assertEqual(self.about.count("<!--BUILD--><!--/BUILD-->"), 1)
        self.assertIn("<!--BUILD-->", re.search(r"<main.*?</main>", self.about, re.S).group(0))

    def test_download_links(self):
        self.assertEqual(self.main.count('href="%s"' % WINDOWS_ZIP), 1)
        self.assertEqual(self.main.count('href="%s"' % LINUX_APPIMAGE), 1)
        self.assertEqual(self.main.count('href="%s"' % RELEASE), 1)
        self.assertIn('<a class="btn" href="%s">' % WINDOWS_ZIP, self.main)

    def test_security_links(self):
        self.assertIn('href="%s/blob/main/SECURITY.md"' % REPO, self.page)
        self.assertIn('href="%s/blob/main/docs/SECURITY_PRIVACY.md"' % REPO, self.page)
        self.assertTrue(os.path.isfile(os.path.join(ROOT, "SECURITY.md")))

    def test_working_links_kept(self):
        for needle in ('href="download.html#en"', 'href="privacy.html#en"', 'href="manual.html"',
                       '<a href="PinglyMotion-Manual.pdf" download>', "CREDITS.md", 'href="about.html"',
                       "issues/new?template=bug_report.yml", "issues/new?template=suggestion.yml"):
            self.assertIn(needle, self.page, needle)
        self.assertIn('href="mockup/"', self.about)
        for name in ("download.html", "privacy.html", "mockup/index.html", "manual.html", "PinglyMotion-Manual.pdf", "home.html"):
            self.assertTrue(os.path.isfile(os.path.join(DOCS, name)), name)

    def test_other_languages_have_their_own_pages(self):
        for lang in ("no", "de", "pl", "nl", "ja"):
            self.assertIn('href="index.%s.html"' % lang, self.page)
        # old links (the manual's home link is index.html#<language>) go to the page in that language
        self.assertIn('location.replace("index."+h+".html")', self.page)

    def test_mockup_explained_before_the_link(self):
        """Website part 2b: the updated mockup gets its own short section with an honest explanation."""
        sec = re.search(r'<section class="block split" id="try".*?</section>', self.about, re.S).group(0)
        w = text(sec)
        for needle in ("Try it in your browser", "click-through drawing (we call it the mockup) shows every panel", "It is a drawing, not the program",
                       "nothing is saved", "can be a few days behind", "small i buttons"):
            self.assertIn(needle, w, needle)
        # audit 5 Dec 2026: the facts beside the section are about the real program only, never the mockup
        facts = re.search(r'<ul class="facts".*?</ul>', sec, re.S).group(0)
        self.assertNotIn("mockup", text(facts).lower())
        self.assertIn('<a class="btn quiet" href="mockup/">Open the click-through drawing</a>', sec)
        # after the three steps and the manual, before Script Lab; the top menu leads to the explanation first
        # front page job 5 (5 Dec 2026): make it move, Made for Second Life, test scripts, then try it in the browser
        # on the About page since 6 Dec 2026, after the three steps and the moves
        self.assertLess(self.about.index('id="how"'), self.about.index('id="try"'))
        # the one menu (front page job 4) leads to the real program; this section explains the mockup
        self.assertIn('<li><a href="app/?lang=en">Try in your browser</a></li>', self.page)
        self.assertEqual(self.about.count('href="mockup/"'), 1)
        self.assertNotIn('href="mockup/"', self.page)

    def test_real_screenshots_with_text(self):
        imgs = re.findall(r'<img src="([^"]+)"[^>]*alt="([^"]+)"', self.page + self.about)
        self.assertGreaterEqual(len(imgs), 2)
        for src, alt in imgs:
            self.assertTrue(src.startswith("manual/img/"), src)
            self.assertTrue(os.path.isfile(os.path.join(DOCS, src)), src)
            self.assertGreater(len(alt), 30, src)
        self.assertIn("cp -r docs/manual _site/manual", read("..", ".github", "workflows", "pages.yml"))

    def test_one_shared_style_file(self):
        self.assertIn('<link rel="stylesheet" href="site.css">', self.page)
        self.assertNotIn("<style", self.page)
        for name in ("download.html", "privacy.html", "manual.html"):
            self.assertIn('<link rel="stylesheet" href="site.css">', read(name), name)

    def test_no_external_requests(self):
        # the style file and the logo as the tab icon (docs/logo.svg, design step D2), both from this site
        self.assertNotIn("<link", self.page.replace('<link rel="stylesheet" href="site.css">', "")
                         .replace('<link rel="icon" href="logo.svg" type="image/svg+xml">', ""))
        # the moving figures of the front page (tests/test_site_front_preview.py) are the only other script, from this site
        self.assertEqual(re.findall(r'<script src="([^"]*)"', self.page), ["site.js"])
        self.assertEqual(re.findall(r'<script src="([^"]*)"', self.about), ["preview/preview.js", "site.js"])
        self.assertNotIn("@import", self.page)
        self.assertNotIn("url(", self.page)
        for attr in re.findall(r'\b(?:src|action)="([^"]*)"', self.page):
            self.assertTrue(attr in ("site.js", "preview/preview.js", "logo.svg") or attr.startswith("manual/img/"), attr)
        for url in re.findall(r'href="(https?://[^"]+)"', self.page):
            self.assertTrue(url.startswith(REPO), url)
        for bad in ("fetch(", "XMLHttpRequest", "innerHTML", "eval("):
            self.assertNotIn(bad, self.page, bad)

    def test_no_personal_data(self):
        self.assertIsNone(re.search(r"[\w.+-]+@[\w-]+\.[\w.]+", self.page))
        self.assertIsNone(re.search(r"C:\\Users|/home/|/Users/", self.page))
        self.assertIsNone(re.search(r"\+?\d[\d ]{8,}\d", self.words))


class Mare(unittest.TestCase):
    """The optional joke script: off at start, the same letters and readable words as the mare manual."""

    def setUp(self):
        self.page = read("index.html")
        self.bm = load("bm", os.path.join(ROOT, "tools", "site", "build_manual.py"))

    def test_small_button_off_at_start(self):
        self.assertIn('<button class="mare-btn" id="mare" type="button" aria-pressed="false"', self.page)
        self.assertIn('btn.textContent=m?"unmare":"mare"', self.page)
        self.assertIn('if(location.hash==="#mare")set(true);', self.page)  # the mare manual's home link

    def test_same_letters_and_words_as_the_manual(self):
        letters = re.search(r'A="([a-z]{26})",B=Array\.from\("([^"]+)"\)', self.page)
        self.assertIsNotNone(letters)
        chars = letters.group(2).encode("utf-8").decode("unicode_escape") if "\\u" in letters.group(2) else letters.group(2)
        self.assertEqual(dict(zip(letters.group(1), chars)), self.bm.MARE_LETTERS)
        words = set(re.findall(r"(\w+):1", re.search(r"var READ=\{([^}]*)\}", self.page).group(1)))
        self.assertEqual(words, self.bm.MARE_READABLE)

    def test_plain_text_kept_for_screen_readers(self):
        self.assertIn('vis.setAttribute("aria-hidden","true")', self.page)
        self.assertIn('sr.className="sr"', self.page)
        self.assertIn(".sr{", read("site.css"))


class Style(unittest.TestCase):
    def test_colours_only_in_the_token_blocks(self):
        css = read("site.css")
        rules = css[css.index("/* ---- Base ---- */"):]
        self.assertIsNone(re.search(r"#[0-9A-Fa-f]{3,8}\b", rules))

    def test_tokens_are_the_design_tokens(self):
        import json
        tokens = json.load(open(os.path.join(DOCS, "design_tokens.json"), encoding="utf-8"))["themes"]
        css = read("site.css")
        light = css[css.index(":root{"):css.index("@media (prefers-color-scheme:dark)")]
        for name in ("background", "surface", "text", "text_muted", "accent", "accent_text", "border"):
            self.assertIn(("--%s:%s" % (name.replace("_", "-"), tokens["light"][name])).upper(), light.upper(), name)
        band = re.search(r"--band-background:(#\w+);--band-surface:(#\w+);--band-raised:(#\w+);--band-border:(#\w+);"
                         r"\s*--band-text:(#\w+);--band-muted:(#\w+);--band-accent-text:(#\w+)", light)
        dark = tokens["dark"]
        self.assertEqual([c.upper() for c in band.groups()],
                         [dark[k].upper() for k in ("background", "surface", "surface_raised", "border", "text", "text_muted", "accent_text")])

    def test_phone_width_rules(self):
        css = read("site.css")
        self.assertIn("@media (max-width:56rem)", css)
        self.assertIn("@media (max-width:30rem)", css)
        self.assertIn('<meta name="viewport" content="width=device-width, initial-scale=1">', read("index.html"))


class Logo(unittest.TestCase):
    # design step D2: one small logo (a waving stick figure in the program's blue), also the tab icon on every page
    def test_logo_file(self):
        svg = read("logo.svg")
        self.assertTrue(svg.startswith("<svg "))
        for bad in ("<script", "href=", "url(", "<image", "on"+"load", "<foreignObject"):
            self.assertNotIn(bad, svg, bad)
        self.assertIn("#1F63C9", svg)  # the accent token of docs/design_tokens.json
        self.assertIn("logo.svg", read("..", "tools", "site", "build_status.py"))

    def test_icon_on_every_page(self):
        for name in ("index.html", "index.no.html", "index.ja.html", "download.html", "privacy.html", "library.html",
                     "pinglyscript.html", "share.html", "home.html", "manual.html", "manual.no.html"):
            self.assertIn('<link rel="icon" href="logo.svg" type="image/svg+xml">', read(name), name)
        self.assertIn('<link rel="icon" href="../logo.svg" type="image/svg+xml">', read("scriptlab", "index.html"))
        self.assertIn('<img src="logo.svg" alt="" width="32" height="32"> PinglyMotion</a>', read("index.html"))


class UpdateTexts(unittest.TestCase):
    """The update check finds betas since signed update parts 2 and 3; only 0.3.0-beta.2 cannot."""

    def test_no_wrong_update_text(self):
        for name in ("download.html", "privacy.html", "index.html", "home.html"):
            page = read(name)
            for old in ("does not yet tell you when a new beta", "At the moment it cannot find beta versions",
                        "sier ennå ikke fra", "Foreløpig finner den ikke", "sagt dir noch nicht", "Im Moment findet sie keine",
                        "jeszcze nie informuje", "Na razie nie znajduje", "meldt nog niet", "Op dit moment vindt ze geen"):
                self.assertNotIn(old, page, (name, old))

    def test_beta3_sentence_in_every_language(self):
        for name in ("download.html", "privacy.html"):
            page = read(name)
            for lang in LANGS:
                self.assertIn("beta.3", article(page, lang), (name, lang))
                self.assertIn("0.3.0-beta.2", article(page, lang), (name, lang))
        self.assertIn(SIGNED, article(read("download.html"), "en"))
        self.assertIn(SIGNED, article(read("privacy.html"), "en"))

    def test_safety_section_on_download_page(self):
        en = article(read("download.html"), "en")
        for needle in ("How we tried to make it as safe as we can", "We are hobbyists and have no certificate",
                       "Claude, ChatGPT and Grok", "reviewed with Antigravity", "What we cannot promise yet",
                       REPO + "/blob/main/SECURITY.md", REPO + "/blob/main/docs/SECURITY_PRIVACY.md"):
            self.assertIn(needle, en, needle)


class OldShorterPage(unittest.TestCase):
    """The old shorter homepage (docs/home.html) only sends old links on to the front page in that language."""

    def test_home_sends_old_links_on(self):
        home = read("home.html")
        self.assertIn('<meta name="robots" content="noindex">', home)
        self.assertNotIn("<article", home)
        self.assertIn('location.replace(L.indexOf(h)>=0?"index."+h+".html":"index.html")', home)
        for lang in ("no", "de", "pl", "nl", "ja"):
            self.assertIn('href="index.%s.html"' % lang, home)

    def test_pages_in_site_build(self):
        b = load("bs", os.path.join(ROOT, "tools", "site", "build_status.py"))
        for name in ("home.html", "download.html", "privacy.html", "site.css", "site.js", "manual.html", "manual.mare.html"):
            self.assertIn(name, b.EXTRA_FILES)
        self.assertIn("docs/home.html", read("..", ".github", "workflows", "pages.yml"))


if __name__ == "__main__":
    unittest.main()
