#!/usr/bin/env python3
"""Builds the front page and the About page of the website in every language from two templates.

docs/site/front.html (the front page) and docs/site/about.html (About PinglyMotion: how it works, moves, trying it in
the browser, the roadmap, Pingle's story and thanks) are pages with {{key}} places; {{>top}} and {{>foot}} put in the
shared top and footer (docs/site/part_top.html, part_foot.html). docs/site/<code>.json holds the texts of one language.
The result is docs/index.html and docs/about.html (English) and docs/index.<code>.html and docs/about.<code>.html for
the other languages. The front page is dark in both themes (design C "dark studio", the project owner's choice of
6 Dec 2026), so it has no theme switch (between <!--THEMES--> marks); the About page follows the theme. The pages are
committed, so GitHub Pages and the tests read plain files; tests/test_site_front_i18n.py checks that they are
up to date. The release version is in docs/site/release.json ({{version}}, and %VERSION% in the texts). The texts may hold simple markup (<b>, <strong>, links); they come from this repository only.

The build status section (<!--BUILD-->) is filled in later by tools/site/build_status.py, in English.
The joke "mare" button and script (between <!--MARE--> marks) are only on the English page: the mare letters
are made for English words.

Usage: python3 tools/site/build_front.py          write the pages
       python3 tools/site/build_front.py --check  exit 1 when a page is not up to date
"""

import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_menu  # noqa: E402  the one menu of every page

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "..", "docs")
SITE = os.path.join(DOCS, "site")

# code, html lang, button text, name in its own language
LANGS = [
    ("en", "en", "EN", "English"),
    ("no", "nb", "NO", "Norsk"),
    ("de", "de", "DE", "Deutsch"),
    ("pl", "pl", "PL", "Polski"),
    ("nl", "nl", "NL", "Nederlands"),
    ("ja", "ja", "JA", "日本語"),
]
CODES = [c for c, _, _, _ in LANGS]
# languages that have their own manual (docs/manual.<code>.html and the PDF); the others link the English one
MANUAL_LANGS = ["en", "no", "de", "pl", "nl"]
PLACE = re.compile(r"\{\{(\w+)\}\}")
MARE = re.compile(r"<!--MARE-->.*?<!--/MARE-->", re.S)
THEMES = re.compile(r"<!--THEMES-->.*?<!--/THEMES-->", re.S)
PART = re.compile(r"\{\{>(\w+)\}\}")
# template, base name of the built page, body class
PAGES = [("front.html", "index", "front"), ("about.html", "about", "front about")]


def page_name(code, base="index"):
    return "%s.html" % base if code == "en" else "%s.%s.html" % (base, code)


def version():
    """The release the download buttons point to: docs/site/release.json (see tools/site/sync_release.py)."""
    with open(os.path.join(SITE, "release.json"), encoding="utf-8") as f:
        return json.load(f)["version"]


def texts(code):
    with open(os.path.join(SITE, code + ".json"), encoding="utf-8") as f:
        raw = json.load(f)
    return dict((k, v.replace("%VERSION%", version()) if isinstance(v, str) else v) for k, v in raw.items())


def lang_links(current, base="index"):
    rows = []
    for code, lang, short, name in LANGS:
        cur = ' aria-current="true"' if code == current else ""
        rows.append('      <li><a href="%s" hreflang="%s" lang="%s" aria-label="%s"%s>%s</a></li>'
                    % (page_name(code, base), lang, lang, name, cur, short))
    return "\n".join(rows)


def foot_links(current, base="index"):
    return " · ".join('<a href="%s" hreflang="%s" lang="%s">%s</a>' % (page_name(c, base), l, l, n)
                      for c, l, _, n in LANGS if c != current)


def redirect():
    # old links such as index.html#no (the manual's home link) go to the page in that language
    others = [c for c in CODES if c != "en"]
    cond = "||".join('h==="%s"' % c for c in others)
    return 'var h=location.hash.slice(1);if(%s)location.replace("index."+h+".html");' % cond


def template_text(name):
    with open(os.path.join(SITE, name), encoding="utf-8") as f:
        text = f.read()
    return PART.sub(lambda m: template_text("part_%s.html" % m.group(1)), text)


def build(code, name="front.html", base="index", body="front"):
    template = template_text(name)
    t = dict(texts(code))
    lang = dict((c, l) for c, l, _, _ in LANGS)[code]
    note = t.get("draft_note", "")
    t.update({
        "lang": lang,
        "version": version(),
        "code": code,
        "self": page_name(code, base),
        "home": page_name(code),
        "about": page_name(code, "about"),
        "body_class": body,
        "langs": lang_links(code, base),
        "foot_langs": foot_links(code, base),
        "menu": "\n".join("    " + i for i in build_menu.items(code, current="home" if base == "index" else None)),
        "manual": "manual.html" if code not in MANUAL_LANGS or code == "en" else "manual.%s.html" % code,
        "pdf": "PinglyMotion-Manual.pdf" if code not in MANUAL_LANGS or code == "en"
        else "PinglyMotion-Manual.%s.pdf" % code,
        "redirect": redirect() if code == "en" and base == "index" else "",
        "draft": ('<div class="wrap"><p class="draft-note" role="note">%s</p></div>\n' % note) if note else "",
    })
    if base == "about":
        t["title"], t["desc"] = t["about_title"], t["about_desc"]
    if code != "en":
        template = MARE.sub("", template)
    if base == "index":
        template = THEMES.sub("", template)
    else:
        template = template.replace("<!--THEMES-->", "").replace("<!--/THEMES-->", "")
    missing = sorted(set(PLACE.findall(template)) - set(t))
    if missing:
        raise SystemExit("%s.json is missing: %s" % (code, ", ".join(missing)))
    return PLACE.sub(lambda m: t[m.group(1)], template)


def main(argv):
    check = "--check" in argv
    stale = []
    for name, base, body in PAGES:
        for code in CODES:
            out = build(code, name, base, body)
            path = os.path.join(DOCS, page_name(code, base))
            old = None
            if os.path.exists(path):
                with open(path, encoding="utf-8") as f:
                    old = f.read()
            if old != out:
                if check:
                    stale.append(page_name(code, base))
                else:
                    with open(path, "w", encoding="utf-8") as f:
                        f.write(out)
    if stale:
        print("not up to date (run python3 tools/site/build_front.py): " + ", ".join(stale))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
