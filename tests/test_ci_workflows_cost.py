#!/usr/bin/env python3
"""Two CI cost rules that are easy to lose (audit 18 Dec 2026, docs/DEV.md).

1. No workflow uses pull_request_target: GitHub blocks it in public repositories
   since 2 Dec 2026, and every such run ends as "startup_failure" without a log.
2. The asan-ubsan job puts -g1 in the Debug flags. CMake adds CMAKE_<LANG>_FLAGS_DEBUG
   ("-g") after CMAKE_<LANG>_FLAGS and the last -g wins, so a -g1 in the plain flags
   is silently replaced by full debug info (objects 39 % larger, compile 13 % slower).
3. After every merge to main (a push, or the quick run tools/ci/auto_merge.py starts) the
   asan-ubsan job builds and saves its compiler cache but runs no tests (CACHE_ONLY), one such
   build at a time; pull requests and the nightly run keep every test. Before 18 Dec only the
   nightly run saved that cache, so pull requests recompiled everything merged since the night.

Run: python3 tests/test_ci_workflows_cost.py
"""

import glob
import os
import re
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
WORKFLOWS = os.path.join(ROOT, ".github", "workflows")


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def triggers(text):
    """The event names under the top-level `on:` of a workflow (block form)."""
    names, inside = [], False
    for line in text.splitlines():
        if re.match(r"^(on|\"on\"|'on'):\s*(#.*)?$", line):
            inside = True
        elif inside and re.match(r"^\S", line):
            break
        elif inside:
            m = re.match(r"^  ([A-Za-z_]+):", line)
            if m:
                names.append(m.group(1))
    return names


def asan_job(text):
    """The text of the asan-ubsan job, up to the next job."""
    job = text.split("\n  asan-ubsan:", 1)[1]
    return re.split(r"\n  [A-Za-z0-9_-]+:\n", job, maxsplit=1)[0]


def steps(job):
    """(name, step text) for every step of a job."""
    parts = re.split(r"\n      - ", job.split("\n    steps:\n", 1)[1])
    out = []
    for part in parts:
        m = re.search(r"name: ([^\n]+)", part)
        out.append((m.group(1).strip() if m else part.split("\n", 1)[0].strip(), part))
    return out


AFTER_MERGE = ("(github.event_name == 'push' && github.ref == 'refs/heads/main') || "
               "(github.event_name == 'workflow_dispatch' && inputs.quick)")


def asan_configure(text):
    """The cmake configure command of the asan-ubsan job, joined into one line."""
    job = asan_job(text)
    m = re.search(r"cmake -S \. -B build-sanitize(?:[^\n]*\\\n)*[^\n]*", job)
    assert m, "no configure command in the asan-ubsan job"
    return m.group(0).replace("\\\n", " ")


class NoPullRequestTarget(unittest.TestCase):
    def test_no_workflow_triggers_on_pull_request_target(self):
        files = sorted(glob.glob(os.path.join(WORKFLOWS, "*.yml")))
        self.assertTrue(files)
        for path in files:
            with self.subTest(os.path.basename(path)):
                found = triggers(read(path))
                self.assertTrue(found, "no `on:` block found")
                self.assertNotIn("pull_request_target", found)


class AsanDebugInfo(unittest.TestCase):
    def setUp(self):
        self.cmd = asan_configure(read(os.path.join(WORKFLOWS, "build.yml")))

    def test_debug_flags_are_line_tables_only(self):
        self.assertIn("-DCMAKE_CXX_FLAGS_DEBUG=-g1", self.cmd)
        self.assertIn("-DCMAKE_C_FLAGS_DEBUG=-g1", self.cmd)

    def test_no_other_g_level_in_the_flags(self):
        flags = re.search(r'-DCMAKE_CXX_FLAGS="([^"]*)"', self.cmd)
        self.assertTrue(flags)
        self.assertNotRegex(flags.group(1), r"(^|\s)-g\S*")
        self.assertIn("-fsanitize=address,undefined", flags.group(1))


class AsanCacheAfterMerge(unittest.TestCase):
    def setUp(self):
        self.job = asan_job(read(os.path.join(WORKFLOWS, "build.yml")))
        self.steps = steps(self.job)

    def test_job_runs_after_a_merge(self):
        cond = re.search(r"\n    if: ([^\n]+)", self.job).group(1)
        self.assertEqual(cond.strip(), "needs.changes.outputs.code == 'true'")

    def test_cache_only_is_exactly_the_after_merge_runs(self):
        self.assertIn("CACHE_ONLY: ${{ " + AFTER_MERGE + " }}", self.job)

    def test_one_cache_build_at_a_time_never_cancelled(self):
        self.assertIn("group: asan-${{ (" + AFTER_MERGE + ") && 'main-cache' || github.run_id }}", self.job)
        self.assertRegex(self.job, r"cancel-in-progress: false")

    def test_build_and_save_run_every_time(self):
        names = [n for n, _ in self.steps]
        build = next(n for n in names if n.startswith("Configure and build"))
        save = next(n for n in names if n.startswith("Save compiler output"))
        self.assertLess(names.index(build), names.index(save))
        for name, text in self.steps:
            if name == build:
                self.assertNotIn("env.CACHE_ONLY", text)
            if name == save:
                self.assertIn("if: github.event_name != 'pull_request'", text)
                self.assertNotIn("env.CACHE_ONLY", text)

    def test_every_step_after_the_save_is_a_test_skipped_only_after_a_merge(self):
        names = [n for n, _ in self.steps]
        save = next(i for i, n in enumerate(names) if n.startswith("Save compiler output"))
        after = self.steps[save + 1:]
        self.assertGreaterEqual(len(after), 5)
        for name, text in after:
            with self.subTest(name):
                self.assertIn("if: env.CACHE_ONLY != 'true'", text)
        for name, text in self.steps[:save + 1]:
            with self.subTest(name):
                self.assertNotIn("env.CACHE_ONLY", text)


if __name__ == "__main__":
    unittest.main()
