#!/usr/bin/env python3
"""Two CI cost rules that are easy to lose (audit 18 Dec 2026, docs/DEV.md).

1. No workflow uses pull_request_target: GitHub blocks it in public repositories
   since 2 Dec 2026, and every such run ends as "startup_failure" without a log.
2. The asan-ubsan job puts -g1 in the Debug flags. CMake adds CMAKE_<LANG>_FLAGS_DEBUG
   ("-g") after CMAKE_<LANG>_FLAGS and the last -g wins, so a -g1 in the plain flags
   is silently replaced by full debug info (objects 39 % larger, compile 13 % slower).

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


def asan_configure(text):
    """The cmake configure command of the asan-ubsan job, joined into one line."""
    job = text.split("\n  asan-ubsan:", 1)[1]
    job = re.split(r"\n  [A-Za-z0-9_-]+:\n", job, maxsplit=1)[0]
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


if __name__ == "__main__":
    unittest.main()
