#!/usr/bin/env python3
"""Tests for tools/lsl_definitions_watch.py (item 7 of the 6 Dec script checker list) with small made-up
definition files and a fake GitHub (no network). Run: python3 tests/test_lsl_definitions_watch.py"""

import json
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))

import lsl_definitions_watch as watch  # noqa: E402

OLD = """constants:
  ACTIVE:
    type: integer
    value: '0x2'
  OLD_FLAG:
    type: integer
    value: 7
events:
  state_entry:
    arguments: []
  touch_start:
    arguments:
    - num_detected:
        type: integer
functions:
  llSay:
    arguments:
    - channel:
        type: integer
    - text:
        type: string
    return: void
  llSetPos:
    arguments:
    - pos:
        type: vector
    return: void
    sleep: 0.2
  llOldThing:
    arguments: []
    return: integer
"""

NEW = """constants:
  ACTIVE:
    type: integer
    value: '0x4'
  NEW_FLAG:
    type: integer
    value: 9
events:
  state_entry:
    arguments: []
  touch_start:
    arguments:
    - num_detected:
        type: integer
  game_control:
    arguments:
    - id:
        type: key
functions:
  llSay:
    arguments:
    - channel:
        type: integer
    - text:
        type: string
    return: integer
    deprecated: true
  llSetPos:
    arguments:
    - pos:
        type: vector
    return: void
    sleep: 0.2
    mono-sleep: 0.0
  llZzNewFunction:
    arguments:
    - text:
        type: string
    return: string
"""


class Compare(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.old = os.path.join(self.folder, "old.yaml")
        self.new = os.path.join(self.folder, "new.yaml")
        with open(self.old, "w", encoding="utf-8") as f:
            f.write(OLD)
        with open(self.new, "w", encoding="utf-8") as f:
            f.write(NEW)

    def test_every_kind_of_change(self):
        d = watch.compare(self.old, self.new)
        self.assertEqual(d["functions_added"], ["llZzNewFunction"])
        self.assertEqual(d["functions_removed"], ["llOldThing"])
        self.assertEqual(d["functions_changed"], ["llSay: void(integer, string) -> integer(integer, string)"])
        self.assertEqual(d["functions_flagged"], ["llSay: now deprecated"])
        self.assertEqual(d["delays_changed"], ["llSetPos: 0.2 s -> 0 s"])
        self.assertEqual(d["events_added"], ["game_control"])
        self.assertEqual(d["events_removed"], [])
        self.assertEqual(d["constants_added"], ["NEW_FLAG"])
        self.assertEqual(d["constants_removed"], ["OLD_FLAG"])
        self.assertEqual(d["constants_changed"], ["ACTIVE: integer 0x2 -> integer 0x4"])
        # the made-up function is not in the sandbox's table
        self.assertEqual(d["not_run"], ["llZzNewFunction"])
        self.assertTrue(watch.any_change(d))
        lines = watch.diff_lines(d)
        self.assertIn("- New functions (1): llZzNewFunction.", lines)
        self.assertIn("- Forced delays that changed (1): llSetPos: 0.2 s -> 0 s.", lines)
        self.assertIn("- New functions the sandbox does not run yet (1): llZzNewFunction.", lines)

    def test_same_file_has_no_change(self):
        d = watch.compare(self.old, self.old)
        self.assertFalse(watch.any_change(d))
        self.assertEqual(watch.diff_lines(d), [])

    def test_our_copy_against_itself(self):
        d = watch.compare(watch.COPY, watch.COPY)
        self.assertFalse(watch.any_change(d))

    def test_long_lists_are_cut(self):
        names = ["llF%02d" % i for i in range(30)]
        line = watch.diff_lines({"functions_added": names})[0]
        self.assertTrue(line.endswith("llF24 and 5 more."), line)
        self.assertNotIn("and 5 more", watch.diff_lines({"functions_added": names}, cut=False)[0])

    def test_command_line_compares_two_files(self):
        self.assertEqual(watch.main(["--old", self.old, "--new", self.old]), 0)


class Report(unittest.TestCase):
    """report() with a fake GitHub: the same commit, a newer one with changes, a newer one without, no network."""

    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.copy = os.path.join(self.folder, "lsl_definitions.yaml")
        self.readme = os.path.join(self.folder, "README.md")
        with open(self.copy, "w", encoding="utf-8") as f:
            f.write(OLD)
        with open(self.readme, "w", encoding="utf-8") as f:
            f.write("Source: commit `%s` (1 November 2026).\n" % ("a" * 40))
        self.saved = (watch.COPY, watch.COPY_README)
        watch.COPY, watch.COPY_README = self.copy, self.readme

    def tearDown(self):
        watch.COPY, watch.COPY_README = self.saved

    @staticmethod
    def github(sha, text):
        def get(path, raw=False):
            if path.startswith("repos/secondlife/lsl-definitions/commits/"):
                return json.dumps({"sha": sha, "commit": {"committer": {"date": "2026-12-01T10:00:00Z"}}}).encode()
            if path == "repos/secondlife/lsl-definitions/contents/lsl_definitions.yaml?ref=" + sha and raw:
                return text.encode()
            raise AssertionError("unexpected request " + path)
        return get

    def test_pinned_commit(self):
        self.assertEqual(watch.pinned_commit(), "a" * 40)
        self.assertRegex(watch.pinned_commit(self.saved[1]), r"^[0-9a-f]{40}$")

    def test_up_to_date(self):
        lines = watch.report(self.github("a" * 40, OLD))
        self.assertEqual(lines, ["- Our copy is the newest commit (aaaaaaa, 2026-12-01): nothing new from Linden."])

    def test_newer_with_changes(self):
        lines = watch.report(self.github("b" * 40, NEW))
        self.assertTrue(lines[0].startswith("- Linden has a newer commit (bbbbbbb, 2026-12-01) than our copy (aaaaaaa)."), lines[0])
        self.assertIn("  - New functions (1): llZzNewFunction.", lines)

    def test_newer_without_lsl_changes(self):
        lines = watch.report(self.github("c" * 40, OLD))
        self.assertEqual(len(lines), 1)
        self.assertIn("Its LSL definitions are the same as ours", lines[0])

    def test_fetch_keeps_the_newer_file(self):
        target = os.path.join(self.folder, "fetched")
        watch.report(self.github("b" * 40, NEW), fetch_dir=target)
        with open(os.path.join(target, "lsl_definitions.yaml"), encoding="utf-8") as f:
            self.assertEqual(f.read(), NEW)

    def test_no_network_is_a_line_not_a_crash(self):
        def broken(path, raw=False):
            raise OSError("no network")
        self.assertEqual(watch.report(broken), ["- Could not ask GitHub for the newest lsl-definitions commit (OSError)."])


if __name__ == "__main__":
    unittest.main()
