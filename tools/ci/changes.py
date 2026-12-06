#!/usr/bin/env python3
"""Which CI jobs a pull request needs, from the list of files it changes.

Reads one path per line on standard input (the output of
`git diff --name-only BASE...HEAD`) and prints five lines for $GITHUB_OUTPUT:

  code=true|false     the program may have changed: the Linux, Windows and
                      sanitizer builds and the C++ CodeQL analysis run
  analyze=true|false  something other than text changed: CodeQL analyses the
                      Python and the workflows
  site=true|false     a website file changed: the website tests run
  python=true|false   a Python file (.py) changed: CodeQL analyses the Python
  actions=true|false  a file under .github/workflows/ or .github/actions/
                      changed: CodeQL analyses the workflows

Each file is one of three kinds:
  text     Markdown anywhere, docs/, LICENSE, COPYING, INSTALL, except the
           files a test reads (below)
  website  issue templates, tools/site/ and its test, the Pages workflow,
           the auto-merge script and its test (the website job runs both
           tests), the website page tests tests/test_site_*.py, and the docs/
           files only those website tests read (the pages, the manual)
  program  everything else (src/, CMake, tests, other tools, every other
           workflow, this script) and the docs/ files that tests of the Linux
           job read, including the mockup (C++ tests read it)

A program file that the website tests also read (the mockup) runs the website
job as well (SITE_ALSO).

`analyze` is kept for older readers; codeql.yml reads `python` and `actions`.

Anything not listed as text or website counts as program, so a new kind of
file starts the full build until someone adds it here on purpose.
Used by .github/workflows/build.yml and codeql.yml; tests: tests/test_ci_changes.py.
"""

import re
import sys

TEXT = re.compile(r"(\.md$|^docs/|^LICENSE$|^COPYING$|^INSTALL$)")

# files that only build or describe the website (GitHub Pages) and the issue forms
WEBSITE_PREFIXES = (
    ".github/ISSUE_TEMPLATE/",
    "tools/site/",
)
WEBSITE_FILES = {
    "tests/test_build_status.py",
    # the Pages workflow and the auto-merge script: no program code; the website job runs
    # tests/test_ci_auto_merge.py (which reads both) and the Work board runs tests/test_watch.py
    # (which reads every workflow) on every pull request
    ".github/workflows/pages.yml",
    "tools/ci/auto_merge.py",
    "tests/test_ci_auto_merge.py",
}
# tests of the website pages themselves (the website job runs them)
WEBSITE_TESTS = re.compile(r"^tests/test_site_[^/]+\.py$")

# Files under docs/ (and other "text") that a test reads. A change to one of them can turn a
# test red, so it is not text-only (a docs-only merge once left a red test on main).
# tests/test_ci_changes.py scans the tests for what they read and fails when a file
# found there is still classified as text.
# Read by the tests of the Linux job (ctest and the Python tests): full build and tests.
PROGRAM_READ_FILES = {
    ".github/pull_request_template.md",
    "docs/ASSISTANT_GUIDE.md",
    "docs/CONTROL.md",  # tests/tst_control.cpp compares its command list
    "docs/README.md",
    "docs/SECURITY_AUDIT.md",
    "docs/TEACHING.md",
    "docs/design_tokens.json",
    "docs/EXAMPLES.md",
    "docs/vscode/tasks.json",  # tests/test_vscode_tasks.py reads it
}
PROGRAM_READ_PREFIXES = (
    "docs/research/",
    # the C++ GUI tests read docs/mockup/index.html (a mockup-only merge with the builds
    # skipped once left main red); the website tests read it too, see SITE_ALSO
    "docs/mockup/",
    # the Script Lab web page (WP-15): its browser test runs with the Script Lab program it loads
    "docs/scriptlab/",
    # PinglyMotion in the browser (WP-05): its browser test runs with the web build of the program (web.yml)
    "docs/tryweb/",
)
# program files that the website tests read as well: they run both the builds and the website job
SITE_ALSO_PREFIXES = (
    "docs/mockup/",
)
# Read only by the website tests (the "website" job): that job runs, the program builds do not.
WEBSITE_READ_FILES = {
    "CREDITS.md",
    # the moving figures of the front page (tools/site/build_preview.py, tests/test_site_front_preview.py)
    "docs/preview/clips.json",
    "docs/preview/preview.js",
    "docs/UX_DECISIONS.md",
    "docs/home.html",
    "docs/index.html",
    "docs/download.html",
    "docs/privacy.html",
    "docs/pinglyscript.html",
    "docs/library.html",  # the library page (WP-18); its browser test is site-library.yml
    "docs/site.css",
    "docs/site.js",
    "docs/logo.svg",  # the logo and tab icon (design step D2)
    # the share page (WP-25; tests/test_site_share.py)
    "docs/share.html",
    "docs/sharelink/share.js",
    "docs/sharelink/share.css",
}
WEBSITE_READ_PATTERNS = re.compile(
    r"^docs/(MANUAL(\.[a-z]+)?\.md|manual(\.[a-z]+)?\.html|PinglyMotion-Manual(\.[a-z]+)?\.pdf|"
    r"manual/.*|index\.[a-z]+\.html|about(\.[a-z]+)?\.html|site/.*|library_page/.*)$"
)
# tools/site/check_docs.py (run by tests/test_site_docs_current.py) reads the overview texts and lists
# the document folders (a new document is found when one of these changes): STATUS.md, the work packages, README.md, PRODUCT.md, ROADMAP.md, IDEAS.md,
# and next-beta.md. A change to one of them runs the website job
# (Python tests, no program build). The job files in docs/work/ stay text-only.
WEBSITE_READ_DOC_PATTERNS = re.compile(
    r"^(README\.md|docs/(STATUS|PRODUCT|ROADMAP|IDEAS)\.md|docs/(packages|testing)/[^/]+\.md)$"
)

# files the CodeQL Actions analysis reads
ACTIONS_PREFIXES = (
    ".github/workflows/",
    ".github/actions/",
)


def kind(path):
    """'text', 'website' or 'program' for one changed path."""
    if path in PROGRAM_READ_FILES or path.startswith(PROGRAM_READ_PREFIXES):
        return "program"
    if path in WEBSITE_READ_FILES or WEBSITE_READ_PATTERNS.search(path) or WEBSITE_READ_DOC_PATTERNS.search(path):
        return "website"
    if TEXT.search(path):
        return "text"
    if path in WEBSITE_FILES or path.startswith(WEBSITE_PREFIXES) or WEBSITE_TESTS.search(path):
        return "website"
    return "program"


def classify(paths):
    """The outputs as a dict of booleans for a list of changed paths."""
    kinds = {kind(p) for p in paths if p.strip()}
    return {
        "code": "program" in kinds,
        "analyze": bool(kinds - {"text"}),
        "site": "website" in kinds or any(p.strip().startswith(SITE_ALSO_PREFIXES) for p in paths),
        "python": any(p.strip().endswith(".py") for p in paths),
        "actions": any(p.strip().startswith(ACTIONS_PREFIXES) for p in paths),
    }


def main():
    paths = [line.strip() for line in sys.stdin if line.strip()]
    out = classify(paths)
    for key in ("code", "analyze", "site", "python", "actions"):
        print(f"{key}={'true' if out[key] else 'false'}")
    program = [p for p in paths if kind(p) == "program"]
    print("Program files: " + (", ".join(program) if program else "(none)"), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
