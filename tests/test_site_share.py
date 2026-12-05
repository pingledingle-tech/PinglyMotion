#!/usr/bin/env python3
"""The website's share page (docs/share.html and docs/sharelink/, WP-25): an animation travels inside the link, after the "#", and nothing is
sent anywhere. These checks read the page and its script: the page may load only its own files (Content Security
Policy with no network access, the inline theme script allowed by its hash), the script has no way to send data
(no fetch, no XMLHttpRequest, no WebSocket, no beacon) and never puts link data into the page as HTML, the page says
what is sent where and credits QAvimator, and the Pages workflow publishes the page.
The page in a browser (make a link, play it, bad links, keyboard, themes) is tested by tools/web/share/page_test.mjs.
Licensed under the GNU General Public License version 2 or later."""
import base64
import hashlib
import html.parser
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "ci"))
import changes  # noqa: E402


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


PAGE = read("docs", "share.html")
SCRIPT = read("docs", "sharelink", "share.js")


class Scripts(html.parser.HTMLParser):
    """Every <script> element of a page (any letter case), with its attributes and its text: an HTML parser, not a
    regular expression, so no way of writing the tag is missed."""

    def __init__(self, page):
        super().__init__(convert_charrefs=True)
        self.found = []  # (attributes, text)
        self._open = None
        self.feed(page)
        self.close()

    def handle_starttag(self, tag, attrs):
        if tag == "script":
            self._open = (dict(attrs), [])

    def handle_data(self, data):
        if self._open is not None:
            self._open[1].append(data)

    def handle_endtag(self, tag):
        if tag == "script" and self._open is not None:
            self.found.append((self._open[0], "".join(self._open[1])))
            self._open = None


SCRIPTS = Scripts(PAGE).found


def csp():
    m = re.search(r'<meta http-equiv="Content-Security-Policy" content="([^"]+)">', PAGE)
    return dict((p.split(" ", 1) + [""])[:2] for p in (x.strip() for x in m.group(1).split(";")) if p) if m else {}


class Page(unittest.TestCase):
    def test_csp_allows_no_network_and_only_own_files(self):
        c = csp()
        self.assertEqual(c.get("default-src"), "'none'")
        self.assertEqual(c.get("connect-src"), "'none'")
        self.assertEqual(c.get("form-action"), "'none'")
        self.assertEqual(c.get("base-uri"), "'none'")
        self.assertEqual(c.get("style-src"), "'self'")
        self.assertNotIn("unsafe", " ".join(c.values()))
        self.assertNotIn("http", " ".join(c.values()))

    def test_inline_script_matches_its_hash(self):
        inline = [text for attrs, text in SCRIPTS if "src" not in attrs]
        self.assertEqual(len(inline), 1, "only the theme script may be inline")
        digest = base64.b64encode(hashlib.sha256(inline[0].encode("utf-8")).digest()).decode()
        self.assertEqual(csp().get("script-src"), "'self' 'sha256-%s'" % digest)

    def test_only_own_scripts_and_styles(self):
        self.assertEqual([attrs["src"] for attrs, _ in SCRIPTS if "src" in attrs], ["site.js", "sharelink/share.js"])
        self.assertEqual(re.findall(r'<link rel="stylesheet" href="([^"]+)"', PAGE), ["site.css", "sharelink/share.css"])

    def test_no_referrer(self):
        self.assertIn('<meta name="referrer" content="no-referrer">', PAGE)

    def test_links_go_to_this_site_or_the_repository(self):
        for href in re.findall(r'href="([^"]+)"', PAGE):
            if href.startswith(("http://", "https://")):
                self.assertTrue(href.startswith("https://github.com/pingledingle-tech/PinglyMotion"), href)

    def test_says_what_is_sent_where(self):
        m = re.search(r'<section class="share-privacy".*?</section>', PAGE, re.S)
        self.assertIsNotNone(m)
        text = re.sub(r"\s+", " ", re.sub(r"<[^>]+>", "", m.group(0)))
        for words in ("after the # sign", "not uploaded", "not stored", "Anyone who has the link",
                      "not the file name, not props", "GitHub Pages"):
            self.assertIn(words, text)
        self.assertIn('href="privacy.html"', m.group(0))

    def test_no_compliance_claims(self):
        for word in ("GDPR", "ISO", "certified", "compliant", "guarantee"):
            self.assertNotIn(word, PAGE)

    def test_credits_qavimator(self):
        self.assertIn("QAvimator, by Zi Ree and the QAvimator team", PAGE)

    def test_without_javascript_says_so(self):
        self.assertRegex(PAGE, r"<noscript>.*needs JavaScript.*</noscript>")

    def test_ids_the_script_uses_exist(self):
        for i in sorted(set(re.findall(r"el\('([a-z-]+)'\)", SCRIPT))):
            self.assertIn('id="%s"' % i, PAGE, i)


class Script(unittest.TestCase):
    def test_cannot_send_anything(self):
        for word in ("fetch(", "XMLHttpRequest", "WebSocket", "sendBeacon", "EventSource", "import(", "postMessage",
                     "localStorage", "sessionStorage", "indexedDB", "document.cookie"):
            self.assertNotIn(word, SCRIPT, word)

    def test_never_builds_html_from_data(self):
        for word in ("innerHTML", "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function"):
            self.assertNotIn(word, SCRIPT, word)

    def test_limits_match_the_program_readers(self):
        # docs/DINGLE_FORMAT.md, "Limits"
        self.assertIn("joints: 256", SCRIPT)
        self.assertIn("depth: 64", SCRIPT)
        self.assertIn("frames: 10000", SCRIPT)
        self.assertIn("nameBytes: 128", SCRIPT)
        self.assertIn("textBytes: 16 * 1024 * 1024", SCRIPT)

    def test_link_format(self):
        self.assertIn("export const PREFIX = 'a1.';", SCRIPT)
        self.assertIn("new CompressionStream('deflate')", SCRIPT)
        self.assertIn("new DecompressionStream('deflate')", SCRIPT)

    def test_props_never_go_into_a_link(self):
        trim = SCRIPT[SCRIPT.index("export function trimDingle"):SCRIPT.index("export function parseText")]
        for key in ("props", "camera", "extensions", "generator", "mesh"):
            self.assertNotIn("out.%s" % key, trim)
            self.assertNotIn("%s:" % key, trim)


class Publishing(unittest.TestCase):
    def test_pages_workflow_copies_the_page(self):
        wf = read(".github", "workflows", "pages.yml")
        self.assertIn("      - docs/sharelink/**", wf)
        self.assertIn("      - docs/share.html", wf)
        self.assertIn("cp docs/sharelink/share.js docs/sharelink/share.css _site/sharelink/", wf)
        self.assertIn("cp docs/share.html _site/share.html", wf)

    def test_ci_runs_the_website_job_for_the_page(self):
        for p in ("docs/share.html", "docs/sharelink/share.js", "docs/sharelink/share.css"):
            self.assertEqual(changes.kind(p), "website", p)

    def test_browser_test_workflow_watches_the_page(self):
        wf = read(".github", "workflows", "site-share.yml")
        for p in ("'docs/share.html'", "'docs/sharelink/**'", "'tools/web/share/**'", "'.github/workflows/site-share.yml'"):
            self.assertIn(p, wf)


if __name__ == "__main__":
    unittest.main()
