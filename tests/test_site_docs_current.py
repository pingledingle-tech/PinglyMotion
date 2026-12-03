#!/usr/bin/env python3
"""Tests for tools/check_docs.py, and the check itself on the real repository.

Run: python3 tests/test_site_docs_current.py
(The name starts with test_site_ so the Linux job and tools/prepush.py run it without a change to a workflow.)
"""
import os
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "site"))

import check_docs  # noqa: E402


class ClipClaims(unittest.TestCase):
    def test_total_and_sources(self):
        text = "holds 531 clips: 298 from the CMU database and 233 from [Mesh2Motion](x), CC0"
        self.assertEqual(sorted(check_docs.clip_claims(text)),
                         sorted([(531, "total"), (298, "cmu"), (233, "mesh2motion")]))

    def test_parenthesis_form(self):
        claims = check_docs.clip_claims("The library already holds 531 clips (298 CMU, 233 Mesh2Motion CC0)")
        self.assertIn((531, "total"), claims)
        self.assertIn((298, "cmu"), claims)
        self.assertIn((233, "mesh2motion"), claims)

    def test_other_numbers_are_ignored(self):
        self.assertEqual(check_docs.clip_claims("It has 45 beginner texts and 12 of 40 steps"), [])


class Fixtures(unittest.TestCase):
    def tree(self, files):
        d = tempfile.TemporaryDirectory()
        self.addCleanup(d.cleanup)
        for name, text in files.items():
            path = os.path.join(d.name, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(text)
        return d.name

    def test_wrong_clip_count_is_reported(self):
        root = self.tree({
            "library/index.json": '{"clips":[{"source":"cmu"},{"source":"cmu"},{"source":"mesh2motion"}]}',
            "README.md": "The library holds 106 clips: 2 from the CMU and 1 from Mesh2Motion.\n",
        })
        problems = check_docs.check_clip_counts(root, ["README.md"])
        self.assertEqual(len(problems), 1)
        self.assertIn("106", problems[0])

    def test_right_clip_count_passes(self):
        root = self.tree({
            "library/index.json": '{"clips":[{"source":"cmu"},{"source":"cmu"},{"source":"mesh2motion"}]}',
            "README.md": "The library holds 3 clips: 2 from the CMU and 1 from Mesh2Motion.\n",
        })
        self.assertEqual(check_docs.check_clip_counts(root, ["README.md"]), [])

    def test_history_lines_are_not_checked(self):
        root = self.tree({
            "library/index.json": '{"clips":[{"source":"cmu"}]}',
            "README.md": "576 clips in all were in the library until 3 December.\n",
        })
        self.assertEqual(check_docs.check_clip_counts(root, ["README.md"]), [])

    def test_missing_document_in_the_index(self):
        root = self.tree({
            "docs/README.md": "| [A.md](A.md) | text |\n| `manual.<code>.html` | pages |\n",
            "docs/A.md": "x", "docs/B.md": "x", "docs/manual.de.html": "x",
        })
        problems = check_docs.check_index(root)
        self.assertEqual(len(problems), 1)
        self.assertIn("docs/B.md", problems[0])

    def test_old_list_reference_is_reported(self):
        root = self.tree({"README.md": "see the jobs list (issue 74)\nfine line\nand #47 too\n"})
        problems = check_docs.check_old_lists(root, ["README.md"])
        self.assertEqual(len(problems), 2)
        self.assertIn("README.md:1", problems[0])

    def test_finished_package_must_not_run(self):
        root = self.tree({
            "docs/packages/WP-01-a.md": "ID: WP-01\nTitle: A\nStatus: running\nOwner-approved: yes\nPriority: 1\nReason: r\n\n- [x] one\n",
            "docs/packages/WP-02-b.md": "ID: WP-02\nTitle: B\nStatus: done\nOwner-approved: yes\nPriority: 2\nReason: r\n\n- [x] one\n- [ ] two\n",
            "docs/packages/WP-03-c.md": "ID: WP-03\nTitle: C\nStatus: running\nOwner-approved: yes\nPriority: 3\nReason: r\n\n- [x] one\n- [ ] two\n",
        })
        problems = check_docs.check_packages(root)
        self.assertEqual(len(problems), 2)
        self.assertIn("WP-01", problems[0])
        self.assertIn("WP-02", problems[1])


class WithApp(unittest.TestCase):
    def test_program_change_without_overview_warns(self):
        self.assertEqual(len(check_docs.check_with_app(["src/main.cpp", "tests/x.cpp"])), 1)

    def test_program_change_with_package_is_fine(self):
        self.assertEqual(check_docs.check_with_app(["src/main.cpp", "docs/packages/WP-02-x.md"]), [])
        self.assertEqual(check_docs.check_with_app(["library/index.json", "docs/STATUS.md"]), [])

    def test_text_only_change_is_fine(self):
        self.assertEqual(check_docs.check_with_app(["docs/DEV.md"]), [])


class RealRepository(unittest.TestCase):
    def test_the_overview_documents_match_the_facts(self):
        self.assertEqual(check_docs.all_problems(), [])


if __name__ == "__main__":
    unittest.main()
