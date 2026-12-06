#!/usr/bin/env python3
"""Builds the homepage: docs/index.html and its language pages (docs/index.<code>.html) plus the build section.

Used by .github/workflows/pages.yml. The build section comes from the build numbers of tools/build_stats.py
(the same numbers as the weekly report: build time per machine, build cache, wasted minutes; no names,
no people), so nothing is kept up to date by hand. Without data (no token, no network) the page is still
built, with a plain note instead of numbers.

Usage: python3 tools/site/build_status.py <out_dir>
Environment: GITHUB_TOKEN (optional), GITHUB_REPOSITORY (default below).
"""

import html
import json
import os
import re
import shutil
import sys
import urllib.request
from datetime import datetime, timedelta, timezone

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

import build_stats  # noqa: E402

REPO_DEFAULT = "pingledingle-tech/PinglyMotion"
BUILD_START = "<!--BUILD-->"
BUILD_END = "<!--/BUILD-->"
MAX_BUILD_PAGES = 5  # pages of 100 Build runs
# files next to docs/index.html that are published with it
# the manual: one page and one PDF per site language (English has no language code in its names), and the mare page
MANUAL_LANGS = ["en", "no", "de", "pl", "nl"]
MANUAL_FILES = ["manual.html" if c == "en" else "manual.%s.html" % c for c in MANUAL_LANGS] + ["manual.mare.html"] \
    + ["PinglyMotion-Manual.pdf" if c == "en" else "PinglyMotion-Manual.%s.pdf" % c for c in MANUAL_LANGS]
EXTRA_FILES = ["download.html", "privacy.html", "pinglyscript.html", "library.html", "home.html"] + MANUAL_FILES + ["site.css", "site.js", "logo.svg"]
# the front page and the About page in every language (tools/site/build_front.py); the build section is on the
# About page since the shorter front page (6 Dec 2026), and a page without the marks is copied as it is
FRONT_LANGS = ["en", "no", "de", "pl", "nl", "ja"]
FRONT_PAGES = ["%s.html" % b if c == "en" else "%s.%s.html" % (b, c) for b in ("index", "about") for c in FRONT_LANGS]


def api(path, repo, token):
    req = urllib.request.Request("https://api.github.com/repos/%s/%s" % (repo, path))
    req.add_header("Accept", "application/vnd.github+json")
    req.add_header("User-Agent", "pinglymotion-site-build")
    if token:
        req.add_header("Authorization", "Bearer " + token)
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def fetch_build(repo, token, now=None):
    """The build numbers (tools/build_stats.py), or None when GitHub cannot be reached."""
    now = now or datetime.now(timezone.utc).replace(microsecond=0)
    since = (now - timedelta(days=build_stats.DAYS)).strftime("%Y-%m-%d")
    try:
        runs = []
        for page in range(1, MAX_BUILD_PAGES + 1):
            batch = api("actions/workflows/build.yml/runs?created=%%3E%%3D%s&per_page=100&page=%d" % (since, page),
                        repo, token).get("workflow_runs", [])
            runs.extend(batch)
            if len(batch) < 100:
                break
        return build_stats.build_numbers(runs, lambda path: api(path, repo, token), now)
    except Exception as e:
        print("build data not available: %s" % e, file=sys.stderr)
        return None


def render_build(numbers):
    """The build section: only build numbers. Pure, so it is testable."""
    if numbers is None:
        body = ("<p>The build numbers could not be loaded when this page was built. "
                "See the project on GitHub for the current state.</p>")
    else:
        medians = numbers["median_minutes"]
        if medians:
            rows = "".join("<li>%s: %s</li>" % (html.escape(name), html.escape(build_stats.minutes_text(m)))
                           for name, m in medians.items())
            times = "<h3>Middle build time per machine</h3><ul>%s</ul>" % rows
        else:
            times = "<h3>Middle build time per machine</h3><p>No finished builds in the last %d days.</p>" % numbers["days"]
        body = ("<p>The last %d days.</p>%s<h3>Build cache</h3><p>%s.</p><h3>Wasted minutes</h3>"
                "<p>%d min in %d builds that failed, were cancelled or timed out.</p>") % (
            numbers["days"], times, html.escape(build_stats.cache_text(numbers["cache"])[:1].upper() + build_stats.cache_text(numbers["cache"])[1:]),
            round(numbers["wasted_minutes"]), numbers["wasted_runs"])
    return ("%s<section class=\"status\" id=\"build\" lang=\"en\" aria-labelledby=\"build-h\">"
            "<h2 id=\"build-h\">Build status</h2>%s"
            "<p class=\"note\">Build numbers only. Built automatically from GitHub when the page is published.</p>"
            "</section>%s") % (BUILD_START, body, BUILD_END)


def insert_build(page, section):
    pattern = re.compile(re.escape(BUILD_START) + ".*?" + re.escape(BUILD_END), re.S)
    if not pattern.search(page):
        return page
    return pattern.sub(lambda _: section, page, count=1)


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    here = os.path.dirname(os.path.abspath(__file__))
    repo = os.environ.get("GITHUB_REPOSITORY", REPO_DEFAULT)
    token = os.environ.get("GITHUB_TOKEN", "")
    os.makedirs(argv[1], exist_ok=True)
    # the other pages and the shared style and script of the website
    for name in EXTRA_FILES:
        shutil.copyfile(os.path.join(here, "..", "..", "docs", name), os.path.join(argv[1], name))
    build = None  # fetched once, for the first page that needs it
    for name in FRONT_PAGES:
        with open(os.path.join(here, "..", "..", "docs", name), encoding="utf-8") as f:
            out = f.read()
        if BUILD_START in out:
            if build is None:
                build = render_build(fetch_build(repo, token))
            out = insert_build(out, build)
        with open(os.path.join(argv[1], name), "w", encoding="utf-8") as f:
            f.write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
