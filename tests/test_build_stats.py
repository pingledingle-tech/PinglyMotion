#!/usr/bin/env python3
"""Tests for tools/build_stats.py with canned API data (no network).
Run: python3 tests/test_build_stats.py"""

import os
import sys
import unittest
from datetime import datetime, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))

import build_stats as bs  # noqa: E402

NOW = datetime(2026, 11, 29, 12, 0, 0, tzinfo=timezone.utc)


def run(rid, conclusion, branch="main", created="2026-11-28T10:00:00Z", name="Build"):
    return {"id": rid, "name": name, "head_branch": branch, "conclusion": conclusion, "created_at": created}


def job(name, start_min, end_min, conclusion="success"):
    def t(m):
        return "2026-11-28T10:%02d:%02dZ" % (m // 1, int((m % 1) * 60))
    return {"name": name, "started_at": t(start_min), "completed_at": t(end_min), "conclusion": conclusion}


JOBS = {
    1: [job("linux", 0, 10), job("windows", 0, 20)],
    2: [job("linux", 0, 14), job("windows", 0, 30), job("skipped one", 0, 5, "skipped")],
    3: [job("linux", 0, 12), job("windows", 0, 25)],
    4: [job("linux", 0, 6, "failure"), job("windows", 0, 8, "cancelled")],
    5: [job("linux", 0, 3, "cancelled")],
}
RUNS = [
    run(1, "success"), run(2, "success", created="2026-11-27T10:00:00Z"), run(3, "success", created="2026-11-26T10:00:00Z"),
    run(4, "failure", branch="job/x"), run(5, "cancelled", created="2026-11-25T10:00:00Z"),
    run(6, "success", branch="job/y"),  # a branch run that succeeded is not on main
    run(7, "success", created="2026-11-01T10:00:00Z"),  # too old
    run(8, "failure", name="CodeQL"),  # another workflow
]
CACHE = {"active_caches_size_in_bytes": 4 * 1024 ** 3, "active_caches_count": 7}


def fake_get(path):
    if path == "actions/cache/usage":
        return CACHE
    rid = int(path.split("/")[2])
    return {"jobs": JOBS[rid]}


class Tests(unittest.TestCase):
    def test_median(self):
        self.assertEqual(bs.median([3, 1, 2]), 2)
        self.assertEqual(bs.median([4, 1, 2, 3]), 2.5)
        self.assertIsNone(bs.median([]))

    def test_job_minutes_skips_unfinished(self):
        self.assertEqual(bs.job_minutes(job("a", 0, 10)), 10)
        self.assertIsNone(bs.job_minutes(job("a", 0, 10, "skipped")))
        self.assertIsNone(bs.job_minutes({"started_at": None, "completed_at": None, "conclusion": None}))

    def test_pick_runs(self):
        good, wasted = bs.pick_runs(RUNS, NOW)
        self.assertEqual([r["id"] for r in good], [1, 2, 3])
        self.assertEqual([r["id"] for r in wasted], [4, 5])

    def test_numbers(self):
        n = bs.build_numbers(RUNS, fake_get, NOW)
        self.assertEqual(n["runs_read"], 3)
        self.assertEqual(n["median_minutes"], {"linux": 12, "windows": 25})
        self.assertEqual(n["wasted_runs"], 2)
        self.assertAlmostEqual(n["wasted_minutes"], 17)
        self.assertEqual(n["cache"], (4 * 1024 ** 3, 7))

    def test_unreadable_parts_do_not_stop_it(self):
        def get(path):
            raise OSError("no")
        n = bs.build_numbers(RUNS, get, NOW)
        self.assertEqual(n["median_minutes"], {})
        self.assertIsNone(n["cache"])
        self.assertEqual(n["wasted_minutes"], 0)

    def test_report_lines(self):
        text = "\n".join(bs.report_lines(bs.build_numbers(RUNS, fake_get, NOW)))
        self.assertIn("linux 12 min, windows 25 min", text)
        self.assertIn("4.0 GiB of 10 GiB used (40%), 7 caches", text)
        self.assertIn("17 min in 2 runs", text)

    def test_report_lines_without_data(self):
        text = "\n".join(bs.report_lines(bs.build_numbers([], lambda p: 1 / 0, NOW)))
        self.assertIn("no successful Build runs", text)
        self.assertIn("could not be read", text)


if __name__ == "__main__":
    unittest.main(verbosity=1)
