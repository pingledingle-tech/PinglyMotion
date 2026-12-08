#!/usr/bin/env python3
"""The front page in six languages (website part 2a).

- docs/index.html (English) and docs/index.<code>.html (no, de, pl, nl, ja) are built from one template
  (docs/site/front.html) and one text file per language (docs/site/<code>.json) by tools/site/build_front.py,
  and the committed pages are up to date.
- Every language has every text; translated pages say at the top that they are a first draft, not yet read by a
  native speaker; the English page has no such note.
- Every page has the same sections, links, pictures and build status section; only English has the mare button.
- The language picker is on every page, the current language is marked, and each link carries its language.
- The download and privacy pages have Japanese too, and the safety section in every language.
- Owner rules stay true in every language: Aurora is an experiment with our own fork, not approved by the Aurora
  team; no certificate claims; no names of friends.
Run: python3 tests/test_site_front_i18n.py"""

import html
import importlib.util
import json
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
DOCS = os.path.join(ROOT, "docs")
CODES = ["en", "no", "de", "pl", "nl", "ja"]
HTML_LANG = {"en": "en", "no": "nb", "de": "de", "pl": "pl", "nl": "nl", "ja": "ja"}


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


BF = load("build_front", os.path.join(ROOT, "tools", "site", "build_front.py"))


def read(name):
    with open(os.path.join(DOCS, name), encoding="utf-8") as f:
        return f.read()


def page(code):
    return read("index.html" if code == "en" else "index.%s.html" % code)


def about(code):
    return read("about.html" if code == "en" else "about.%s.html" % code)


def texts(code):
    with open(os.path.join(DOCS, "site", code + ".json"), encoding="utf-8") as f:
        return json.load(f)


def words(fragment):
    fragment = re.sub(r"<(script|style)\b.*?</\1>", " ", fragment, flags=re.S)
    return re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", fragment)))


def article(p, lang):
    return re.search(r'<article id="%s".*?</article>' % lang, p, re.S).group(0)


class Build(unittest.TestCase):
    def test_pages_up_to_date(self):
        self.assertEqual(BF.main(["--check"]), 0, "run python3 tools/site/build_front.py")

    def test_languages(self):
        self.assertEqual(BF.CODES, CODES)

    def test_every_text_in_every_language(self):
        en = set(texts("en"))
        for code in CODES[1:]:
            t = texts(code)
            self.assertEqual(set(t) - {"draft_note"}, en, code)
            for key, value in t.items():
                self.assertTrue(value or key == "thanks_end", (code, key))

    def test_no_place_left(self):
        for code in CODES:
            self.assertNotIn("{{", page(code), code)
            self.assertNotIn("{{", about(code), code)


class Pages(unittest.TestCase):
    def shape(self, p):
        # sections, links and pictures, without the language-specific links
        ids = re.findall(r'\bid="([^"]+)"', p)
        hrefs = [h for h in re.findall(r'href="([^"]+)"', p)
                 if not re.match(r"(index|manual|about)(\.\w\w)?\.html|PinglyMotion-Manual(\.\w\w)?\.pdf|(download|privacy|pinglyscript|library)\.html#|app/\?lang=", h)]
        imgs = re.findall(r'<img src="([^"]+)"', p)
        return ids, sorted(hrefs), imgs

    def test_same_shape_as_english(self):
        ids, hrefs, imgs = self.shape(page("en"))
        ids = [i for i in ids if i != "mare"]
        for code in CODES[1:]:
            i, h, im = self.shape(page(code))
            self.assertEqual(i, ids, code)
            self.assertEqual(im, imgs, code)
            # the draft note adds one link (to the suggestion form)
            self.assertEqual(sorted(set(h)), sorted(set(hrefs)), code)

    def test_language_and_own_links(self):
        for code in CODES:
            p = page(code)
            self.assertIn('<html lang="%s">' % HTML_LANG[code], p)
            self.assertIn('href="download.html#%s"' % code, p)
            self.assertIn('href="privacy.html#%s"' % code, p)
            self.assertEqual(about(code).count("<!--BUILD--><!--/BUILD-->"), 1, code)
            self.assertIn('<link rel="stylesheet" href="site.css">', p)
            self.assertIn('<script src="site.js"></script>', p)

    def test_manual_in_own_language_where_there_is_one(self):
        for code in ("no", "de", "pl", "nl"):
            self.assertIn('href="manual.%s.html"' % code, page(code))
            self.assertIn('href="PinglyMotion-Manual.%s.pdf"' % code, page(code))
            self.assertTrue(os.path.isfile(os.path.join(DOCS, "manual.%s.html" % code)))
        ja = page("ja")
        self.assertIn('href="manual.html"', ja)  # no Japanese manual: the English one, and the link says so
        self.assertIn("マニュアル（英語）", ja)

    def test_language_picker(self):
        for code in CODES:
            p = page(code)
            picker = re.search(r'<ul class="langs small">(.*?)</ul>', p, re.S).group(1)
            links = re.findall(r'<a href="([^"]+)" hreflang="([^"]+)" lang="([^"]+)" aria-label="[^"]+"( aria-current="true")?>', picker)
            self.assertEqual([l[0] for l in links], ["index.html"] + ["index.%s.html" % c for c in CODES[1:]], code)
            self.assertEqual([l[2] for l in links], [HTML_LANG[c] for c in CODES], code)
            current = [l[0] for l in links if l[3]]
            self.assertEqual(current, [BF.page_name(code)], code)

    def test_draft_note_only_on_translations(self):
        self.assertNotIn("draft-note", page("en"))
        for code in CODES[1:]:
            p = page(code)
            note = re.search(r'<p class="draft-note" role="note">(.*?)</p>', p, re.S)
            self.assertIsNotNone(note, code)
            self.assertLess(p.index("draft-note"), p.index('id="top-h"'), code)
            self.assertIn("issues/new?template=suggestion.yml", note.group(1), code)
        self.assertIn(".draft-note{", read("site.css"))

    def test_mare_only_in_english(self):
        self.assertIn('id="mare"', page("en"))
        for code in CODES[1:]:
            self.assertNotIn("mare", page(code).lower(), code)

    def test_old_language_links_still_work(self):
        p = page("en")
        for code in CODES[1:]:
            self.assertIn('h==="%s"' % code, p)
        self.assertIn('location.replace("index."+h+".html")', p)


class OwnerRules(unittest.TestCase):
    """What the owner asked for, in every language."""

    NOT_OFFICIAL = {"en": "has not been approved by the Aurora team", "no": "ikke godkjent av Aurora-teamet",
                    "de": "nicht vom Aurora-Team genehmigt", "pl": "nie została zatwierdzona przez zespół Aurory",
                    "nl": "niet goedgekeurd door het Aurora-team", "ja": "Auroraチームの承認も受けていません"}
    FORK = {"en": "(a fork)", "no": "(en fork)", "de": "(einem Fork)", "pl": "(forkiem)", "nl": "(een fork)", "ja": "（フォーク）"}

    def test_aurora_is_an_experiment_with_our_fork(self):
        for code in CODES:
            w = words(about(code))
            self.assertIn(self.NOT_OFFICIAL[code], w, code)
            self.assertIn(self.FORK[code], w, code)

    def test_no_certificate_claims(self):
        for code in CODES:
            w = words(page(code))
            # ISO only inside the frameworks line, next to the "not a certification" sentence
            self.assertEqual(w.count("ISO"), 2, code)
            self.assertIn(texts(code)["std_not"], page(code), code)
            for bad in ("compliant", "konform", "zgodn", "conform", "準拠"):
                self.assertNotIn(bad, w.lower(), (code, bad))
            for bad in ("certified", "zertifiziert", "sertifisert", "certyfikowan", "gecertificeerd", "認証済み", "認定"):
                self.assertNotIn(bad, w.lower(), (code, bad))

    def test_roadmap_is_current(self):
        # the roadmap (on the About page since 6 Dec 2026) no longer talks about testing with beta.3 (beta.4 is out),
        # and the share page is linked
        for code in CODES:
            p = page(code)
            self.assertNotIn("beta.3", words(p), code)
            self.assertNotIn("beta.3", words(about(code)), code)
            self.assertIn('id="roadmap"', about(code), code)
            self.assertIn("631", texts(code)["r_now"], code)
            self.assertIn("Pingly LSL/RLV Script Checker", texts(code)["w9"], code)
            self.assertEqual(p.count('<a href="share.html">'), 2, code)  # menu, footer (the scene has a button)
            self.assertIn('<a class="btn quiet" href="share.html">', p, code)

    def test_top_two_buttons_and_proof_line(self):
        # front page job 3, kept in design 13: the download button first, then the real program in the browser,
        # with one line of proof
        for code in CODES:
            p = page(code)
            top = re.search(r'<section class="scene sc-space" id="top".*?</section>', p, re.S).group(0)
            buttons = re.findall(r'<a class="btn( quiet)?" href="([^"]+)">', top)
            self.assertEqual(buttons, [("", "#download"), (" quiet", "app/?lang=%s" % code)], code)
            self.assertIn('<p class="proof">%s</p>' % texts(code)["proof"], top, code)
            self.assertIn("631", texts(code)["proof"], code)

    def test_front_page_order(self):
        # the shorter front page (the project owner, 6 Dec 2026: "still far too long"): the scenes, the AI helper, the
        # download and the folded word list; the rest is on the About page, in this order, the same in every language
        want = ["tools", "ai", "download", "words"]
        rest = ["how", "moves", "try", "aurora", "roadmap", "pingle", "thanks"]
        for code in CODES:
            p = page(code)
            got = sorted(want, key=lambda i: p.index('id="%s"' % i))
            self.assertEqual(got, want, code)
            for gone in rest + ["sl", "scripts", "helpers"]:
                self.assertNotIn('id="%s"' % gone, p, (code, gone))
            a = about(code)
            got = sorted(rest, key=lambda i: a.index('id="%s"' % i))
            self.assertEqual(got, rest, code)

    def test_program_and_ai_first(self):
        # the project owner, 5 Dec 2026: the value is in the program with its AI helper, so the download button comes
        # first, the program has the first and largest scene, the AI helper the next one, and a short AI section follows
        for code in CODES:
            p = page(code)
            t = texts(code)
            scenes = re.findall(r'<section class="scene (sc-\w+)".*?</section>', p, re.S)
            self.assertEqual(scenes[:2], ["sc-space", "sc-sea"], code)
            top = re.search(r'<section class="scene sc-space".*?</section>', p, re.S).group(0)
            self.assertIn("<h1 ", top, code)
            self.assertLess(top.index('href="#download"'), top.index('href="app/'), code)
            sea = re.search(r'<section class="scene sc-sea".*?</section>', p, re.S).group(0)
            self.assertIn('href="#ai"', sea, code)
            ai = re.search(r'<section class="block[^"]*" id="ai".*?</section>', p, re.S).group(0)
            self.assertEqual(ai.count("<li>"), 6, code)
            # design step D5: a real screenshot of the window, loaded only when the visitor scrolls to it
            self.assertIn('<img src="manual/img/connect-ai.png" width="640" height="640" loading="lazy" decoding="async" alt="%s">'
                          % html.escape(t["ai_shot_alt"], quote=True), ai, code)
            for key in ("ai_h", "ai_intro", "ai_safe", "ai_link") + tuple("ai_l%d" % i for i in range(1, 7)):
                self.assertIn(t[key], ai, (code, key))
                for short in ("LSL", "RLV", "BVH", ".anim", "MCP", "SLua"):
                    self.assertNotIn(short, t[key], (code, key, short))
            m = re.search(r'href="(manual[^"#]*\.html)#([^"]+)"', ai)
            self.assertIsNotNone(m, code)
            with open(os.path.join(DOCS, m.group(1)), encoding="utf-8") as f:
                self.assertIn('id="%s"' % m.group(2), f.read(), code)
            # say only what is tested: ChatGPT and others are written but not tested by us
            self.assertIn("ChatGPT", t["ai_safe"], code)

    def test_every_tool_has_a_scene_under_the_top(self):
        # front page job 2, in design 13 (6 Dec 2026): every tool gets a full-screen scene right after the top; the
        # program on the computer and in the browser, the AI helper, the library, Script Lab with the script checker,
        # sharing as a link, and the download
        for code in CODES:
            p = page(code)
            tools = re.search(r'<div class="scenes" id="tools">.*?\n</div>\n', p, re.S).group(0)
            self.assertLess(p.index('id="top-h"'), p.index('id="tools"'), code)
            self.assertLess(p.index('id="tools"'), p.index('id="ai"'), code)
            for href in ('#ai', 'library.html#%s' % code, 'scriptlab/', 'share.html', '#download', 'pinglyscript.html#%s' % code):
                self.assertIn('href="%s"' % href, tools, (code, href))
            self.assertIn('href="app/?lang=%s"' % code, p[:p.index('id="tools"')], code)
            self.assertIn(texts(code)["story_we"], about(code), code)
            self.assertIn("Claude", texts(code)["story_we"], code)
            self.assertIn("Claude", texts(code)["sc6_p"], code)

    def test_clear_language_word_list(self):
        # clear language (the project owner, 5 Dec 2026): the main texts avoid short forms; the word list at the
        # bottom explains them for those who want to know
        plain = ("lead", "s3_p", "r_now", "r_next", "dl_f1", "dl_f2", "sc2_p", "sc3_p", "sc4_p", "sc5_p", "sc6_p")
        for code in CODES:
            t = texts(code)
            for key in plain:
                for short in ("LSL", "RLV", "BVH", ".anim", "Bento", "SLua", "AppImage", "telemetry"):
                    self.assertNotIn(short, t[key], (code, key, short))
            p = page(code)
            self.assertLess(p.index('id="download"'), p.index('id="words"'), code)
            self.assertIn('<details class="words">', p, code)  # folded: one line until opened
            self.assertLess(p.index('id="words"'), p.index("</main>"), code)
            self.assertEqual(re.findall(r'<li><b>[^<]+</b>', re.search(r'id="words".*?</section>', p, re.S).group(0)).__len__(), 9, code)

    def test_no_personal_data(self):
        for code in CODES:
            p = page(code)
            self.assertIsNone(re.search(r"[\w.+-]+@[\w-]+\.[\w.]+", p), code)
            self.assertIsNone(re.search(r"C:\\Users|/home/|/Users/", p), code)


class ShortFrontAndAbout(unittest.TestCase):
    """The shorter front page in the dark studio style (design C, the project owner's choice of 6 Dec 2026) and the
    About page that holds what moved off it."""

    def test_front_is_short(self):
        # about half the old length: six scenes and at most three blocks (it had six scenes and twelve blocks)
        for code in CODES:
            main = re.search(r'<main id="main">.*?</main>', page(code), re.S).group(0)
            self.assertEqual(len(re.findall(r'<section class="scene ', main)), 6, code)
            self.assertLessEqual(len(re.findall(r'<section class="block', main)), 3, code)

    def test_front_is_dark_and_about_follows_the_theme(self):
        css = read("site.css")
        tokens = css[:css.index("/* ---- Base ---- */")]
        self.assertIn("body.front:not(.about){", tokens)
        for code in CODES:
            self.assertIn('<body class="front">', page(code), code)
            self.assertNotIn("data-theme-choice", page(code), code)  # nothing to switch on a page that is always dark
            self.assertIn('<body class="front about">', about(code), code)
            self.assertIn('data-theme-choice="light"', about(code), code)

    def test_about_page_languages_and_links(self):
        for code in CODES:
            a = about(code)
            t = texts(code)
            self.assertIn("<title>%s</title>" % t["about_title"], a, code)
            self.assertIn('<html lang="%s">' % HTML_LANG[code], a, code)
            picker = re.search(r'<ul class="langs small">(.*?)</ul>', a, re.S).group(1)
            self.assertEqual(re.findall(r'<a href="([^"]+)"', picker),
                             ["about.html"] + ["about.%s.html" % c for c in CODES[1:]], code)
            self.assertIn('<a class="brand" href="%s">' % BF.page_name(code), a, code)
            self.assertNotIn('aria-current="page"', a, code)  # not a menu entry of its own
            self.assertNotIn("location.replace", a, code)
            self.assertEqual(a.count("<h1 "), 1, code)
            self.assertIn('<script src="preview/preview.js" defer></script>', a, code)

    def test_footer_links_about_and_credits_qavimator(self):
        # QAvimator (Zi Ree and team) stays visible: one line in every footer, the full thanks on the About page
        for code in CODES:
            t = texts(code)
            self.assertIn("Zi Ree", t["foot_credit"], code)
            self.assertIn("QAvimator", t["foot_credit"], code)
            self.assertIn("Zi Ree", t["thanks_p1"], code)
            for p in (page(code), about(code)):
                self.assertIn('<a href="%s">%s</a>' % (BF.page_name(code, "about"), t["more_about"]), p, code)
                self.assertIn(t["foot_credit"], p, code)
                self.assertIn('<details class="std-more">', p, code)
                self.assertIn(t["std_not"], p, code)
            self.assertIn('id="thanks"', about(code), code)

    def test_thanks_easy_to_see(self):
        # the project owner, 7 Dec 2026: the thanks came out too little on the site. Now: a line with a link in the
        # last scene of the front page, an open (not folded) thank-you section at the top of every footer, and on the
        # About page a list of who gave what
        for code in CODES:
            t = texts(code)
            link = '<a href="%s#thanks">%s</a>' % (BF.page_name(code, "about"), t["foot_credit_link"])
            scene = re.search(r'<section class="scene sc-aurora".*?</section>', page(code), re.S).group(0)
            self.assertIn(t["sc6_thanks"], scene, code)
            self.assertIn(link, scene, code)
            self.assertIn("Zi Ree", t["sc6_thanks"], code)
            for p in (page(code), about(code)):
                foot = re.search(r'<footer class="site-foot">.*?</footer>', p, re.S).group(0)
                strip = re.search(r'<section class="thanks-foot".*?</section>', foot, re.S).group(0)
                self.assertLess(foot.index("thanks-foot"), foot.index("<details"), code)  # first, and never folded
                self.assertIn(t["foot_credit"], strip, code)
                self.assertIn(link, strip, code)
                self.assertIn("CREDITS.md", strip, code)
            for name in ("QAvimator", "Zi Ree", "Mesh2Motion", "CMU", "RuthAndRoth", "Firestorm", "Qt"):
                self.assertIn(name, t["foot_credit"], (code, name))
            thanks = re.search(r'<div class="prose" id="thanks">.*?</div>', about(code), re.S).group(0)
            self.assertEqual(thanks.count("<li><b>"), 6, code)
            listed = " ".join(t["th%d" % i] for i in range(1, 7))
            for name in ("Mesh2Motion", "mocap.cs.cmu.edu", "NSF EIA-0196217", "RuthAndRoth", "Linden Lab", "Firestorm",
                         "Kitty Barnett", "Qt", "CodeMirror", "Lucide", "Monocypher", "SLua", "OpenCollar", "rezless", "Aurora"):
                self.assertIn(name, listed, (code, name))
            self.assertIn("Aurora", t["th6"], code)
            # private material is never named
            for p in (page(code), about(code)):
                for private in ("Kimodo", "100STYLE", "training data", "AO framework"):
                    self.assertNotIn(private, words(p), (code, private))


class DownloadAndPrivacy(unittest.TestCase):
    def test_six_languages(self):
        for name in ("download.html", "privacy.html"):
            p = read(name)
            self.assertEqual(re.findall(r'<article id="(\w+)"', p), CODES, name)
            m = json.loads(re.search(r'<script type="application/json" id="i18n">(.*?)</script>', p, re.S).group(1))
            self.assertEqual(sorted(m), sorted(CODES), name)
            self.assertIn('<a href="#ja" hreflang="ja" lang="ja" aria-label="日本語">JA</a>', p)
            ja = article(p, "ja")
            self.assertIn('lang="ja"', ja)
            self.assertIn("draft-note", ja)
            self.assertIn("0.3.0-beta.2", ja)
            self.assertIn("beta.3", ja)
            # the home links go straight to the page in that language
            for code in CODES[1:]:
                self.assertNotIn('href="index.html#%s"' % code, p, name)
                self.assertIn('href="index.%s.html"' % code, article(p, code), (name, code))
        self.assertIn('L=["en","no","de","pl","nl","ja"]', read("site.js"))

    def test_safety_and_uninstall_in_every_language(self):
        p = read("download.html")
        for code in CODES:
            a = article(p, code)
            self.assertIn('<section aria-labelledby="%s-safe">' % code, a, code)
            self.assertRegex(a, r'<section aria-labelledby="%s-rm"%s>' % (code, ' lang="en"' if code == "en" else ""))
            self.assertIn("blob/main/SECURITY.md", a, code)
            self.assertIn("Antigravity", a, code)
            self.assertRegex(a, r"Claude[,、] ?ChatGPT", code)


if __name__ == "__main__":
    unittest.main()
