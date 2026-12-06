#!/usr/bin/env python3
"""Tests for the third-party routine (owner, 6 Dec 2026; docs/THIRD_PARTY.md): every pin is found, the same pin has
one value everywhere, the parts aqtinstall needs are installed only by hash, and the routine runs every night.
Run: python3 tests/test_third_party.py (no network)"""

import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import third_party_check as t  # noqa: E402


# every workflow that installs Qt (a new one must be added here)
QT_WORKFLOWS = ["build.yml", "release.yml", "latest.yml", "web.yml", "scriptlab-web.yml"]


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


class Pins(unittest.TestCase):
    def test_every_pin_is_found(self):
        for name, rel, value in t.pins():
            self.assertIsNotNone(value, "%s not found in %s" % (name, rel))

    def test_one_value_everywhere(self):
        self.assertEqual(t.mismatches(), [])

    def test_newest_stable_skips_test_versions(self):
        self.assertEqual(t.newest_stable(["v6.12.0", "v6.12.1", "v6.13.0-beta1", "6.9.10"]), "6.12.1")
        self.assertEqual(t.newest_stable(["5.0.10", "5.0.9"]), "5.0.10")
        self.assertIsNone(t.newest_stable(["main", "rc1"]))


class Aqtinstall(unittest.TestCase):
    """Old finding R5-08: every part aqtinstall needs comes only from the hashed file; aqtinstall itself comes
    from the hashed PyPI file (web builds) or from one pinned commit (desktop builds, Qt 6.12 layout)."""

    def blocks(self, rel):
        text = read(rel)
        body = "\n".join(l for l in text.split("\n") if not l.startswith("#"))
        return [b for b in re.split(r"\n(?=[a-z0-9-]+==)", body.strip()) if b]

    def test_every_line_has_a_hash(self):
        for rel in ("tools/ci/aqt-requirements.txt", "tools/ci/aqt-web-requirements.txt"):
            blocks = self.blocks(rel)
            self.assertTrue(blocks, rel)
            for block in blocks:
                self.assertIn("--hash=sha256:", block, block.split("\n")[0])
        deps = re.findall(r"^([a-z0-9-]+)==", read("tools/ci/aqt-requirements.txt"), re.M)
        self.assertIn("py7zr", deps)
        self.assertNotIn("aqtinstall", deps)
        self.assertIn("aqtinstall==", read("tools/ci/aqt-web-requirements.txt"))

    def test_zstd_backport_only_before_python_314(self):
        # Python 3.14 has zstd built in, and the backport has no files for it (the web runners use 3.14)
        self.assertRegex(read("tools/ci/aqt-requirements.txt"), r'(?m)^backports-zstd==[0-9.]+ ; python_version < "3\.14" \\$')

    def test_workflows_install_only_by_hash(self):
        for name in QT_WORKFLOWS:
            text = read(".github/workflows/" + name)
            self.assertNotIn('pip install --quiet "aqtinstall', text, name)
            self.assertNotIn("aqtversion:", text, name)
            uses = text.count("jurplel/install-qt-action@")
            if uses:
                self.assertEqual(text.count("setup-python: false"), uses, name)
                # the action's own Python set-up is off, so a pinned actions/setup-python comes first
                self.assertEqual(text.count("uses: actions/setup-python@"), uses, name)
                self.assertEqual(text.count("--require-hashes --no-deps -r tools/ci/aqt-requirements.txt\n"), uses, name)
                self.assertEqual(len(re.findall(r"aqtsource: 'git\+https://github\.com/miurahr/aqtinstall\.git@[0-9a-f]{40}'", text)), uses, name)
            else:
                self.assertNotIn("aqtsource:", text, name)
            if "aqt install-qt" in text:
                self.assertIn("--require-hashes --no-deps -r tools/ci/aqt-requirements.txt -r tools/ci/aqt-web-requirements.txt", text, name)

    def test_the_action_asks_for_the_installed_py7zr(self):
        py7zr = re.search(r"^py7zr==([0-9.]+)", read("tools/ci/aqt-requirements.txt"), re.M).group(1)
        for name in ("build.yml", "release.yml", "latest.yml"):
            wf = read(".github/workflows/" + name)
            self.assertEqual(set(re.findall(r"py7zrversion: '==([0-9.]+)'", wf)), {py7zr}, name)


class Routine(unittest.TestCase):
    def test_dependabot_covers_actions_and_python(self):
        text = read(".github/dependabot.yml")
        self.assertIn("package-ecosystem: github-actions", text)
        self.assertIn("package-ecosystem: pip", text)
        self.assertIn("/tools/ci", text)
        self.assertIn("/tools/blender", text)

    def test_the_nightly_report_runs_the_check(self):
        self.assertIn("python3 tools/third_party_check.py", read(".github/workflows/weekly-report.yml"))



if __name__ == "__main__":
    unittest.main()
