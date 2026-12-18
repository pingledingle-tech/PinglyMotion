#!/usr/bin/env python3
"""The website page about pinglyscript (docs/pinglyscript.html): six languages like the other pages, the
facts it must say (a simulation, not Second Life; glibc 2.35; --version; the download script for Claude
sessions), links only to this repository, published by the page builder, linked from the front page.
Licensed under the GNU General Public License version 2 or later."""
import json
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
REPO = "https://github.com/pingledingle-tech/PinglyMotion"
CODES = ["en", "no", "de", "pl", "nl", "ja"]
sys.path.insert(0, os.path.join(ROOT, "tools", "site"))


def read(*parts):
    with open(os.path.join(DOCS, *parts), encoding="utf-8") as f:
        return f.read()


def article(page, code):
    m = re.search(r'<article id="%s".*?</article>' % code, page, re.S)
    return m.group(0) if m else ""


class Page(unittest.TestCase):
    page = read("pinglyscript.html")

    def test_six_languages_and_their_texts(self):
        self.assertEqual(re.findall(r'<article id="(\w+)"', self.page), CODES)
        m = json.loads(re.search(r'<script type="application/json" id="i18n">(.*?)</script>', self.page, re.S).group(1))
        self.assertEqual(sorted(m), sorted(CODES))
        for code in CODES:
            a = article(self.page, code)
            for section in ("what", "who", "does", "not", "dl", "use", "ver", "safe"):
                self.assertIn('<section aria-labelledby="%s-%s">' % (code, section), a, (code, section))
            # the AI translations say so; English and Norwegian are the owner's languages
            self.assertEqual("draft-note" in a, code in ("de", "pl", "nl", "ja"), code)
            self.assertIn('href="%s"' % ("index.html" if code == "en" else "index.%s.html" % code), a, code)

    def test_facts_in_every_language(self):
        for code in CODES:
            a = article(self.page, code)
            for fact in ("glibc 2.35", "pinglyscript --version", "0.3.0-beta.3-12-e92f9e2", "tools/get_pinglyscript.sh",
                         "--keep tests/bin", "pinglyscript check hud.lsl", "SLua", "529",
                         "releases/download/latest/PinglyMotion-latest-windows.zip",
                         "releases/download/latest/pinglyscript-latest-linux.tar.gz",
                         "blob/main/docs/VSCODE.md", "blob/main/docs/SCRIPT_CLI.md"):
                self.assertIn(fact, a, (code, fact))
        en = article(self.page, "en")
        self.assertIn("The sandbox is a simulation, not Second Life.", en)
        self.assertIn("there is no certificate", en)
        self.assertIn("not signed", en)

    def test_chat_ai_guide_and_ready_text(self):
        # A chat AI (ChatGPT and others) cannot run the checker: the guide says so and works by copy and paste,
        # in Script Lab or with the Windows checker; the ready text is the same in every language.
        texts = set()
        for code in CODES:
            a = article(self.page, code)
            for section in ("chat", "prompt"):
                self.assertIn('<section aria-labelledby="%s-%s">' % (code, section), a, (code, section))
            self.assertIn('href="#%s-chat"' % code, a, code)
            self.assertIn('href="#%s-prompt"' % code, a, code)
            chat = re.search(r'<section aria-labelledby="%s-chat">.*?</section>' % code, a, re.S).group(0)
            for fact in ('href="scriptlab/"', "Copy question for your AI", "Check the pasted answer",
                         "releases/download/latest/PinglyMotion-latest-windows.zip", "C:\\PinglyMotion",
                         ".\\pinglyscript.exe check myscript.lsl | Set-Clipboard",
                         ".\\pinglyscript.exe run myscript.lsl --test myscript.pinglytest.json | Set-Clipboard",
                         "RESULT check: PASS", "blob/main/tools/agent/README.md"):
                self.assertIn(fact, chat, (code, fact))
            m = re.search(r'<textarea class="prompt" id="%s-prompt-text"[^>]*\breadonly\b[^>]*lang="en"[^>]*>(.*?)</textarea>'
                          % code, a, re.S)
            self.assertTrue(m, code)
            texts.add(m.group(1))
        self.assertEqual(len(texts), 1)
        text = texts.pop()
        for fact in ("You cannot run it yourself", "pinglyscript check myscript.lsl", "pinglyscript rlv myscript.lsl",
                     "--test myscript.pinglytest.json", "runtime-unsupported", "[syntax-checked]", "[simulated]",
                     "{&quot;no_errors&quot;: true}" if "&quot;" in text else '{"no_errors": true}',
                     "not in Second Life", "Answer in the language I write in"):
            self.assertIn(fact, text, fact)
        # the Script Lab buttons the guide names exist on that page
        lab = read("scriptlab", "index.html")
        for label in (">Check<", ">Run<", "AI help (optional)", ">Copy question for your AI<", ">Check the pasted answer<",
                      "The AI's answer", ">Fix the script<"):
            self.assertIn(label, lab, label)

    def test_no_claims_we_must_not_make(self):
        low = self.page.lower()
        for word in ("aurora", "iso ", "certified", "guarantee", "endorsed by linden"):
            self.assertNotIn(word, low, word)

    def test_one_style_file_no_outside_requests(self):
        self.assertIn('<link rel="stylesheet" href="site.css">', self.page)
        self.assertNotIn("<style", self.page)
        self.assertEqual(re.findall(r'<script src="([^"]*)"', self.page), ["site.js"])
        self.assertEqual(re.findall(r'\bsrc="([^"]*)"', self.page), ["site.js"])
        for url in re.findall(r'href="(https?://[^"]+)"', self.page):
            self.assertTrue(url.startswith(REPO), url)

    def test_no_personal_data(self):
        self.assertIsNone(re.search(r"[\w.+-]+@[\w-]+\.[\w.]+", self.page))
        self.assertIsNone(re.search(r"C:\\Users|/home/|/Users/", self.page))

    def test_published_and_linked(self):
        import build_status as b
        self.assertIn("pinglyscript.html", b.EXTRA_FILES)
        self.assertIn("docs/pinglyscript.html", read("..", ".github", "workflows", "pages.yml"))
        for code in CODES:
            front = read("index.html" if code == "en" else "index.%s.html" % code)
            self.assertIn('href="pinglyscript.html#%s"' % code, front, code)

    def test_code_blocks_scroll_inside(self):
        css = read("site.css")
        self.assertRegex(css, r"\npre\{[^}]*overflow-x:auto")
        # a block that scrolls sideways can be reached by Tab, so the arrow keys scroll it (WCAG 2.1.1)
        page = read("pinglyscript.html")
        self.assertGreater(page.count("<pre"), 0)
        self.assertEqual(page.count("<pre"), page.count('<pre tabindex="0">'))


if __name__ == "__main__":
    unittest.main()
