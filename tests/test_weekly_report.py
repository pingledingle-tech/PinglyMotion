#!/usr/bin/env python3
"""Tests for tools/weekly_report.py with canned API data (no network).
Run: python3 tests/test_weekly_report.py"""

import os
import sys
import unittest
from datetime import datetime, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))

import weekly_report as wr  # noqa: E402
import work  # noqa: E402

NOW = datetime(2026, 11, 24, 12, 0, 0, tzinfo=timezone.utc)

CLOSED = [
    {"number": 12, "title": "Newer fix", "merged_at": "2026-11-23T10:00:00Z"},
    {"number": 10, "title": "Old merge", "merged_at": "2026-11-10T10:00:00Z"},
    {"number": 11, "title": "Closed unmerged", "merged_at": None},
    {"number": 9, "title": "Edge", "merged_at": "2026-11-17T12:00:00Z"},
]
OPEN = [
    {"number": 20, "title": "Draft job", "created_at": "2026-11-24T09:00:00Z", "draft": True},
    {"number": 15, "title": "Old ready", "created_at": "2026-11-21T06:00:00Z", "draft": False},
]
RUNS = [
    {"name": "Build", "head_branch": "main", "conclusion": "success", "created_at": "2026-11-23T10:00:00Z", "run_attempt": 1},
    {"name": "Build", "head_branch": "main", "conclusion": "failure", "created_at": "2026-11-22T10:00:00Z", "run_attempt": 2},
    {"name": "Build", "head_branch": "main", "conclusion": "cancelled", "created_at": "2026-11-22T11:00:00Z", "run_attempt": 1},
    {"name": "Build", "head_branch": "job/x", "conclusion": "failure", "created_at": "2026-11-22T12:00:00Z", "run_attempt": 1},
    {"name": "Build", "head_branch": "main", "conclusion": "success", "created_at": "2026-11-01T10:00:00Z", "run_attempt": 1},
    {"name": "CodeQL", "head_branch": "main", "conclusion": "timed_out", "created_at": "2026-11-23T01:00:00Z"},
]


def job(branch, status, pr):
    return work.parse_job("Branch: %s\nStatus: %s\nPull request: %s\nFiles:\n- a\n" % (branch, status, pr))


class ReportTests(unittest.TestCase):
    def report(self, **over):
        args = dict(closed_pulls=CLOSED, open_pulls=OPEN, runs=RUNS,
                    issues={47: "Nothing to test right now", 74: "- a\n- b\n1. c\n\ntext"},
                    jobs=[job("job/a", "active", "#20"), job("job/b", "done", "#1")], now=NOW)
        args.update(over)
        return wr.build_report(**args)

    def test_merged_last_seven_days_only(self):
        merged = [p["number"] for p in wr.merged_this_week(CLOSED, NOW)]
        self.assertEqual(merged, [9, 12])
        text = self.report()
        self.assertIn("- #12 Newer fix", text)
        self.assertNotIn("Old merge", text)
        self.assertNotIn("Closed unmerged", text)

    def test_open_pulls_with_age(self):
        text = self.report()
        self.assertIn("- #15 Old ready (ready, open 3 d 6 h)", text)
        self.assertIn("- #20 Draft job (draft, open 3 h)", text)
        self.assertLess(text.index("#15"), text.index("#20"))

    def test_build_rate_ignores_other_branches_cancelled_and_old(self):
        total, ok, failed, reruns = wr.build_stats(RUNS, NOW)
        self.assertEqual((total, ok), (2, 1))
        self.assertIn("1 of 2 runs succeeded (50%)", self.report())

    def test_build_numbers_section(self):
        numbers = {"days": 7, "runs_read": 3, "median_minutes": {"linux": 12.0, "windows": 25.0},
                   "wasted_runs": 2, "wasted_minutes": 17.0, "cache": (4 * 1024 ** 3, 7)}
        text = self.report(numbers=numbers)
        self.assertIn("## Build time, cache and wasted minutes", text)
        self.assertIn("linux 12 min, windows 25 min", text)
        self.assertIn("4.0 GiB of 10 GiB used (40%), 7 caches", text)
        self.assertIn("17 min in 2 runs", text)
        self.assertIn("- Could not be read.", self.report())

    def test_failed_and_reruns(self):
        total, ok, failed, reruns = wr.build_stats(RUNS, NOW)
        self.assertEqual(failed, {"Build": 2, "CodeQL": 1})
        self.assertEqual(reruns, {"Build": 1})
        text = self.report()
        self.assertIn("Failed workflow runs: Build 2, CodeQL 1.", text)
        self.assertIn("needed a rerun: Build 1.", text)

    def test_no_runs(self):
        text = self.report(runs=[])
        self.assertIn("No finished Build runs on main this week.", text)
        self.assertIn("Failed workflow runs: none.", text)

    def test_list_sizes_and_unreadable(self):
        text = self.report(issues={47: "x", 74: None})
        self.assertIn("Issue 47 (Owner test list): 1 lines, 0 list entries, 1 characters.", text)
        self.assertIn("Issue 74 (Jobs list): could not be read.", text)
        self.assertIn("4 lines, 3 list entries", self.report())

    def test_active_jobs(self):
        text = self.report()
        self.assertIn("## Job files still active (1)", text)
        self.assertIn("- job/a (pull request #20)", text)
        active = text[text.index("## Job files still active"):text.index("## Done job files")]
        self.assertNotIn("job/b", active)
        self.assertIn("## Job files still active (0)", self.report(jobs=[]))

    def test_done_job_files_not_archived(self):
        text = self.report()
        self.assertIn("## Done job files not archived (1)", text)
        self.assertIn("- job/b (pull request #1)", text)
        self.assertIn("## Done job files not archived (0)\n\n- none", self.report(jobs=[]))

    def test_jobs_running_counts_recent_pulls(self):
        recent = [{"number": n, "title": "Job %d" % n, "created_at": "2026-11-20T00:00:00Z",
                   "updated_at": "2026-11-24T10:00:00Z"} for n in (31, 32)]
        old = {"number": 30, "title": "Parked draft", "created_at": "2026-11-01T00:00:00Z",
               "updated_at": "2026-11-20T10:00:00Z", "draft": True}
        text = self.report(open_pulls=recent + [old])
        self.assertIn("## Jobs running (2: open pull requests changed in the last 24 hours)", text)
        self.assertNotIn("- #30 Parked", text[text.index("## Jobs running"):text.index("## Branches")])

    def test_branches_section(self):
        repo = "o/r"
        branches = [{"name": n, "protected": n == "main", "commit": {"sha": "tip"}}
                    for n in ("main", "merged", "open", "lost")]
        merged = {"number": 5, "merged_at": "2026-11-24T00:00:00Z",
                  "head": {"ref": "merged", "sha": "tip", "repo": {"full_name": repo}}}
        open_prs = [{"head": {"ref": "open", "repo": {"full_name": repo}}}]
        text = self.report(branch_data=(branches, open_prs, {"merged": [merged], "lost": []}), repo=repo)
        self.assertIn("- 1 with an open pull request.", text)
        self.assertIn("deletes these on its next run (merged, nothing after): `merged`.", text)
        self.assertIn("  - `lost`: no pull request", text)
        self.assertIn("## Branches besides main\n\n- Could not be read.", self.report())

    def test_linden_definitions_section(self):
        # item 7 of the 6 Dec script checker list: the lines of tools/lsl_definitions_watch.py go in as they are
        text = self.report(definitions=["- Our copy is the newest commit (abc1234, 2026-12-01): nothing new from Linden."])
        self.assertIn("## Linden's LSL definitions (script checker)\n\n- Our copy is the newest commit (abc1234, 2026-12-01)", text)
        self.assertIn("## Linden's LSL definitions (script checker)\n\n- Not checked.", self.report())

    def test_empty_everything(self):
        text = wr.build_report([], [], [], {47: "", 74: ""}, [], NOW)
        self.assertIn("## Merged pull requests (0)", text)
        self.assertIn("## Open pull requests (0)", text)


class Paging(unittest.TestCase):
    def test_all_runs_reads_every_page_and_merge_keeps_each_run_once(self):
        pages = {1: [{"id": i} for i in range(100)], 2: [{"id": 100}, {"id": 5}]}
        asked = []

        def fake(path):
            asked.append(path)
            page = int(path.rsplit("page=", 1)[1])
            return {"workflow_runs": pages.get(page, [])}

        old = wr.gh_json
        wr.gh_json = fake
        try:
            runs = wr.all_runs("repos/o/r/actions/runs?status=failure")
        finally:
            wr.gh_json = old
        self.assertEqual(len(runs), 102)
        self.assertEqual(len(asked), 2)
        self.assertTrue(asked[0].endswith("status=failure&per_page=100&page=1"))
        self.assertEqual(len(wr.merge_runs(runs, [{"id": 1}, {"id": 200}])), 102)

if __name__ == "__main__":
    unittest.main()
