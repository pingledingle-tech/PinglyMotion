#!/usr/bin/env python3
"""Tests for the third-party routine (owner, 6 Dec 2026; docs/THIRD_PARTY.md): every pin is found, the same pin has
one value everywhere, aqtinstall is installed only by hash, and the routine runs every night.
Run: python3 tests/test_third_party.py (no network)"""

import glob
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import third_party_check as t  # noqa: E402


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
    """Old finding R5-08: aqtinstall and every part it needs come only from the hashed file."""

    def test_every_line_has_a_hash(self):
        text = read("tools/ci/aqt-requirements.txt")
        names = re.findall(r"^([a-z0-9-]+)==", text, re.M)
        self.assertIn("aqtinstall", names)
        self.assertIn("py7zr", names)
        for block in re.split(r"\n(?=[a-z0-9-]+==)", text.split("\n", 3)[3]):
            self.assertIn("--hash=sha256:", block, block.split("\n")[0])

    def test_workflows_install_only_by_hash(self):
        for path in glob.glob(os.path.join(ROOT, ".github", "workflows", "*.yml")):
            text = open(path, encoding="utf-8").read()
            name = os.path.basename(path)
            self.assertNotIn("aqtsource:", text, name)
            self.assertNotIn('pip install --quiet "aqtinstall', text, name)
            uses = text.count("jurplel/install-qt-action@")
            if uses:
                self.assertEqual(text.count("setup-python: false"), uses, name)
                self.assertEqual(text.count("-r tools/ci/aqt-requirements.txt"), uses, name)
            if "aqt install-qt" in text:
                self.assertIn("--require-hashes --no-deps -r tools/ci/aqt-requirements.txt", text, name)

    def test_the_action_asks_for_the_installed_versions(self):
        text = read("tools/ci/aqt-requirements.txt")
        aqt = re.search(r"^aqtinstall==([0-9.]+)", text, re.M).group(1)
        py7zr = re.search(r"^py7zr==([0-9.]+)", text, re.M).group(1)
        for name in ("build.yml", "release.yml", "latest.yml"):
            wf = read(".github/workflows/" + name)
            self.assertEqual(set(re.findall(r"aqtversion: '==([0-9.]+)'", wf)), {aqt}, name)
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

    def test_the_routine_is_written_down(self):
        text = read("docs/THIRD_PARTY.md")
        for name, rel, _ in t.pins():
            self.assertIn(rel, text, name)


if __name__ == "__main__":
    unittest.main()
