#!/usr/bin/env python3
"""The sim analyser reader (tools/slmeasure/slmscan.py, slm.py scan): several exports are joined with no double rows,
the estimate and its range come out of the seen part, the land impact not seen and the room not found are named,
the target and the cut give the numbers the text says, the coverage map is one page without names, and slm.py
refuses to write the report inside this repository.

Made-up data only: object names are invented, hashes are not real.
Licensed under the GNU General Public License version 2 or later."""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))
KIT = os.path.join(ROOT, "tools", "slmeasure")
sys.path.insert(0, KIT)
import slmformat as f  # noqa: E402
import slmscan  # noqa: E402

OWNER = "0a1b2c3d"
PARCEL_A, PARCEL_B = "11111111-0000-4000-8000-00000000000a", "11111111-0000-4000-8000-00000000000b"


def obj(i, name, x, y, z, scripts, running, li, parcel):
    return "SLM|SO|simscan|%08d-0000-4000-8000-000000000000,%s,%s,-,%d,%d,%d,%d,%d,%d,0,0,0,%d,%d,2024-05-01,0,1,1" % (
        i, name, OWNER, parcel, x, y, z, scripts, running, li, li)


def export(stamp, part, objects, cells, stop=True):
    lines = ["SLM|SH|1|simscan|%d|%d|%s" % (stamp, part, ",".join(f.OBJECT_FIELDS)),
             "SLM|SG|simscan|%d,Estate / Full Region,20000,1.000000,2,2,5000,%d,1,1,0" % (stamp + 5, 49152),
             "SLM|SP|simscan|1,%s,10,10,32768,3000,10000,%s,0" % (PARCEL_A, OWNER),
             "SLM|SP|simscan|2,%s,200,200,16384,2000,5000,%s,0" % (PARCEL_B, OWNER)]
    lines += ["SLM|SC|simscan|%s" % c for c in cells] + objects
    if stop:
        lines.append("SLM|SE|simscan|%d|%d|%d|0" % (stamp, part, len(objects)))
    return "\n".join(lines)


# parcel 1: 3 beds (20 scripts, 5 LI each), 6 doors (2 scripts, 1 LI); parcel 2: 4 lamps (1 script, 1 LI)
BEDS = [obj(i, "Bed", 10 + 40 * i, 20, 22, 20, 18, 5, 1) for i in range(3)]
DOORS = [obj(10 + i, "Door", 8 + 40 * i, 90, 22, 2, 2, 1, 1) for i in range(6)]
LAMPS = [obj(20 + i, "Lamp", 200 + 10 * i, 210, 25, 1, 1, 1, 2) for i in range(4)]
CELLS = ["0,1,3,0", "1,1,3,0", "2,2,1,0", "9,1,1,0", "10,1,1,0", "63,1,1,0"]


def text():
    one = export(1000, 1, BEDS + DOORS[:3], CELLS)
    two = export(2000, 1, BEDS[:1] + DOORS + LAMPS, CELLS[:3])
    again = export(2000, 1, BEDS[:1] + DOORS + LAMPS, CELLS[:3])        # the same part saved twice
    return "\n".join([one, two, again])


class Scan(unittest.TestCase):
    def setUp(self):
        self.scan = f.parse_scan(text())
        self.a = slmscan.analyse(self.scan, target=60, cut=40)

    def test_joined_once(self):
        a = self.a
        self.assertEqual(a["parts"], 2)
        self.assertEqual(a["repeated"], 1)
        self.assertEqual(a["objects"], 13)                      # 3 beds + 6 doors + 4 lamps, no double rows
        self.assertEqual(a["rows_read"] - a["objects"], 3 + 1)  # 6 + 11 rows read, 13 unique... 17 - 13
        self.assertEqual(a["scripts"], 3 * 20 + 6 * 2 + 4)
        self.assertEqual(a["running"], 3 * 18 + 6 * 2 + 4)
        self.assertEqual(a["stopped"], 6)

    def test_ratio_and_unseen(self):
        a = self.a
        self.assertAlmostEqual(a["ratio"], 76 / 25)
        self.assertEqual(a["li_seen"], 25)
        self.assertEqual(a["unseen_li"], (3000 - 21) + (2000 - 4))
        low, mid, high = a["estimate"]["found"]
        self.assertEqual(mid, round(76 + a["unseen_li"] * 76 / 25))
        self.assertLessEqual(low, mid)
        self.assertLessEqual(mid, high)

    def test_room_not_found(self):
        a = self.a
        self.assertEqual(a["li_room"], 15000)
        self.assertEqual(a["expected_room"], 20000)
        self.assertEqual(a["missing_room"], 5000)
        self.assertEqual(a["area_found"], 49152)
        self.assertGreater(a["estimate"]["with_missing"][1], a["estimate"]["found"][1])

    def test_target_and_cut(self):
        need = self.a["need"]["found"]
        self.assertEqual(need["left"], 60 - 76)
        self.assertIn("already reach the target", slmscan.report_text(self.a))
        big = slmscan.analyse(self.scan, target=40000)["need"]["found"]
        self.assertAlmostEqual(big["per_li"], (40000 - 76) / self.a["unseen_li"])
        self.assertEqual(self.a["cut"]["objects"], 2)            # two beds hold 40 scripts
        self.assertEqual(self.a["cut"]["scripts"], 40)
        self.assertIsNone(slmscan.analyse(self.scan, cut=999)["cut"])

    def test_models_sorted_by_gain(self):
        names = [m["name"] for m in self.a["models"]]
        self.assertEqual(names, ["Bed", "Door", "Lamp"])
        self.assertEqual(self.a["models"][0]["stopped"], 6)

    def test_coverage(self):
        c = self.a["coverage"]
        self.assertEqual(c["state"], {0: 64 - 6, 1: 5, 2: 1})
        self.assertEqual(c["top_band"], 1)
        self.assertEqual(c["max_z"], 25)

    def test_report_and_map(self):
        report = slmscan.report_text(self.a)
        for want in ("Room not found: 5\u00a0000", "Scripts per land impact | 3.04", "heaviest objects first: **2 objects**"):
            self.assertIn(want, report)
        page = slmscan.map_html(self.a)
        self.assertTrue(page.startswith("<!doctype html>"))
        self.assertNotIn("<script", page)
        self.assertNotIn("Bed", page)                           # names stay out of the map
        self.assertNotIn(OWNER, page)
        self.assertEqual(page.count('<g><title>square '), 64)

    def test_deterministic(self):
        self.assertEqual(slmscan.report_text(slmscan.analyse(f.parse_scan(text()))), slmscan.report_text(slmscan.analyse(f.parse_scan(text()))))

    def test_nothing_seen(self):
        a = slmscan.analyse(f.parse_scan(export(1, 1, [], [])))
        self.assertEqual(a["objects"], 0)
        self.assertEqual(a["estimate"], {})
        slmscan.report_text(a)
        slmscan.map_html(a)


class Cli(unittest.TestCase):
    def run_slm(self, *args):
        p = subprocess.run([sys.executable, os.path.join(KIT, "slm.py"), *args], capture_output=True, text=True)
        return p.returncode, p.stdout, p.stderr

    def test_scan_writes_outside_the_repository(self):
        with tempfile.TemporaryDirectory() as d:
            chat = os.path.join(d, "chat.txt")
            with open(chat, "w", encoding="utf-8") as fh:
                fh.write("\n".join("[12:00] Object: " + l for l in text().splitlines()))
            out, page = os.path.join(d, "r.md"), os.path.join(d, "m.html")
            code, stdout, err = self.run_slm("scan", chat, "--out", out, "--map", page, "--target", "40000")
            self.assertEqual(code, 0, err)
            self.assertIn("per land impact", stdout)
            self.assertTrue(os.path.getsize(out) > 0 and os.path.getsize(page) > 0)
            code, _, err = self.run_slm("scan", chat, "--out", os.path.join(ROOT, "scan-report.md"))
            self.assertEqual(code, 2)
            self.assertIn("outside the PinglyMotion repository", err)
            self.assertFalse(os.path.exists(os.path.join(ROOT, "scan-report.md")))
            store = os.path.join(d, "store")
            code, stdout, err = self.run_slm("read", chat, "--store", store)
            self.assertEqual(code, 0, err)
            code, stdout, err = self.run_slm("scan", "--store", store)
            self.assertEqual(code, 0, err)
            self.assertEqual(len([n for n in os.listdir(os.path.join(store, "reports"))]), 2)

    def test_no_export(self):
        with tempfile.TemporaryDirectory() as d:
            chat = os.path.join(d, "chat.txt")
            with open(chat, "w", encoding="utf-8") as fh:
                fh.write("nothing here\n")
            code, _, err = self.run_slm("scan", chat)
            self.assertEqual(code, 2)
            self.assertIn("no sim analyser export", err)


if __name__ == "__main__":
    unittest.main()
