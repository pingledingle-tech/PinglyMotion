#!/usr/bin/env python3
"""Tests for tools/work.py (the work board). Run: python3 tests/test_work.py"""

import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools"))

import work  # noqa: E402

REPO_FILES = [
    "src/foo.cpp",
    "src/foo.h",
    "src/bar.cpp",
    "src/sub/deep.cpp",
    "docs/PRODUCT.md",
    "CMakeLists.txt",
]


def job(branch, files, status="active"):
    text = "Branch: %s\nStatus: %s\nPull request: #1\nFiles:\n%s\n\n## What\nText.\n" % (
        branch, status, "\n".join("- " + f for f in files))
    return work.parse_job(text)


class ParseTests(unittest.TestCase):
    def test_reads_header(self):
        j = work.parse_job(
            "Branch: feat/x\nStatus: Active\nPull request: #7\nFiles:\n- src/a.*\n- `docs/b.md`\n\n"
            "## What\n- not a file\n")
        self.assertEqual(j.branch, "feat/x")
        self.assertTrue(j.active)
        self.assertEqual(j.pull_request, "#7")
        self.assertEqual(j.files, ["src/a.*", "docs/b.md"])
        self.assertEqual(j.problems, [])

    def test_text_after_what_is_ignored(self):
        j = work.parse_job("Branch: a\nStatus: done\nFiles:\n- x\n## What\nStatus: active\n- y\n")
        self.assertEqual(j.status, "done")
        self.assertEqual(j.files, ["x"])

    def test_problems(self):
        self.assertTrue(work.parse_job("Status: active\nFiles:\n- x\n").problems)
        self.assertTrue(work.parse_job("Branch: a\nStatus: maybe\n").problems)
        self.assertTrue(work.parse_job("Branch: a\nStatus: done\nFiles: src/x\n").problems)
        self.assertTrue(work.parse_job("Branch: a\nBranch: b\nStatus: done\n").problems)

    def test_file_name(self):
        self.assertEqual(work.job_file_name("feat/camera-keys"), "feat-camera-keys.md")


class PatternTests(unittest.TestCase):
    def test_star_stays_in_directory(self):
        self.assertTrue(work.matches("src/foo.*", "src/foo.cpp"))
        self.assertFalse(work.matches("src/*", "src/sub/deep.cpp"))
        self.assertTrue(work.matches("src/**", "src/sub/deep.cpp"))
        self.assertTrue(work.matches("src/", "src/sub/deep.cpp"))
        self.assertTrue(work.matches("**/deep.cpp", "src/sub/deep.cpp"))
        self.assertFalse(work.matches("src/foo.c", "src/foo.cpp"))

    def test_overlap(self):
        o = work.overlap
        self.assertEqual(o("src/foo.*", "src/foo.cpp", REPO_FILES), "src/foo.cpp")
        self.assertIsNotNone(o("src/*.cpp", "src/foo.*", REPO_FILES))
        self.assertIsNotNone(o("src/", "src/sub/deep.cpp", REPO_FILES))
        self.assertIsNone(o("src/foo.*", "src/bar.*", REPO_FILES))
        self.assertIsNone(o("docs/A.md", "docs/B.md", REPO_FILES))

    def test_overlap_with_new_files(self):
        self.assertEqual(work.overlap("src/new.cpp", "src/new.*", REPO_FILES), "src/new.cpp")
        self.assertEqual(work.overlap("src/new.*", "src/new.*", REPO_FILES), "src/new.*")
        self.assertIsNone(work.overlap("src/new.cpp", "src/old.*", REPO_FILES))


class OverlapTests(unittest.TestCase):
    def test_only_active_jobs_clash(self):
        a = job("a", ["src/foo.*"])
        b = job("b", ["src/foo.cpp"])
        c = job("c", ["src/foo.cpp"], status="done")
        found = work.all_overlaps([a, b, c], REPO_FILES)
        self.assertEqual(len(found), 1)
        self.assertEqual((found[0][0].branch, found[0][1].branch), ("a", "b"))

    def test_no_clash(self):
        self.assertEqual(work.all_overlaps([job("a", ["src/foo.*"]), job("b", ["src/bar.*"])], REPO_FILES), [])

    def test_mine_filter(self):
        a, b, c = job("a", ["src/foo.*"]), job("b", ["src/foo.h"]), job("c", ["src/bar.*"])
        d = job("d", ["src/bar.cpp"])
        self.assertEqual(len(work.all_overlaps([a, b, c, d], REPO_FILES)), 2)
        self.assertEqual(len(work.all_overlaps([a, b, c, d], REPO_FILES, mine="a")), 1)
        self.assertEqual(work.all_overlaps([a, b, c, d], REPO_FILES, mine="zzz"), [])

    def test_unlisted_changes(self):
        j = job("feat/x", ["src/foo.*"])
        changed = ["src/foo.cpp", "src/bar.cpp", "docs/work/feat-x.md"]
        self.assertEqual(work.unlisted_changes(j, changed), ["src/bar.cpp"])

    def test_archived_job_files_need_no_listing(self):
        j = job("feat/x", ["src/foo.*"])
        changed = ["docs/work/archive/feat-old.md", "docs/work/feat-other.md", "src/foo.h"]
        self.assertEqual(work.unlisted_changes(j, changed), ["docs/work/feat-other.md"])


class LocalFilesTests(unittest.TestCase):
    def test_reads_directory_and_checks_names(self):
        with tempfile.TemporaryDirectory() as root:
            directory = os.path.join(root, work.WORK_DIR)
            os.makedirs(directory)
            files = {
                "feat-x.md": "Branch: feat/x\nStatus: active\nFiles:\n- src/x.*\n",
                "wrong-name.md": "Branch: feat/y\nStatus: done\nFiles:\n",
                "README.md": "Branch: ignored\n",
                "HISTORY.md": "Branch: ignored\n",
            }
            for name, text in files.items():
                with open(os.path.join(directory, name), "w", encoding="utf-8") as handle:
                    handle.write(text)
            jobs = work.local_jobs(root)
            self.assertEqual(sorted(j.branch for j in jobs), ["feat/x", "feat/y"])
            bad = [j for j in jobs if j.branch == "feat/y"][0]
            self.assertTrue(any("does not match" in p for p in bad.problems))
            good = [j for j in jobs if j.branch == "feat/x"][0]
            self.assertEqual(good.problems, [])


BODY_74 = """Intro text, pull request 130 is mentioned outside the queue.

## Roadmap confirmed by the project owner

1. Something (pull request 131).

## Queue

1. Panels P6 (issue 14), pull request 156 is open.
2. Install steps (part of issue 7, pull request 163): merged already.
3. Closed idea (#170).
4. Timeline (issue 17 and a#5).

## Waiting for the owner

- Test of pull request 171.
"""


def done_job(branch, pr, status="done"):
    return work.parse_job("Branch: %s\nStatus: %s\nPull request: %s\nFiles:\n- x\n\n## What\nText.\n" % (branch, status, pr))


class ListDriftTests(unittest.TestCase):
    def test_pull_refs(self):
        self.assertEqual(work.pull_refs("pull requests 130, 134 and 157; pull request #9, issue 5, #7"),
                         [130, 134, 157, 9, 7])
        self.assertEqual(work.pull_refs("issue 17 and a#5 and &#7"), [])

    def test_section(self):
        queue = work.list_section(BODY_74, "Queue")
        self.assertIn("Panels P6", queue)
        self.assertNotIn("pull request 171", queue)
        self.assertEqual(work.list_section(BODY_74, "Nothing here"), "")
        self.assertEqual(work.list_section("## Queued, not started\n- A (pull request 5)\n", "Queue"), "")

    def test_what_sentence(self):
        text = "Branch: a\nStatus: done\n\n## What\n\nFirst one. Second\none.\n\n## More\nOther.\n"
        self.assertEqual(work.what_sentence(text), "First one.")
        self.assertEqual(work.what_sentence("Branch: a\n"), "")

    def test_check_lists_exact_findings(self):
        states = {130: "merged", 131: "merged", 156: "open", 163: "merged", 170: "closed", 171: "merged"}
        self.assertEqual(work.check_lists(BODY_74, states), [
            "pull request 163 is merged but still named in the queue in #74",
            "pull request 170 is closed but still named in the queue in #74",
        ])

    def test_check_lists_clean(self):
        body = "## Queue\n\n1. A (issue 5)\n2. B (pull request 6)\n\n## Waiting for the owner\n\nNothing waiting.\n"
        self.assertEqual(work.check_lists(body, {6: "open"}), [])

    def test_check_lists_empty_queue(self):
        body = "## Queue\n\nNo queue approved yet.\n\n## Waiting for the owner\n\nNothing waiting.\n"
        self.assertEqual(work.check_lists(body, {}), [])

    def test_check_lists_missing_queue(self):
        body = "## Active jobs\n\n- A (pull request 5)\n"
        self.assertEqual(work.check_lists(body, {5: "merged"}), ["#74 has no '## Queue' section"])


class ArchiveTests(unittest.TestCase):
    def named(self, branch, pr, status="done"):
        j = done_job(branch, pr, status)
        j.source = "local " + work.job_file_name(branch)
        return j

    def test_archive_name_keeps_old_files(self):
        import tempfile
        jobs = [self.named("a/taken", "#7"), self.named("a/free", "#8")]
        with tempfile.TemporaryDirectory() as d:
            open(os.path.join(d, "a-taken.md"), "w").close()
            self.assertEqual(work.archive_name("a-taken.md", d, jobs), "a-taken-pr7.md")
            self.assertEqual(work.archive_name("a-free.md", d, jobs), "a-free.md")

    def test_pull_for_branch_prefers_the_newest_merged(self):
        merged = lambda n: {"number": n, "merged_at": "2026-12-08T08:00:00Z"}
        other = lambda n: {"number": n, "merged_at": None}
        self.assertEqual(work.pull_for_branch([merged(3), other(9), merged(5)]), 5)
        self.assertEqual(work.pull_for_branch([other(4), other(7)]), 7)
        self.assertIsNone(work.pull_for_branch([]))

    def test_archive_plan(self):
        jobs = [self.named("a/merged", "#1"), self.named("a/open", "#2"), self.named("a/closed", "#3"),
                self.named("a/pending", "pending"), self.named("a/unknown", "#99"),
                self.named("a/active", "#1", "active"), self.named("a/empty", "")]
        moves, skipped = work.archive_plan(jobs, {1: "merged", 2: "open", 3: "closed"})
        self.assertEqual(moves, ["a-merged.md"])
        self.assertEqual(dict(skipped), {
            "a-open.md": "pull request 2 is open",
            "a-closed.md": "pull request 3 is closed",
            "a-pending.md": "no pull request number (pending)",
            "a-unknown.md": "pull request 99 not found on GitHub",
            "a-empty.md": "no pull request number (empty)",
        })



class StatusTests(unittest.TestCase):
    NOW = work.datetime(2026, 11, 25, 12, 0, 0, tzinfo=work.timezone.utc)

    def run_(self, name, status, conclusion=None, start="2026-11-25T11:50:00Z", end=None):
        return {"name": name, "status": status, "conclusion": conclusion, "started_at": start, "completed_at": end}

    def test_pull_lines_show_checks_with_minutes(self):
        pull = {"number": 7, "title": "A title", "draft": False, "head": {"ref": "job/x"}, "mergeable_state": "clean"}
        runs = [self.run_("linux", "completed", "success", end="2026-11-25T11:59:00Z"),
                self.run_("windows", "in_progress"),
                self.run_("privacy", "completed", "failure", end="2026-11-25T11:51:00Z")]
        lines = work.format_pull(pull, runs, 12, "## Report\nBody", self.NOW)
        self.assertIn("#7 A title | ready | job/x | push 12 min ago | merge: no conflict", lines[0])
        self.assertIn("linux passed 9 min", lines[1])
        self.assertIn("windows running 10 min", lines[1])
        self.assertIn("privacy failed 1 min", lines[1])
        self.assertIn("asan-ubsan not started", lines[1])
        self.assertEqual(lines[2], "  latest comment: Report")

    def test_stopped_push_is_marked(self):
        pull = {"number": 7, "draft": True, "head": {"ref": "b"}}
        self.assertIn("(stopped?)", work.format_pull(pull, [], 90, None, self.NOW)[0])
        self.assertIn("draft", work.format_pull(pull, [], 90, None, self.NOW)[0])

    def test_queue_lines_are_numbered_and_cut(self):
        body = "Intro\n\n## Queue\n\n1. " + "x" * 200 + "\nnot numbered\n2. Two\n\n## Parked\n\n3. Not queue\n"
        lines = work.queue_lines(body)
        self.assertEqual(len(lines), 2)
        self.assertEqual(len(lines[0]), work.LINE_CHARS)
        self.assertEqual(lines[1], "2. Two")

    def test_test_lines_skip_intro_and_steps(self):
        body = "Intro text.\n\nOptional: test A, one. 2 steps:\n1. step\n2. step\n\nOptional: test B.\n\n---\n"
        self.assertEqual(work.test_lines(body), ["Optional: test A, one. 2 steps:", "Optional: test B."])

    def test_build_lines(self):
        runs = [{"run_number": 5, "status": "completed", "conclusion": "failure", "created_at": "2026-11-25T09:00:00Z"}]
        self.assertEqual(work.format_builds(runs), ["  Build #5 failed, 2026-11-25 09:00:00 UTC"])
        self.assertEqual(work.format_builds([]), ["  none found"])


class RenderStatusTests(unittest.TestCase):
    def test_parse_package_and_render(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = os.path.join(tmp, "WP-01-demo.md")
            with open(p, "w", encoding="utf-8") as handle:
                handle.write(
                    "ID: WP-01\nTitle: Demo Pkg\nStatus: waiting\nOwner-approved: no\nPriority: 1\nReason: Needs input\n\n"
                    "- [x] Done task\n- [ ] Open task\n"
                )
            pkgs = work.load_packages(tmp)
            self.assertEqual(len(pkgs), 1)
            self.assertEqual(pkgs[0]["done"], 1)
            self.assertEqual(pkgs[0]["todo"], 1)
            md = work.render_status(pkgs, open_pulls=[], open_tests=3)
            self.assertIn("- **WP-01** [Demo Pkg](packages/WP-01-demo.md) · waiting · approved: no · 1 / 2 · Needs input\n\n", md)
            self.assertNotIn("open item(s)", md)

    def test_reason_links_work_from_status(self):
        # a Reason line is written in docs/packages/; in docs/STATUS.md its links must still work
        reason = ("Idea in [PARKED.md](PARKED.md) and [IDEAS.md](../IDEAS.md#video), "
                  "[site](https://example.org/a) and [here](#top)")
        self.assertEqual(work.package_links(reason),
                         "Idea in [PARKED.md](packages/PARKED.md) and [IDEAS.md](IDEAS.md#video), "
                         "[site](https://example.org/a) and [here](#top)")


class MergeLinesTests(unittest.TestCase):
    """tools/merge_lines.py: the line-by-line merge of the shared list files."""

    def setUp(self):
        import merge_lines
        self.m = merge_lines

    def test_neighbouring_rows_both_kept(self):
        base = ["h\n", "a\n", "b\n", "c\n"]
        ours = ["h\n", "A\n", "b\n", "c\n"]
        theirs = ["h\n", "a\n", "B\n", "c\n"]
        self.assertEqual(self.m.merge_lines(base, ours, theirs), ["h\n", "A\n", "B\n", "c\n"])

    def test_rows_added_at_same_place_both_kept_ours_first(self):
        base = ["h\n", "a\n"]
        self.assertEqual(self.m.merge_lines(base, ["h\n", "x\n", "a\n"], ["h\n", "y\n", "a\n"]),
                         ["h\n", "x\n", "y\n", "a\n"])

    def test_same_change_once(self):
        base = ["a\n", "b\n"]
        same = ["a\n", "B\n"]
        self.assertEqual(self.m.merge_lines(base, same, same), same)
        self.assertEqual(self.m.merge_lines(base, ["a\n", "x\n", "b\n"], ["a\n", "x\n", "b\n"]),
                         ["a\n", "x\n", "b\n"])

    def test_same_line_changed_differently_is_a_conflict(self):
        self.assertIsNone(self.m.merge_lines(["a\n"], ["A\n"], ["Z\n"]))
        # an insertion inside a block the other side replaced
        self.assertIsNone(self.m.merge_lines(["a\n", "b\n"], ["X\n"], ["a\n", "n\n", "b\n"]))

    def test_same_row_added_twice_differently_is_a_conflict(self):
        base = ["| h |\n", "| a | b | c | d |\n"]
        ours = ["| h |\n", "| 1 | x | w | Done |\n", "| a | b | c | d |\n"]
        theirs = ["| h |\n", "| 1 | x | w | Waiting |\n", "| a | b | c | d |\n"]
        self.assertIsNone(self.m.merge_lines(base, ours, theirs))
        # the same row word for word next to another new row is kept once
        theirs = ["| h |\n", "| 2 | y | v | New |\n", "| 1 | x | w | Done |\n", "| a | b | c | d |\n"]
        self.assertEqual(self.m.merge_lines(base, ours, theirs),
                         ["| h |\n", "| 1 | x | w | Done |\n", "| 2 | y | v | New |\n", "| a | b | c | d |\n"])

    def test_same_row_added_at_different_places_kept_once(self):
        base = ["| h |\n", "| a | b | c | d |\n", "| e | f | g | h |\n"]
        row = "| 1 | x | w | Done |\n"
        ours = ["| h |\n", row, "| a | b | c | d |\n", "| e | f | g | h |\n"]
        theirs = ["| h |\n", "| a | b | c | d |\n", row, "| e | f | g | h |\n"]
        self.assertEqual(self.m.merge_lines(base, ours, theirs), ours)

    def test_insertion_next_to_a_change_and_a_deletion(self):
        base = ["a\n", "b\n", "c\n"]
        self.assertEqual(self.m.merge_lines(base, ["a\n", "new\n", "b\n", "c\n"], ["a\n", "c\n"]),
                         ["a\n", "new\n", "c\n"])

    def _files(self, tmp, base, ours, theirs):
        paths = []
        for name, text in (("base", base), ("ours", ours), ("theirs", theirs)):
            path = os.path.join(tmp, name)
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(text)
            paths.append(path)
        return paths

    def test_driver_writes_result_or_markers(self):
        with tempfile.TemporaryDirectory() as tmp:
            b, o, t = self._files(tmp, "h\na\nb\n", "h\nA\nb\n", "h\na\nB\n")
            self.assertEqual(self.m.driver(b, o, t, "docs/packages/WISHES.md"), 0)
            with open(o, encoding="utf-8") as handle:
                self.assertEqual(handle.read(), "h\nA\nB\n")
        with tempfile.TemporaryDirectory() as tmp:
            b, o, t = self._files(tmp, "a\n", "A\n", "Z\n")
            self.assertEqual(self.m.driver(b, o, t, "docs/packages/WISHES.md"), 1)
            with open(o, encoding="utf-8") as handle:
                self.assertIn("<<<<<<<", handle.read())

    def test_generated_status_keeps_ours_on_conflict(self):
        with tempfile.TemporaryDirectory() as tmp:
            b, o, t = self._files(tmp, "a\n", "A\n", "Z\n")
            self.assertEqual(self.m.driver(b, o, t, "docs/STATUS.md"), 0)
            with open(o, encoding="utf-8") as handle:
                self.assertEqual(handle.read(), "A\n")

    def test_gitattributes_names_the_shared_files(self):
        root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
        with open(os.path.join(root, ".gitattributes"), encoding="utf-8") as handle:
            text = handle.read()
        for path in ("docs/STATUS.md", "docs/packages/WISHES.md"):
            self.assertIn(path + " merge=" + self.m.DRIVER, text)
        # files of sections and prose are merged by plain git: a line merge can drop empty lines there
        for path in ("docs/packages/PARKED.md", "docs/testing/next-beta.md"):
            self.assertNotIn(path + " merge=", text)


WISHES_TEXT = (
    "# Wishes\n\nIntro.\n\n| Date | Source | Wish | Gain | Status | Where |\n|---|---|---|---|---|---|\n"
    "| 2026-12-07 | owner | Old wish | gain | Running: pull request 1 | - |\n"
    "| 2026-12-06 | owner | Older wish | gain | Waiting | - |\n")


class ParallelJobTests(unittest.TestCase):
    def test_wish_rows_come_from_the_wishes_section(self):
        text = ("Branch: a/b\nStatus: done\nPull request: #5\nFiles:\n- src/x.cpp\n\n## What\n"
                "| not | a | wish | row |\n\n## Wishes\n\n| Date | Source | Wish |\n|---|---|---|\n"
                "| 2026-12-08 | owner | New wish | gain | Done (pull request 5) | - |\n\n## Notes\nx\n")
        self.assertEqual(work.wish_rows(text),
                         ["| 2026-12-08 | owner | New wish | gain | Done (pull request 5) | - |"])

    def test_fold_replaces_a_known_row_and_adds_new_ones_on_top(self):
        rows = ["| 2026-12-07 | owner | Old wish | gain | Done (pull request 1) | - |",
                "| 2026-12-08 | owner | New wish | gain | Done (pull request 2) | - |",
                "| 2026-12-08 | owner | New wish | gain | Done (pull request 2) | - |"]
        text, changed, added = work.fold_rows(WISHES_TEXT, rows)
        self.assertEqual((changed, added), (1, 1))
        lines = text.split("\n")
        sep = lines.index("|---|---|---|---|---|---|")
        self.assertEqual(lines[sep + 1], rows[1])
        self.assertEqual(lines[sep + 2], rows[0])
        self.assertIn("| 2026-12-06 | owner | Older wish | gain | Waiting | - |", lines)
        # folding the same rows again changes nothing (two jobs that start at once fold alike)
        self.assertEqual(work.fold_rows(text, rows), (text, 0, 0))

    def test_fold_skips_the_header_row(self):
        text, changed, added = work.fold_rows(WISHES_TEXT, ["| Date | Source | Wish | Gain | Status | Where |"])
        self.assertEqual((changed, added), (0, 0))
        self.assertEqual(text, WISHES_TEXT)

    def test_preflight_sees_open_pull_requests_and_skips_list_files(self):
        planned = job("(planned)", ["src/foo.*", "docs/packages/WISHES.md"])
        running = job("a/run", ["src/foo.cpp", "docs/packages/WISHES.md"], status="done")
        running.source = "pull request #9"
        merged = job("a/merged", ["src/foo.h"], status="done")
        merged.source = "local a-merged.md"
        overlaps, lists = work.preflight_problems(planned, [running, merged], REPO_FILES + ["docs/packages/WISHES.md"])
        self.assertEqual([(j.branch, [f[2] for f in found]) for j, found in overlaps], [("a/run", ["src/foo.cpp"])])
        self.assertEqual(lists, ["docs/packages/WISHES.md"])

    def test_job_limit(self):
        self.assertEqual(work.job_limit(10, 2, 1, 40, 0)[0], 5)     # few conflicts, few failures
        self.assertEqual(work.job_limit(10, 7, 1, 40, 0)[0], 3)     # 0.7 updates per pull request
        self.assertEqual(work.job_limit(10, 12, 1, 40, 0)[0], 2)    # more than one per pull request
        self.assertEqual(work.job_limit(10, 2, 8, 40, 0)[0], 3)     # 20 % failed builds
        self.assertEqual(work.job_limit(10, 2, 12, 40, 0)[0], 2)    # 30 % failed builds
        self.assertEqual(work.job_limit(10, 2, 1, 40, 4)[0], 2)     # CI queue full
        self.assertEqual(work.job_limit(2, 0, 0, 0, 0)[0], 4)       # too little data
        self.assertEqual(work.job_limit(0, 0, 0, 0, 0)[0], 4)

    def test_two_git_slots(self):
        with tempfile.TemporaryDirectory() as tmp:
            first = work.acquire_git_slot(tmp, wait=0)
            second = work.acquire_git_slot(tmp, wait=0)
            self.assertIsNotNone(first)
            self.assertIsNotNone(second)
            self.assertIsNone(work.acquire_git_slot(tmp, wait=0.2, pause=0.05))
            first.close()
            third = work.acquire_git_slot(tmp, wait=0)
            self.assertIsNotNone(third)
            second.close()
            third.close()


if __name__ == "__main__":
    unittest.main()
