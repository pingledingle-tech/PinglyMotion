#!/usr/bin/env python3
"""Tests for tools/ci/auto_merge.py. Run: python3 tests/test_ci_auto_merge.py"""

import copy
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tools", "ci"))

import auto_merge as am  # noqa: E402

REPO = "example-owner/example-repo"
REQUIRED = ["linux", "windows", "asan-ubsan", "privacy", "analyze", "dependency-review"]


def pr(**changes):
    base = {
        "number": 1,
        "state": "open",
        "draft": False,
        "labels": [{"name": "auto-merge"}],
        "base": {"ref": "main"},
        "head": {"sha": "abc", "repo": {"full_name": REPO}},
    }
    base.update(changes)
    return base


def run(name, conclusion="success", status="completed", run_id=1):
    return {"id": run_id, "name": name, "status": status,
            "conclusion": conclusion if status == "completed" else None}


def all_green():
    runs = [run(n, run_id=i + 1) for i, n in enumerate(REQUIRED)]
    runs += [run("changes", run_id=20), run("website", "skipped", run_id=21),
             run("CodeQL", run_id=22), run("work-board", run_id=23)]
    return runs


def decide(p=None, required=REQUIRED, runs=None, statuses=None,
           labeler="writer", permission="write", files=("tools/work.py",)):
    return am.decide(p or pr(), REPO, required,
                     all_green() if runs is None else runs,
                     statuses or [], labeler, permission, files)[0]


def replace(runs, name, **fields):
    runs = copy.deepcopy(runs)
    for r in runs:
        if r["name"] == name:
            r.update(fields)
    return runs


class Decide(unittest.TestCase):
    def test_label_and_all_green_merges(self):
        self.assertEqual(decide(), "merge")

    def test_admin_and_maintain_may_label(self):
        self.assertEqual(decide(permission="admin"), "merge")
        self.assertEqual(decide(permission="maintain"), "merge")

    def test_required_check_pending_waits(self):
        runs = replace(all_green(), "windows", status="in_progress", conclusion=None)
        self.assertEqual(decide(runs=runs), "wait")

    def test_required_check_without_any_run_waits(self):
        runs = [r for r in all_green() if r["name"] != "analyze"]
        self.assertEqual(decide(runs=runs), "wait")

    def test_required_check_failing_does_not_merge(self):
        for bad in ("failure", "cancelled", "timed_out", "action_required", "neutral"):
            runs = replace(all_green(), "asan-ubsan", conclusion=bad)
            self.assertEqual(decide(runs=runs), "skip", bad)

    def test_other_check_failing_does_not_merge(self):
        runs = replace(all_green(), "work-board", conclusion="failure")
        self.assertEqual(decide(runs=runs), "skip")

    def test_other_check_running_waits(self):
        runs = all_green() + [run("fuzz lsl", status="queued", run_id=30)]
        self.assertEqual(decide(runs=runs), "wait")

    def test_only_the_newest_run_of_a_name_counts(self):
        runs = all_green() + [run("linux", "cancelled", run_id=0)]
        self.assertEqual(decide(runs=runs), "merge")
        runs = all_green() + [run("linux", "failure", run_id=99)]
        self.assertEqual(decide(runs=runs), "skip")
        runs = all_green() + [run("linux", status="in_progress", run_id=99)]
        self.assertEqual(decide(runs=runs), "wait")

    def test_skipped_required_check_counts_as_passed_for_text_only(self):
        # a skipped build counts as passed only when the change does not need it
        runs = replace(all_green(), "windows", conclusion="skipped")
        self.assertEqual(decide(runs=runs, files=["docs/DEV.md"]), "merge")
        self.assertEqual(decide(runs=runs), "skip")

    def test_draft_does_not_merge(self):
        self.assertEqual(decide(pr(draft=True)), "skip")

    def test_fork_does_not_merge(self):
        self.assertEqual(decide(pr(head={"sha": "abc", "repo": {"full_name": "someone/fork"}})), "skip")
        self.assertEqual(decide(pr(head={"sha": "abc", "repo": None})), "skip")

    def test_other_base_branch_does_not_merge(self):
        self.assertEqual(decide(pr(base={"ref": "test/combined"})), "skip")

    def test_without_label_or_closed_does_not_merge(self):
        self.assertEqual(decide(pr(labels=[{"name": "documentation"}])), "skip")
        self.assertEqual(decide(pr(state="closed")), "skip")

    def test_label_added_without_write_permission_does_not_merge(self):
        for perm in ("read", "triage", "none", None):
            self.assertEqual(decide(permission=perm), "skip", perm)
        self.assertEqual(decide(labeler=None, permission=None), "skip")

    def test_missing_required_check_names_does_not_merge(self):
        self.assertEqual(decide(required=None), "skip")
        self.assertEqual(decide(required=[]), "skip")

    def test_commit_statuses(self):
        ok = [{"context": "ci/x", "state": "success"}]
        self.assertEqual(decide(statuses=ok), "merge")
        self.assertEqual(decide(statuses=[{"context": "ci/x", "state": "pending"}]), "wait")
        self.assertEqual(decide(statuses=[{"context": "ci/x", "state": "failure"}]), "skip")
        # newest first: an old failure under a newer success does not count
        self.assertEqual(decide(statuses=ok + [{"context": "ci/x", "state": "failure"}]), "merge")

    def test_workflow_change_is_left_for_a_session(self):
        self.assertEqual(decide(files=["docs/DEV.md", ".github/workflows/build.yml"]), "skip")
        self.assertEqual(decide(files=None), "skip")
        self.assertEqual(decide(files=[]), "merge")

    def test_own_check_is_ignored(self):
        runs = all_green() + [run("auto-merge", status="in_progress", run_id=50)]
        self.assertEqual(decide(runs=runs), "merge")

    # pull request 661 (2 Dec 2026): its last push was made while it was a draft, so the
    # builds were skipped; the label then merged it before Windows and the sanitizers ran
    def test_skipped_build_with_program_change_does_not_merge(self):
        for name in ("linux", "windows", "asan-ubsan"):
            runs = replace(all_green(), name, conclusion="skipped")
            self.assertEqual(decide(runs=runs, files=["src/main.cpp"]), "skip", name)

    def test_skipped_builds_of_the_pr_661_kind_do_not_merge(self):
        runs = all_green()
        for name in ("linux", "windows", "asan-ubsan"):
            runs = replace(runs, name, conclusion="skipped")
        files = ["tools/get_pinglyscript.sh", "src/scriptlab/lsl/interp.cpp", "CLAUDE.md"]
        self.assertEqual(decide(runs=runs, files=files), "skip")

    def test_skipped_builds_with_text_only_change_merges(self):
        runs = all_green()
        for name in ("linux", "windows", "asan-ubsan"):
            runs = replace(runs, name, conclusion="skipped")
        self.assertEqual(decide(runs=runs, files=["docs/DEV.md", "docs/DECISIONS.md"]), "merge")

    def test_skipped_analyze_with_non_text_change_does_not_merge(self):
        runs = replace(all_green(), "analyze", conclusion="skipped")
        self.assertEqual(decide(runs=runs, files=["tools/work.py"]), "skip")
        self.assertEqual(decide(runs=runs, files=["docs/DEV.md"]), "merge")

    def test_skipped_website_with_website_change_does_not_merge(self):
        runs = all_green()
        for name in ("linux", "windows", "asan-ubsan"):
            runs = replace(runs, name, conclusion="skipped")
        self.assertEqual(decide(runs=runs, files=["tools/site/build.py"]), "skip")
        runs = replace(runs, "website", conclusion="success")
        self.assertEqual(decide(runs=runs, files=["tools/site/build.py"]), "merge")

    def test_newer_full_run_after_a_skipped_one_merges(self):
        runs = replace(all_green(), "windows", conclusion="skipped") + [run("windows", run_id=99)]
        self.assertEqual(decide(runs=runs, files=["src/main.cpp"]), "merge")

    def test_skip_reason_names_the_check(self):
        runs = replace(all_green(), "windows", conclusion="skipped")
        action, reason = am.decide(pr(), REPO, REQUIRED, runs, [], "writer", "write", ["src/main.cpp"])
        self.assertEqual(action, "skip")
        self.assertIn("windows", reason)


class Helpers(unittest.TestCase):
    def test_required_checks_from_rules(self):
        rules = [
            {"type": "deletion"},
            {"type": "pull_request", "parameters": {"allowed_merge_methods": ["squash"]}},
            {"type": "required_status_checks", "parameters": {"required_status_checks": [
                {"context": "linux", "integration_id": 15368},
                {"context": "privacy", "integration_id": 15368}]}},
        ]
        self.assertEqual(am.required_checks(rules), ["linux", "privacy"])
        self.assertEqual(am.required_checks([]), [])

    def test_last_labeler(self):
        events = [
            {"event": "labeled", "label": {"name": "auto-merge"}, "actor": {"login": "first"}},
            {"event": "labeled", "label": {"name": "bug"}, "actor": {"login": "other"}},
            {"event": "unlabeled", "label": {"name": "auto-merge"}, "actor": {"login": "first"}},
            {"event": "labeled", "label": {"name": "auto-merge"}, "actor": {"login": "second"}},
        ]
        self.assertEqual(am.last_labeler(events), "second")
        self.assertIsNone(am.last_labeler([]))

    def test_needs_pages(self):
        self.assertTrue(am.needs_pages(["docs/index.html"]))
        self.assertTrue(am.needs_pages(["README.md", "tools/site/build_status.py"]))
        self.assertTrue(am.needs_pages(["docs/mockup/a/b.css"]))
        self.assertFalse(am.needs_pages(["docs/DEV.md", "src/main.cpp"]))
        self.assertFalse(am.needs_pages([]))

    def test_pages_paths_match_the_pages_workflow(self):
        path = os.path.join(HERE, "..", ".github", "workflows", "pages.yml")
        with open(path, encoding="utf-8") as f:
            lines = f.read().split("\n")
        start = lines.index("    paths:")
        paths = []
        for line in lines[start + 1:]:
            if not line.startswith("      - "):
                break
            paths.append(line.strip()[2:].strip())
        self.assertEqual(sorted(paths), sorted(am.PAGES_PATHS))

    def test_build_after_a_merge_is_the_quick_linux_check(self):
        self.assertEqual(am.dispatch_fields("build.yml"), {"ref": "main", "inputs[quick]": "true"})
        self.assertEqual(am.dispatch_fields("pages.yml"), {"ref": "main"})
        path = os.path.join(HERE, "..", ".github", "workflows", "build.yml")
        with open(path, encoding="utf-8") as f:
            text = f.read()
        self.assertIn("    inputs:\n      quick:\n", text)
        skip = "!(github.event_name == 'workflow_dispatch' && inputs.quick)"
        # windows skips a quick run; the Linux job always runs, and asan-ubsan runs only its build
        # to save the compiler cache (tests/test_ci_workflows_cost.py checks that job)
        self.assertEqual(text.count(skip), 1)
        windows = text[text.index("\n  windows:\n"):text.index("\n  linux:\n")]
        self.assertIn(skip, windows)
        linux = text[text.index("\n  linux:\n"):text.index("\n  asan-ubsan:\n")]
        self.assertNotIn(skip, linux)


def branch(name, sha="tip", protected=False):
    return {"name": name, "protected": protected, "commit": {"sha": sha}}


def closed_pr(number, sha="tip", merged=True, repo=REPO, ref="x"):
    return {"number": number, "merged_at": "2026-12-08T08:00:00Z" if merged else None,
            "head": {"ref": ref, "sha": sha, "repo": {"full_name": repo}}}


class Branches(unittest.TestCase):
    def names(self, branches, open_prs=(), closed=None):
        delete, keep = am.branches_to_delete(REPO, branches, list(open_prs), closed or {})
        return [n for n, _ in delete], dict(keep)

    def test_merged_branch_with_nothing_after_is_deleted(self):
        delete, keep = self.names([branch("a")], closed={"a": [closed_pr(5)]})
        self.assertEqual(delete, ["a"])
        self.assertEqual(keep, {})

    def test_main_and_protected_branches_are_never_touched(self):
        delete, keep = self.names([branch("main"), branch("rel", protected=True)],
                                  closed={"main": [closed_pr(1)], "rel": [closed_pr(2)]})
        self.assertEqual((delete, keep), ([], {}))

    def test_open_pull_request_keeps_the_branch(self):
        open_pr = {"head": {"ref": "a", "repo": {"full_name": REPO}}}
        delete, keep = self.names([branch("a")], [open_pr], {"a": [closed_pr(5)]})
        self.assertEqual(delete, [])
        self.assertIn("open", keep["a"])

    def test_commits_after_the_merge_keep_the_branch(self):
        delete, keep = self.names([branch("a", sha="new")], closed={"a": [closed_pr(5, sha="old")]})
        self.assertEqual(delete, [])
        self.assertIn("after", keep["a"])

    def test_closed_unmerged_and_no_pull_request_keep_the_branch(self):
        delete, keep = self.names([branch("a"), branch("b")], closed={"a": [closed_pr(5, merged=False)]})
        self.assertEqual(delete, [])
        self.assertIn("without merging", keep["a"])
        self.assertIn("no pull request", keep["b"])

    def test_newest_pull_request_of_a_reused_name_decides(self):
        # claude/project-thread-x names come back: an old merged pull request, a newer closed one
        closed = {"a": [closed_pr(3), closed_pr(9, merged=False)]}
        self.assertEqual(self.names([branch("a")], closed=closed)[0], [])
        closed = {"a": [closed_pr(3, merged=False), closed_pr(9)]}
        self.assertEqual(self.names([branch("a")], closed=closed)[0], ["a"])

    def test_repository_name_case_does_not_matter(self):
        closed = {"a": [closed_pr(5, repo=REPO.upper())]}
        self.assertEqual(self.names([branch("a")], closed=closed)[0], ["a"])

    def test_pull_request_from_a_fork_with_the_same_name_does_not_count(self):
        closed = {"a": [closed_pr(5, repo="someone/fork")]}
        self.assertEqual(self.names([branch("a")], closed=closed)[0], [])


if __name__ == "__main__":
    unittest.main()
