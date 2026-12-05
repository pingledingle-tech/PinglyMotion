#!/usr/bin/env python3
"""AI help on the Script Lab web page (WP-22, docs/SCRIPT_LAB_WEB.md "AI help").

- The page has a Content-Security-Policy: only its own files run (plus the one small theme script, by its hash),
  and it can reach no address but its own site and Anthropic's API. No inline scripts beyond the hash; 'unsafe-eval'
  only because the Qt for WebAssembly program needs it, and the page's own code never evaluates text.
- The AI code talks to api.anthropic.com only, and only through one fetch; the visitor's key is never written into
  the page's own script store.
- The privacy page says, in all six languages, that AI help sends the script to Anthropic only when the visitor uses
  it with their own key and agrees.
- The Node unit test of docs/scriptlab/aihelp.js passes (when Node is installed).
Run: python3 tests/test_site_scriptlab_aihelp.py"""

import base64
from html.parser import HTMLParser
import hashlib
import os
import re
import shutil
import subprocess
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
LAB = os.path.join(ROOT, "docs", "scriptlab")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


class Scripts(HTMLParser):
    """Every <script> of a page, read by Python's HTML parser (any letter case): inline texts and src values."""

    def __init__(self):
        super().__init__(convert_charrefs=False)
        self.inline, self.sources, self._open, self._text = [], [], False, []

    def handle_starttag(self, tag, attrs):
        if tag == "script":
            src = dict(attrs).get("src")
            if src is not None:
                self.sources.append(src)
            else:
                self._open, self._text = True, []

    def handle_data(self, data):
        if self._open:
            self._text.append(data)

    def handle_endtag(self, tag):
        if tag == "script" and self._open:
            self.inline.append("".join(self._text))
            self._open = False


def scripts(page):
    parser = Scripts()
    parser.feed(page)
    parser.close()
    return parser


def policy():
    page = read("docs", "scriptlab", "index.html")
    m = re.search(r'<meta http-equiv="Content-Security-Policy" content="([^"]+)">', page)
    if not m:
        return page, {}
    rules = {}
    for part in m.group(1).split(";"):
        words = part.split()
        if words:
            rules[words[0]] = words[1:]
    return page, rules


class Policy(unittest.TestCase):
    def test_the_policy_comes_before_every_script(self):
        page, rules = policy()
        self.assertTrue(rules, "no Content-Security-Policy meta tag")
        self.assertLess(page.index("Content-Security-Policy"), page.index("<script"))

    def test_only_own_scripts_and_the_hashed_theme_script_run(self):
        page, rules = policy()
        found = scripts(page)
        inline = found.inline
        self.assertEqual(len(inline), 1, "exactly one inline script (the theme switch)")
        digest = "'sha256-" + base64.b64encode(hashlib.sha256(inline[0].encode("utf-8")).digest()).decode() + "'"
        self.assertEqual(sorted(rules["script-src"]), sorted(["'self'", digest, "'wasm-unsafe-eval'", "'unsafe-eval'"]),
                         "script-src must be 'self', the theme script's hash, 'wasm-unsafe-eval' and 'unsafe-eval' "
                         "(the Qt for WebAssembly start-up code needs it) only")
        for src in found.sources:
            self.assertNotRegex(src, r"^(https?:)?//", f"script from another site: {src}")

    def test_the_page_reaches_only_itself_and_anthropic(self):
        _, rules = policy()
        self.assertEqual(rules["connect-src"], ["'self'", "https://api.anthropic.com"])
        self.assertEqual(rules["default-src"], ["'self'"])
        for name in ("object-src", "base-uri", "form-action", "worker-src"):
            self.assertEqual(rules[name], ["'none'"], name)


class Code(unittest.TestCase):
    def test_the_ai_code_has_one_address_and_one_fetch(self):
        ai = read("docs", "scriptlab", "aihelp.js")
        self.assertEqual(sorted(set(re.findall(r"https://[\w./-]+", ai))), ["https://api.anthropic.com/v1/messages"])
        self.assertEqual(len(re.findall(r"\bfetchFn\(", ai)), 1)
        self.assertNotIn("XMLHttpRequest", ai)
        self.assertNotIn("sendBeacon", ai)
        self.assertNotIn("innerHTML", ai)

    def test_the_page_code_shows_answers_as_text_and_sends_nothing_itself(self):
        lab = read("docs", "scriptlab", "scriptlab.js")
        for word in ("innerHTML", "outerHTML", "insertAdjacentHTML", "XMLHttpRequest", "sendBeacon", "fetch(", "eval("):
            self.assertNotIn(word, lab, word)

    def test_the_key_is_not_kept_with_the_script(self):
        lab = read("docs", "scriptlab", "scriptlab.js")
        save = re.search(r"function save\(\) \{(.*?)\n\}", lab, re.S).group(1)
        self.assertNotIn("aiKey", save)
        self.assertIn("const AI_STORE = 'pinglymotion-scriptlab-ai'", lab)

    def test_no_real_key_in_the_repository_files(self):
        for folder in (LAB, os.path.join(ROOT, "tools", "web", "scriptlab")):
            for name in os.listdir(folder):
                path = os.path.join(folder, name)
                if os.path.isfile(path) and name.endswith((".js", ".mjs", ".html")):
                    with open(path, encoding="utf-8") as f:
                        text = f.read()
                    for key in re.findall(r"sk-ant-[A-Za-z0-9_-]{8,}", text):
                        self.assertTrue(key.startswith("sk-ant-test-0"), f"{name}: {key[:12]}...")


class Privacy(unittest.TestCase):
    def test_every_language_names_anthropic_for_ai_help(self):
        page = read("docs", "privacy.html")
        for code in ("en", "no", "de", "pl", "nl", "ja"):
            article = re.search(rf'<article id="{code}"[^>]*>(.*?)</article>', page, re.S).group(1)
            self.assertIn("api.anthropic.com", article, code)
            self.assertIn("pinglymotion-scriptlab-ai", article, code)


class Unit(unittest.TestCase):
    @unittest.skipUnless(shutil.which("node"), "node is not installed")
    def test_the_node_unit_test_passes(self):
        run = subprocess.run(["node", os.path.join(ROOT, "tools", "web", "scriptlab", "aihelp_test.mjs")],
                             capture_output=True, text=True, timeout=120)
        self.assertEqual(run.returncode, 0, run.stdout[-2000:] + run.stderr[-2000:])


if __name__ == "__main__":
    unittest.main()
