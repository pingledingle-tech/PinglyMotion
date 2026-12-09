#!/usr/bin/env python3
"""Tests for tools/gen_lsl_constants.py (code review of 8 Dec 2026, point D).

- src/scriptlab/lsl/lsl_constants.h is what the tool makes from the copy of Linden Lab's definitions (so a new
  copy of the definitions that changes a value changes the C++ code too);
- the reader takes only integer constants of the constants section, reads hex and negative values, turns values
  of 2^31 and more into signed 32-bit numbers and leaves out TRUE and FALSE;
- the sandbox code uses the generated names for the numbers the code review found written out by hand.
"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_lsl_constants as g  # noqa: E402

FAKE = """\
llsd-lsl-syntax-version: 2
constants:
  ALPHA:
    tooltip: hex
    type: integer
    value: '0x20'
  BETA:
    type: integer
    value: -5
  BIG:
    type: integer
    value: '0xFFFFFFFF'
  NAME:
    type: string
    value: x
  'TRUE':
    type: integer
    value: 1
  TRUE:
    type: integer
    value: 1
functions:
  llGamma:
    type: integer
    value: 3
"""


class GenLslConstantsTest(unittest.TestCase):
    def test_header_is_up_to_date(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_lsl_constants.py"), "--check"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_reader(self):
        with tempfile.NamedTemporaryFile("w", suffix=".yaml", delete=False, encoding="utf-8") as f:
            f.write(FAKE)
        try:
            self.assertEqual(g.read(f.name), {"ALPHA": 32, "BETA": -5, "BIG": -1})
        finally:
            os.unlink(f.name)

    def test_known_values(self):
        c = g.read(g.DEFINITIONS)
        self.assertEqual(c["FILTER_INCLUDE"], 1)
        self.assertEqual(c["ATTACH_HUD_CENTER_2"], 31)
        self.assertEqual(c["TRANSFER_BAD_ROOT"], -5)
        self.assertEqual(c["DAMAGEABLE"], 0x20)
        self.assertNotIn("TRUE", c)

    def test_review_numbers_use_names(self):
        with open(os.path.join(ROOT, "src", "scriptlab", "lsl", "builtins_gap.cpp"), encoding="utf-8") as f:
            gap = f.read()
        for name in ("lc::FILTER_INCLUDE", "lc::FILTER_FLAGS", "lc::FILTER_FLAG_HUDS", "lc::ATTACH_ANY_HUD",
                     "lc::TRANSFER_DEST", "lc::TRANSFER_BAD_ROOT", "lc::TRANSFER_NO_ITEMS", "lc::DEREZ_TO_INVENTORY"):
            self.assertIn(name, gap)


if __name__ == "__main__":
    unittest.main()
