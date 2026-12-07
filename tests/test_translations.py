#!/usr/bin/env python3
"""Tests of the translation files and of tools/translations.py (docs/TRANSLATION.md).

- every finished translation keeps the placeholders (%1, %n), line breaks, & keys and HTML tags
  of its English text (tools/translations.py check);
- every translations/pinglymotion_<code>.ts is in PINGLYMOTION_TS_FILES (src/CMakeLists.txt), so
  the program carries it, and the Windows workflows copy Qt's own files for each language;
- export and import give back what was put in, on a copy of a file.

Standard library only.
"""

import importlib.util
import io
import os
import re
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout, redirect_stderr

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
spec = importlib.util.spec_from_file_location("translations", os.path.join(ROOT, "tools", "translations.py"))
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)

SAMPLE = """<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="qaa" sourcelanguage="en">
<context>
    <name>A</name>
    <message>
        <source>Open %1 files</source>
        <translation type="unfinished"></translation>
    </message>
    <message>
        <source>Two
lines</source>
        <translation type="unfinished"></translation>
    </message>
    <message numerus="yes">
        <source>%n key(s)</source>
        <translation type="unfinished">
            <numerusform></numerusform>
        </translation>
    </message>
    <message>
        <source>Done</source>
        <translation>Fertig</translation>
    </message>
</context>
<context>
    <name>B</name>
    <message>
        <source>Open %1 files</source>
        <translation type="unfinished"></translation>
    </message>
</context>
</TS>
"""


class TheFiles(unittest.TestCase):
    def test_finished_translations_keep_placeholders_breaks_and_keys(self):
        out = io.StringIO()
        with redirect_stdout(out):
            code = tool.cmd_check()
        self.assertEqual(code, 0, out.getvalue())

    def test_japanese_and_chinese_exist(self):
        self.assertIn("ja", tool.languages())
        self.assertIn("zh_CN", tool.languages())

    def test_every_file_is_built_into_the_program(self):
        with open(os.path.join(ROOT, "src", "CMakeLists.txt"), encoding="utf-8") as f:
            cmake = f.read()
        for code in tool.languages() + ["en"]:
            self.assertIn("translations/pinglymotion_%s.ts" % code, cmake, code)

    def test_windows_zip_carries_qts_own_texts(self):
        # standard buttons and file dialogs come from Qt's qtbase_<code>.qm (docs/TRANSLATION.md)
        for name in (".github/workflows/build.yml", ".github/workflows/latest.yml", ".github/workflows/release.yml"):
            with open(os.path.join(ROOT, name), encoding="utf-8") as f:
                text = f.read()
            self.assertNotIn("--no-translations", text, name)
            self.assertIn("--translations", text, name)
            for code in tool.languages():
                self.assertRegex(text, r"--translations [a-zA-Z_,]*\b%s\b" % re.escape(code), name)


class TheTool(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.old = tool.FOLDER
        tool.FOLDER = self.dir
        with open(os.path.join(self.dir, "pinglymotion_qaa.ts"), "w", encoding="utf-8") as f:
            f.write(SAMPLE)

    def tearDown(self):
        tool.FOLDER = self.old
        shutil.rmtree(self.dir)

    def export(self, everything=False):
        out = io.StringIO()
        with redirect_stdout(out):
            tool.cmd_export("qaa", everything)
        return out.getvalue()

    def test_escape_round_trip(self):
        for text in ["a\nb", "tab\there", "back\\slash\\n", ""]:
            self.assertEqual(tool.unescape(tool.escape(text)), text)

    def test_export_lists_each_unfinished_text_once(self):
        lines = self.export().splitlines()
        self.assertEqual([l.split("\t")[1] for l in lines], ["Open %1 files", "Two\\nlines", "%n key(s)"])
        self.assertTrue(all(l.endswith("\t") for l in lines))
        self.assertEqual(len(self.export(everything=True).splitlines()), 4)

    def test_import_fills_every_place_and_refuses_broken_lines(self):
        rows = []
        for line in self.export().splitlines():
            i, source, _ = line.split("\t")
            text = {"Open %1 files": "%1 Dateien öffnen", "Two\\nlines": "Eine Zeile",
                    "%n key(s)": "%n Schlüssel"}[source]
            rows.append("%s\t%s\t%s" % (i, source, text))
        rows.append("0000000000\tGone text\tWeg")
        path = os.path.join(self.dir, "in.tsv")
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join(rows) + "\n")
        err = io.StringIO()
        with redirect_stdout(io.StringIO()), redirect_stderr(err):
            code = tool.cmd_import("qaa", path)
        self.assertEqual(code, 1)   # the line with a missing line break
        self.assertIn("line breaks differ", err.getvalue())
        tree = tool.load("qaa")
        done = {(m.findtext("source"), tool.translation_text(m)) for m, _ in tool.messages(tree)}
        self.assertIn(("Open %1 files", "%1 Dateien öffnen"), done)
        self.assertIn(("%n key(s)", "%n Schlüssel"), done)
        self.assertIn(("Two\nlines", None), done)
        # both contexts got the shared text, and only the broken line is still to do
        self.assertEqual(sum(1 for s, t in done if t == "%1 Dateien öffnen"), 1)
        opened = [tool.translation_text(m) for m, s in tool.messages(tree) if s == "Open %1 files"]
        self.assertEqual(opened, ["%1 Dateien öffnen", "%1 Dateien öffnen"])
        self.assertEqual([l.split("\t")[1] for l in self.export().splitlines()], ["Two\\nlines"])

    def test_problems(self):
        self.assertEqual(tool.problems("Open %1", "%1 öffnen"), [])
        self.assertTrue(tool.problems("Open %1", "öffnen"))
        self.assertTrue(tool.problems("&Open", "Öffnen"))
        self.assertEqual(tool.problems("&Open", "開く(&O)"), [])
        self.assertEqual(tool.problems("Fish &amp; chips", "魚とポテト"), [])
        self.assertTrue(tool.problems("<b>Bold</b>", "Fett"))
        self.assertEqual(tool.problems("A & B", "A と B"), [])


if __name__ == "__main__":
    unittest.main(verbosity=1)
