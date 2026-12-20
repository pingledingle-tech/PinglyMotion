#!/usr/bin/env python3
"""Tests for tools/gen_lsl_lintflags.py (lint list of 19 Dec 2026).

- src/scriptlab/lsl/lint_flags.inc is what the tool makes from the copy of Linden Lab's definitions;
- the reader finds pure, deprecated (with its replacement, in LSL spelling) and god-mode functions, leaves out
  private ones, and stops at the end of the functions section.
"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_lsl_lintflags as g  # noqa: E402

FAKE = """\
llsd-lsl-syntax-version: 2
constants:
  ATTACH_OLD:
    deprecated:
      use: ATTACH_NEW
    pure: true
functions:
  llPure:
    pure: true
    return: list
  llOld:
    deprecated:
      use: ll.Newer
      reason: slow
  llOldNoUse:
    deprecated: true
  llNotOld:
    deprecated: false
  llGod:
    god-mode: true
  llHidden:
    private: true
    pure: true
  llPlain:
    tooltip: nothing
events:
  touch:
    pure: true
"""


class GenLslLintflagsTest(unittest.TestCase):
    def test_inc_is_up_to_date(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_lsl_lintflags.py"), "--check"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_reader(self):
        with tempfile.NamedTemporaryFile("w", suffix=".yaml", delete=False, encoding="utf-8") as f:
            f.write(FAKE)
        try:
            self.assertEqual(g.read(f.name), {
                "llPure": {"pure": True, "god": False, "deprecated": None},
                "llOld": {"pure": False, "god": False, "deprecated": "llNewer"},
                "llOldNoUse": {"pure": False, "god": False, "deprecated": ""},
                "llGod": {"pure": False, "god": True, "deprecated": None},
            })
        finally:
            os.unlink(f.name)

    def test_known_values(self):
        found = g.read(g.DEFINITIONS)
        self.assertTrue(found["llListInsertList"]["pure"])
        self.assertEqual(found["llSetLinkPrimitiveParams"]["deprecated"], "llSetLinkPrimitiveParamsFast")
        self.assertTrue(found["llGodLikeRezObject"]["god"])
        self.assertNotIn("llOwnerSay", found)


if __name__ == "__main__":
    unittest.main()
