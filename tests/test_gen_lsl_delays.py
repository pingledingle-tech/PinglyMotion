#!/usr/bin/env python3
"""Tests for tools/gen_lsl_delays.py (job 3 of the 6 Dec script checker list).

- src/scriptlab/lsl/forced_delays.inc is what the tool makes from the copy of Linden Lab's definitions
  (so a new copy of the definitions needs a new run of the tool);
- the reader takes mono-sleep over sleep, leaves out 0, god-mode and private functions, and stops at the
  end of the functions section.
"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_lsl_delays as g  # noqa: E402

FAKE = """\
llsd-lsl-syntax-version: 2
constants:
  llNotAFunction:
    sleep: 9.0
functions:
  llAlpha:
    arguments: []
    sleep: 2.0
  llBeta:
    sleep: 1.0
    mono-sleep: 0.0
  llGamma:
    sleep: 0.0
    mono-sleep: 0.2
  llGod:
    god-mode: true
    sleep: 5.0
  llPrivate:
    private: true
    sleep: 5.0
  llNone:
    tooltip: no delay
events:
  touch:
    sleep: 7.0
"""


class GenLslDelaysTest(unittest.TestCase):
    def test_inc_is_up_to_date(self):
        r = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "gen_lsl_delays.py"), "--check"],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)

    def test_reader(self):
        with tempfile.NamedTemporaryFile("w", suffix=".yaml", delete=False, encoding="utf-8") as f:
            f.write(FAKE)
        try:
            self.assertEqual(g.read(f.name), {"llAlpha": 2.0, "llGamma": 0.2})
        finally:
            os.unlink(f.name)

    def test_known_values(self):
        delays = g.read(g.DEFINITIONS)
        # the wiki's best-known delays, and llTextBox, which sleeps only in the old runtime
        self.assertEqual(delays.get("llInstantMessage"), 2.0)
        self.assertEqual(delays.get("llGiveInventoryList"), 3.0)
        self.assertEqual(delays.get("llDialog"), 1.0)
        self.assertEqual(delays.get("llEmail"), 20.0)
        self.assertNotIn("llTextBox", delays)
        self.assertNotIn("llSleep", delays)


if __name__ == "__main__":
    unittest.main()
