#!/usr/bin/env python3
"""The clickable mockup shows the program's Library and menus: the clips come from library/index.json
(docs/mockup/library.js, written by tools/site/mockup_library.py), the File, Edit and Help menus have the
items of the program's designer file, and Script Lab calls every tab built.
Run: python3 tests/test_site_mockup_library.py"""

import importlib.util
import json
import os
import re
import unittest
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")


def read(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return f.read()


def generator():
    spec = importlib.util.spec_from_file_location("mockup_library", os.path.join(ROOT, "tools", "site", "mockup_library.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def menu(page, name):
    start = page.index('<div class="menu" role="menu" id="m-%s"' % name)
    return page[start:page.index("</div></li>", start)]


def ui_menu_texts(menu_name):
    root = ET.fromstring(read("src", "pinglymotionwindow.ui"))
    texts = {}
    for a in root.iter("action"):
        for prop in a.findall("property"):
            if prop.get("name") == "text":
                texts[a.get("name")] = prop.find("string").text
    for w in root.iter("widget"):
        if w.get("class") == "QMenu" and w.get("name") == menu_name:
            return [texts[x.get("name")] for x in w.findall("addaction") if x.get("name") != "separator"]
    raise AssertionError(menu_name)


class MockupLibrary(unittest.TestCase):
    def setUp(self):
        self.page = read("docs", "mockup", "index.html")

    def test_library_file_is_up_to_date(self):
        mod = generator()
        with open(mod.INDEX, encoding="utf-8") as f:
            want = mod.render(json.load(f))
        self.assertEqual(read("docs", "mockup", "library.js"), want,
                         "run python3 tools/site/mockup_library.py")

    def test_every_clip_and_source(self):
        index = json.loads(read("library", "index.json"))
        rows = generator().rows(index)
        self.assertEqual(len(rows), len(index["clips"]))
        self.assertGreaterEqual(len(rows), 576)
        sources = {r[4] for r in rows}
        for source in sources:
            self.assertRegex(self.page, r'LIB_SOURCE = \{[^\n]*\b%s: \[' % source, source)

    def test_page_loads_the_list_and_has_no_copy(self):
        self.assertIn('<script src="library.js"></script>\n<script>', self.page)
        self.assertNotIn("const LIB = [", self.page)
        self.assertNotIn("106 clips", self.page)

    def test_script_lab_tabs_are_built(self):
        tabs = re.search(r"const M2_PAGES = \[(.*?)\];", self.page, re.S).group(1)
        self.assertEqual(re.findall(r'"(built|building|planned)"', tabs), ["built"] * 5)

    def test_menus_have_the_program_items(self):
        # the real Export keeps "(.anim)" because of Export BVH; the mockup writes it shorter (tests/menutexts)
        short = {"Export for Second Life (.anim)...": "Export for Second Life..."}
        for ui_name, mock_name in (("menuFile", "file"), ("menuEdit", "edit"), ("menuHelp", "help")):
            items = menu(self.page, mock_name)
            for text in ui_menu_texts(ui_name):
                text = short.get(text, text)
                self.assertIn('<span class="grow">%s</span>' % text, items, (ui_name, text))
        self.assertIn('<span class="grow">Open folder in Script Lab...</span>', menu(self.page, "file"))
        self.assertIn('<span class="grow">Script Lab steps</span>', menu(self.page, "help"))
        self.assertIn('<span class="grow">Lock the first frame</span>', menu(self.page, "edit"))

    def test_view_menu_has_the_show_group(self):
        view = menu(self.page, "view")
        order = ["Look from", "Home view", '"mh" role="presentation">Show<', "Floor grid", "Rotation rings", "Joint dots",
                 "Tool names in the view toolbar", "Click and bend on the figure", "Joint groups", "Body", "Lighting...",
                 "Fog", "Floor transparency", '"mh" role="presentation">Panels<']
        last = -1
        for marker in order:
            at = view.find(marker, last + 1)
            self.assertGreater(at, last, marker)
            last = at

    def test_every_menu_command_is_handled(self):
        handled = set(re.findall(r'case "([a-z0-9]+)":', self.page)) | set(re.findall(r'cmd === "([a-z0-9]+)"', self.page))
        handled |= set(re.findall(r'^\s+([a-z]+): "', self.page.split("const MENU_SAYS = {")[1].split("};")[0], re.M))
        for name in ("file", "edit", "view", "help"):
            for cmd in re.findall(r'data-cmd="([a-z0-9]+)"', menu(self.page, name)):
                self.assertIn(cmd, handled, (name, cmd))


if __name__ == "__main__":
    unittest.main()
