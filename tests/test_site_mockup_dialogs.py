#!/usr/bin/env python3
"""The clickable mockup has the program's dialogs with the program's own words, the AI Assistant and the Aurora link
(optional, off at the start), and an explanation layer for visitors that can be hidden.
Run: python3 tests/test_site_mockup_dialogs.py"""

import html
import os
import re
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def dialog(page, scrim_id):
    start = page.index('<div class="scrim" id="%s">' % scrim_id)
    ends = [i for i in (page.find('<div class="scrim"', start + 1), page.find("<script", start)) if i > 0]
    return page[start:min(ends)]


# each dialog: the scrim id, the command that opens it, the program file, and texts that must be the same in both
DIALOGS = [
    ("dlgExport", "export", "src/animexportdialog.cpp",
     ["Export as Second Life .anim", "Priority (0 to 6):", "Finger priority:", "Same as Priority", "Slow start:", "Slow finish:",
      "Play again and again", "The loop points of the animation are used.", "Hands:", "Fingers spread", "Flat hand, right hand",
      "How long the animation takes to fade in.", "Choose file..."]),
    ("dlgGltf", "importgltf", "src/gltfimportdialog.cpp", ["Import glTF animation", "Animation:", "Skeleton:"]),
    ("dlgRetarget", "importbvh", "src/retargetdialog.cpp",
     ["Import a BVH from another skeleton", "Joint in your file", "Joint on the avatar", "What happens", "My file starts in a T-pose or A-pose",
      "Clean up the movement", "Remember my changes for files with this skeleton", "Use the automatic match", "Open the animation"]),
    ("dlgAi", "aiind", "src/aiconnectdialog.cpp",
     ["Connect an AI", "Which AI do you use?", "How it's kept safe", "What an AI can see and do", "It is off each time PinglyMotion starts.",
      "Requests from web pages are refused.", "PinglyMotion itself sends nothing to any AI company.", "Turn on AI Assistant", "Close"]),
    ("dlgAbout", "about", "src/aboutdialog.ui",
     ["About PinglyMotion", "PinglyMotion on GitHub", "Updates", "Check now", "Check for updates automatically", "Offer to download and install updates"]),
    ("dlgWhatsNew", "whatsnew", "src/whatsnewdialog.ui", ["What's new"]),
    # audit 8 Dec, M5: Bodies and hover, with the quiet Remove body and the line under the empty table (M4)
    ("dlgBodies", "bodies", "src/bodylistdialog.h",
     ["Bodies and hover", "Each body keeps its own shape and its own hover table.", "Name", "Hover table", "Pose", "Hover (cm)",
      "On the ground", "Add pose", "Remove pose", "Copy as notecard", "Remove body", "No poses yet. Press Add pose to start.",
      "Double-click a cell to change it.", "Cancel", "Keep these bodies"]),
    ("dlgUpdate", "checknow", "src/updatenotificationdialog.ui", ["A new version is available.", "Check for updates automatically"]),
]


class MockupDialogs(unittest.TestCase):
    def setUp(self):
        self.page = read("docs", "mockup", "index.html")

    def test_dialogs_use_the_program_words(self):
        for scrim, cmd, src, texts in DIALOGS:
            box = html.unescape(dialog(self.page, scrim))
            program = html.unescape(read(src)).replace("\\n", "\n")
            for text in texts:
                self.assertIn(text, box, (scrim, text))
                self.assertIn(text, program, (src, text))
            self.assertIn('case "%s":' % cmd, self.page, cmd)

    def test_bodies_remove_is_quiet(self):
        box = dialog(self.page, "dlgBodies")
        self.assertIn('class="btn quietdanger" data-cmd="bodyremove"', box)
        self.assertNotIn("btn danger", box)
        for cmd in ("bodykeep", "bodies"):
            self.assertIn('data-cmd="%s"' % cmd, self.page)

    def test_update_notice_buttons(self):
        box = dialog(self.page, "dlgUpdate")
        for text in ("Open the download page", "Update now", "Later"):
            self.assertIn(text, box)
            self.assertIn('tr("%s")' % text, read("src", "updatenotificationdialog.cpp"))

    def test_retarget_clean_up_rows(self):
        box = dialog(self.page, "dlgRetarget")
        source = read("src", "importoptions.cpp")
        for text in ("Make it 30 frames a second", "Add a start pose at frame 1", "Keep it in one place"):
            self.assertIn(text, box)
            self.assertIn('tr("%s")' % text, source)

    def test_setup_has_script_editor_and_connections(self):
        box = dialog(self.page, "dlgSetup")
        spec = read("src", "setupdialog.h")
        last = -1
        for text in ("Guidance", "Script editor", "Show suggestions only when I press Ctrl+Space", "Lua (trial): show the language choice in the editor",
                     "Connections", "AI Assistant", "Live link to Aurora", "Done"):
            at = box.find(text, last + 1)
            self.assertGreater(at, last, text)
            last = at
            self.assertIn('"%s"' % text, spec, text)

    def test_ai_and_aurora_are_off_at_the_start(self):
        self.assertIn("let aiOn = false, auroraOn = false", self.page)
        indicator = read("src", "controlindicator.cpp")
        for text in ("AI Assistant off", "AI Assistant on, waiting for an AI", "Aurora off", "Waiting for Aurora"):
            self.assertIn(text, self.page, text)
            self.assertIn('tr("%s")' % text, indicator, text)
        for there in ('id="aiInd"', 'id="auroraInd"', 'data-cmd="aiswitch"', 'data-cmd="auroraswitch"'):
            self.assertIn(there, self.page)

    def test_aurora_is_called_an_experiment(self):
        self.assertIn("Live link to Aurora (an experiment)", self.page)
        self.assertIn("it is not made or approved by the Aurora team", self.page)

    def test_explanation_layer_can_be_hidden(self):
        for there in ('id="xlIntro"', 'id="xlPop"', 'data-cmd="xltoggle"', 'data-cmd="xloff"', "body.xl-off .xlb", "const XL = {", "const XL_AT = {"):
            self.assertIn(there, self.page, there)
        keys = re.search(r"const XL_AT = \{(.*?)\};", self.page).group(1)
        names = re.findall(r"(\w+): \"", keys)
        xl = self.page.split("const XL = {")[1].split("};")[0]
        for k in names:
            self.assertRegex(xl, r"\b%s: \[" % k, k)
        self.assertGreaterEqual(len(names), 8)


if __name__ == "__main__":
    unittest.main()
