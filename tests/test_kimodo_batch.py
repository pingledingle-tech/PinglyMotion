#!/usr/bin/env python3
"""Tests of tools/kimodo/kimodo_batch.py that need no graphics card and no
Kimodo: reading the list, file names, sentence clean-up, lengths, and that a
run with --dry-run skips files that already exist.
Run: python3 tests/test_kimodo_batch.py"""

import contextlib
import io
import os
import sys
import tempfile
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(ROOT, "tools", "kimodo"))
sys.dont_write_bytecode = True

import kimodo_batch as kb  # noqa: E402


class ParseTests(unittest.TestCase):
    def test_sentence_and_seconds(self):
        self.assertEqual(kb.parse_line("A person waves with the right hand.|4"),
                         ("a_person_waves_with_the_right_hand", "A person waves with the right hand.", 4.0))

    def test_name_field(self):
        self.assertEqual(kb.parse_line("wave right|Waves|3"), ("wave_right", "Waves.", 3.0))

    def test_default_and_limits(self):
        self.assertEqual(kb.parse_line("Jumps")[2], kb.DEFAULT_SECONDS)
        self.assertEqual(kb.parse_line("Jumps|30")[2], kb.MAX_SECONDS)
        self.assertEqual(kb.parse_line("Jumps|0.2")[2], kb.MIN_SECONDS)

    def test_skips_and_errors(self):
        self.assertIsNone(kb.parse_line("   "))
        self.assertIsNone(kb.parse_line("# comment"))
        with self.assertRaises(ValueError):
            kb.parse_line("a|b|3|4")
        with self.assertRaises(ValueError):
            kb.parse_line("a|b|three")
        with self.assertRaises(ValueError):
            kb.parse_line(" . |3")

    def test_inner_full_stops_become_commas(self):
        # Kimodo's own command line splits at full stops; one line is one motion
        self.assertEqual(kb.clean_sentence("Walks. Then sits"), "Walks, Then sits.")

    def test_safe_name(self):
        self.assertEqual(kb.safe_name("Héllo, wörld!/../x"), "h_llo_w_rld_x")
        self.assertEqual(kb.safe_name("???"), "motion")
        self.assertLessEqual(len(kb.safe_name("a" * 200)), 50)

    def test_output_paths(self):
        self.assertEqual(kb.output_paths("out", 7, "wave", 1), [os.path.join("out", "0007_wave.bvh")])
        self.assertEqual(kb.output_paths("out", 7, "wave", 2),
                         [os.path.join("out", "0007_wave_00.bvh"), os.path.join("out", "0007_wave_01.bvh")])


class DryRunTests(unittest.TestCase):
    def test_numbers_stable_and_existing_skipped(self):
        with tempfile.TemporaryDirectory() as tmp:
            lst = os.path.join(tmp, "list.txt")
            with open(lst, "w", encoding="utf-8") as f:
                f.write("# my list\nWaves.|4\n\nbad|line|x|y\nSits down.|6\n")
            out = os.path.join(tmp, "ut")
            os.makedirs(out)
            open(os.path.join(out, "0001_waves.bvh"), "w").close()
            items = kb.read_list(lst)
            self.assertEqual([(n, name) for n, name, _, _ in items], [(1, "waves"), (2, "sits_down")])
            buf = io.StringIO()
            with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(kb.main([lst, "--out", out, "--dry-run"]), 0)
            self.assertIn("2 motions in the list, 1 already made, 1 to make.", buf.getvalue())
            self.assertIn("0002_sits_down", buf.getvalue())


if __name__ == "__main__":
    unittest.main()
