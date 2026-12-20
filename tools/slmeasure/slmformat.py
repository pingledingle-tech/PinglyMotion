"""The SL measure line and CSV format (tools/slmeasure/FORMAT.md), for every tool that reads it.

    from slmformat import FIELDS, KINDS, FLAGS, MEM_FIELDS, parse_lines, parse_extra
    from slmformat import SCAN_VERSION, OBJECT_FIELDS, PARCEL_FIELDS, CELL_FIELDS, REGION_FIELDS, AVATAR_FIELDS, \
        OWNER_FIELDS, OWNER_PASS_FIELDS, parse_scan

parse_lines(text, default_tag) takes a saved chat log, a pasted dump or a CSV file of rows and returns
(rows, memtests, raw): rows are dicts with "tag" and every name of FIELDS, memtests are dicts with the names of
MEM_FIELDS except "date", and raw are the SLM lines alone (never the rest of the chat).
parse_scan(text) takes the sim analyser's export lines (SLM|SH ... SLM|SE, from examples/simscan) of one or more
saved chat logs and joins them: one row per object key, parcels by their key, coverage of every export together,
the newest reading of what avatars wear (SA) and the newest owner pass (SN, SW; version 2 of the lines).
Licensed under the GNU General Public License version 2 or later."""
import csv
import io

VERSION = "1"
FIELDS = ("seq,unix,kind,region,x,y,z,speed,jump,fps,dil,agents,used,free,spmax,obj_ms,job_ms,gap_ms,ping_lost,"
          "sit,phys,riders,flags,extra").split(",")
FLAGS = {"B": "in the burst after a crossing", "L": "lost state: the script and its Linkset Data disagree",
         "M": "the region changed without a changed event"}
MEM_FIELDS = ["date", "tag", "when", "name", "run", "used", "inner", "free"]
KINDS = {"B": "script started", "R": "rezzed", "A": "attached", "D": "detached", "S": "measurement",
         "X": "region crossing", "T": "teleport", "U": "speed back after a crossing", "P": "someone sat or stood",
         "V": "stopped", "Z": "region restarted", "N": "note", "C": "log cleared"}


def parse_extra(text):
    """The extra column ("key=value;key=value") as a dict."""
    out = {}
    for part in (text or "").split(";"):
        if "=" in part:
            k, v = part.split("=", 1)
            out[k] = v
    return out


def parse_lines(text, default_tag):
    """The SLM lines of a chat log or a dump, or the rows of a CSV file. Returns (rows, memtests, raw lines)."""
    rows, mems, raw = [], [], []
    lines = text.splitlines()
    first = next((l for l in lines if l.strip()), "")
    if first.lower().replace('"', "").startswith(("seq,unix,kind", "tag,seq,unix,kind")):
        for rec in csv.DictReader(io.StringIO(text)):
            row = {f: (rec.get(f) or "") for f in FIELDS}
            row["tag"] = rec.get("tag") or default_tag
            rows.append(row)
        return rows, mems, [l for l in lines if l.strip()]
    for line in lines:
        at = line.find("SLM|")
        if at < 0:
            continue
        line = line[at:].rstrip()
        raw.append(line)
        parts = line.split("|")
        kind = parts[1] if len(parts) > 1 else ""
        if kind == "R" and len(parts) >= 4:
            values = "|".join(parts[3:]).split(",")
            if len(values) < len(FIELDS):
                continue
            row = dict(zip(FIELDS, values[:len(FIELDS) - 1] + [",".join(values[len(FIELDS) - 1:])]))
            row["tag"] = parts[2]
            rows.append(row)
        elif kind in ("M", "X") and len(parts) >= 6:
            name, vals = parts[3], parts[5]   # parts[4] is the run count, the same as the number of values
            for i, v in enumerate(vals.split(";")):
                nums = v.split("/")
                if len(nums) == 3 and all(n.lstrip("-").isdigit() for n in nums):
                    mems.append({"tag": parts[2], "when": "start" if kind == "M" else "after_crossing", "name": name,
                                 "run": str(i + 1), "used": nums[0], "inner": nums[1], "free": nums[2]})
    return rows, mems, raw




# ---- the sim analyser's export (examples/simscan/simscan_export.lsl), FORMAT.md "Sim analyser lines" ----

SCAN_VERSION = "2"
SCAN_VERSIONS = ("1", "2")   # version 1 (Sim Analyzer 1.1) has no SA, SN or SW lines
OBJECT_FIELDS = ("key,name,owner,creator,parcel,x,y,z,scripts,running,time_us,peak_us,mem_kb,li,prims,rez_date,"
                 "flags,first_round,last_round").split(",")
PARCEL_FIELDS = "n,parcel_key,x,y,area,li_total,li_max,owner,group_owned".split(",")
CELL_FIELDS = "cell,state,bands_low,bands_high".split(",")
REGION_FIELDS = ("unix,product,region_max_prims,object_bonus,parcels,li_total,li_max,area_found,whole,round,"
                 "gone").split(",")
AVATAR_FIELDS = "rank,worn,scripts,running,hud_scripts,hud_running,time_us,mem_kb,max_one,unix".split(",")
OWNER_FIELDS = "parcel,owner,li".split(",")
OWNER_PASS_FIELDS = "parcels,read,denied,owners,li,unix".split(",")
REGION_AREA = 65536          # 256 x 256 m; the parcels' areas add up to this when all are found


def _row(names, text):
    values = text.split(",")
    if len(values) != len(names):
        return None
    return dict(zip(names, values))


def _int(text):
    try:
        return int(text)
    except (TypeError, ValueError):
        return 0


def bands_of(cell):
    """The 64 m height bands (0..63) a coverage cell had some of in the sensor."""
    low, high = _int(cell.get("bands_low")) & 0xFFFFFFFF, _int(cell.get("bands_high")) & 0xFFFFFFFF
    return [b for b in range(64) if (low if b < 32 else high) >> (b % 32) & 1]


def parse_scan(text):
    """Joins every sim analyser export in text. Returns a dict:
    objects: {object key: row}, the row of the newest part that saw it (rows of a part taken out count the same);
    parcels: {parcel key: row}, the newest; cells: {cell: row} joined over every part (scanned beats full,
    height bands added up); region: the newest SG row; parts: one dict per part (tag, export, part, rows, taken_out,
    complete, unix); repeated: parts seen twice and skipped; problems: lines that could not be read;
    avatars: the SA rows of the newest reading (by its unix); owner_pass: the newest SN row; owners: {parcel key:
    {owner hash: li}} from the part of that pass (a parcel's owners come from the newest part that has them)."""
    out = {"objects": {}, "parcels": {}, "cells": {}, "region": None, "parts": [], "repeated": 0, "problems": [],
           "avatars": [], "owner_pass": None, "owners": {}}
    seen = set()
    part = None
    newest = {}                       # object or parcel key -> unix of the part its row came from

    def finish(p, complete):
        if p is None:
            return
        p["complete"] = complete
        if (p["tag"], p["export"], p["part"]) in seen:
            out["repeated"] += 1
            return
        seen.add((p["tag"], p["export"], p["part"]))
        out["parts"].append({k: p[k] for k in ("tag", "export", "part", "rows", "taken_out", "complete", "unix")})
        unix = p["unix"]
        if p["region"] and (out["region"] is None or _int(p["region"]["unix"]) >= _int(out["region"]["unix"])):
            out["region"] = p["region"]
        keys = {}
        for row in p["parcels"]:
            keys[row["n"]] = row["parcel_key"]
            if newest.get(row["parcel_key"], -1) <= unix:
                newest[row["parcel_key"]] = unix
                out["parcels"][row["parcel_key"]] = row
        for row in p["objects"]:
            row = dict(row, parcel_key=keys.get(row["parcel"], ""))
            if newest.get(row["key"], -1) <= unix:
                newest[row["key"]] = unix
                out["objects"][row["key"]] = row
        if p["avatars"] and (not out["avatars"] or _int(p["avatars"][0]["unix"]) >= _int(out["avatars"][0]["unix"])):
            out["avatars"] = p["avatars"]
        if p["owner_pass"] and (out["owner_pass"] is None
                                or _int(p["owner_pass"]["unix"]) >= _int(out["owner_pass"]["unix"])):
            out["owner_pass"] = p["owner_pass"]
            owners = {}
            for row in p["owners"]:
                owners.setdefault(keys.get(row["parcel"], "#" + row["parcel"]), {})[row["owner"]] = _int(row["li"])
            out["owners"] = owners
        for row in p["cells"]:
            old = out["cells"].get(row["cell"])
            if old is None:
                out["cells"][row["cell"]] = dict(row)
                continue
            state = min(_int(old["state"]), _int(row["state"])) or max(_int(old["state"]), _int(row["state"]))
            old["state"] = str(state)
            for k in ("bands_low", "bands_high"):
                old[k] = str((_int(old[k]) | _int(row[k])) & 0xFFFFFFFF)

    for line in text.splitlines():
        at = line.find("SLM|S")
        if at < 0:
            continue
        parts = line[at:].rstrip().split("|")
        kind = parts[1]
        if kind == "SH" and len(parts) >= 7:
            finish(part, False)
            part = {"tag": parts[3], "export": parts[4], "part": parts[5], "rows": 0, "taken_out": "",
                    "unix": 0, "region": None, "parcels": [], "cells": [], "objects": [], "version": parts[2],
                    "avatars": [], "owner_pass": None, "owners": []}
            if parts[2] not in SCAN_VERSIONS:
                out["problems"].append("version %s, this reader knows %s: %s" % (parts[2], SCAN_VERSION, line[at:]))
        elif kind in ("SG", "SP", "SC", "SO", "SE", "SA", "SN", "SW") and part is None:
            out["problems"].append("no SLM|SH before: " + line[at:])
        elif kind == "SE" and len(parts) >= 7:
            part["rows"], part["taken_out"] = _int(parts[5]), parts[6]
            if len(part["objects"]) != part["rows"]:
                out["problems"].append("part %s/%s says %s rows, %d read" % (parts[3], parts[4], parts[5],
                                                                          len(part["objects"])))
            finish(part, len(part["objects"]) == part["rows"])
            part = None
        elif kind in ("SG", "SP", "SC", "SO", "SA", "SN", "SW") and len(parts) >= 4:
            names = {"SG": REGION_FIELDS, "SP": PARCEL_FIELDS, "SC": CELL_FIELDS, "SO": OBJECT_FIELDS,
                     "SA": AVATAR_FIELDS, "SN": OWNER_PASS_FIELDS, "SW": OWNER_FIELDS}[kind]
            row = _row(names, "|".join(parts[3:]))
            if row is None:
                out["problems"].append("wrong number of columns: " + line[at:])
            elif kind == "SG":
                part["region"], part["unix"] = row, _int(row["unix"])
            elif kind == "SP":
                part["parcels"].append(row)
            elif kind == "SC":
                part["cells"].append(row)
            elif kind == "SA":
                part["avatars"].append(row)
            elif kind == "SN":
                part["owner_pass"] = row
            elif kind == "SW":
                part["owners"].append(row)
            else:
                part["objects"].append(row)
        else:
            out["problems"].append("not understood: " + line[at:])
    finish(part, False)
    return out


def scan_summary(scan):
    """Totals of a joined export: objects, scripts, running, stopped, LI seen, the parcels' LI and area, and how much
    of the region's area and room the parcels found cover; the avatars of the newest reading and the scripts running
    in what they wear and in their HUDs (at most the 40 with the most); the owners of the newest owner pass and their
    land impact."""
    objs = scan["objects"].values()
    parcels = scan["parcels"].values()
    region = scan["region"] or {}
    area = sum(_int(p["area"]) for p in parcels)
    return {"objects": len(scan["objects"]), "scripts": sum(_int(o["scripts"]) for o in objs),
            "running": sum(_int(o["running"]) for o in objs), "li_seen": sum(_int(o["li"]) for o in objs),
            "parcels": len(scan["parcels"]), "li_total": sum(_int(p["li_total"]) for p in parcels),
            "li_max": sum(_int(p["li_max"]) for p in parcels), "area_found": area,
            "area_missing": max(0, REGION_AREA - area), "region_max_prims": _int(region.get("region_max_prims")),
            "object_bonus": region.get("object_bonus", ""),
            "stopped": sum(max(0, _int(o["scripts"]) - _int(o["running"])) for o in objs),
            "avatars": len(scan["avatars"]), "worn_running": sum(_int(a["running"]) for a in scan["avatars"]),
            "hud_running": sum(_int(a["hud_running"]) for a in scan["avatars"]),
            "owners": len({h for per in scan["owners"].values() for h in per}),
            "owners_li": sum(li for per in scan["owners"].values() for li in per.values())}
