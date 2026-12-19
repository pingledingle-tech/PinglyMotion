#!/usr/bin/env python3
"""Sim analyser reader (tools/slmeasure/README.md): does the arithmetic on what the Pingle Sim Analyzer HUD exported
(FORMAT.md, "Sim analyser lines"), so nobody has to do it by hand.

    import slmscan
    a = slmscan.analyse(slmformat.parse_scan(text), target=None, cut=None)
    slmscan.report_text(a)      # Markdown: what was read, an estimate with its uncertainty, what is missing, where to cut
    slmscan.map_html(a)         # one self-contained HTML page: a coverage map (SVG) and a height chart

Several exports are joined first (slmformat.parse_scan: a part seen twice counts once, an object is one row by its key),
so the same region can be measured over several sessions. Every number says what it is built on: what the HUD saw is
a measurement; what it did not see is an estimate with a range, built on one assumption that the text names.
The tool reads only; it works on hashes and positions and never on names of avatars. Object names appear in the
report (a model is a name), so keep the report private like the logs.
Licensed under the GNU General Public License version 2 or later."""
import html
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from slmformat import REGION_AREA, _int, bands_of  # noqa: E402

CELLS = 64                    # the coverage map: 8 x 8 squares of 32 m
BOOTSTRAP_ROUNDS = 1000


def cell_of(o):
    return min(7, max(0, _int(o["x"]) // 32)) + 8 * min(7, max(0, _int(o["y"]) // 32))


def percentile(sorted_values, p):
    if not sorted_values:
        return None
    return sorted_values[min(len(sorted_values) - 1, max(0, int(round(p * (len(sorted_values) - 1)))))]


def ratio_range(objs, seed=1):
    """(scripts per land impact, low, high): from what was seen, and the 5th and 95th percentile of the same ratio
    when whole 32 m squares are drawn again with replacement (bootstrap). low and high are None below 4 squares."""
    li = sum(_int(o["li"]) for o in objs)
    if li <= 0:
        return None, None, None
    mid = sum(_int(o["scripts"]) for o in objs) / li
    by_cell = {}
    for o in objs:
        c = by_cell.setdefault(cell_of(o), [0, 0])
        c[0] += _int(o["scripts"])
        c[1] += _int(o["li"])
    cells = list(by_cell.values())
    if len(cells) < 4:
        return mid, None, None
    rnd = random.Random(seed)
    ratios = []
    for _ in range(BOOTSTRAP_ROUNDS):
        pick = [cells[rnd.randrange(len(cells))] for _ in cells]
        s, l = sum(c[0] for c in pick), sum(c[1] for c in pick)
        if l > 0:
            ratios.append(s / l)
    ratios.sort()
    return mid, percentile(ratios, 0.05), percentile(ratios, 0.95)


def models(objs):
    """One row per object name: copies, scripts, running, land impact, owners (hashes), sorted by scripts per copy."""
    groups = {}
    for o in objs:
        groups.setdefault(o["name"], []).append(o)
    rows = []
    for name, g in groups.items():
        scripts = sum(_int(o["scripts"]) for o in g)
        running = sum(_int(o["running"]) for o in g)
        li = sum(_int(o["li"]) for o in g)
        rows.append({"name": name, "copies": len(g), "scripts": scripts, "running": running,
                     "stopped": scripts - running, "li": li, "per_copy": scripts / len(g),
                     "per_li": scripts / li if li else None, "owners": len({o["owner"] for o in g})})
    rows.sort(key=lambda r: (-r["per_copy"], -r["scripts"], r["name"]))
    return rows


def cut_plan(objs, goal):
    """How many of the heaviest objects (by scripts) must go to remove `goal` scripts; None when all of them are not enough."""
    heavy = sorted(objs, key=lambda o: -_int(o["scripts"]))
    done = 0
    for k, o in enumerate(heavy, 1):
        done += _int(o["scripts"])
        if done >= goal:
            return {"objects": k, "scripts": done, "running": sum(_int(x["running"]) for x in heavy[:k])}
    return None


def coverage(scan, objs):
    cells = scan["cells"]
    state = {0: 0, 1: 0, 2: 0}
    for row in cells.values():
        state[min(2, _int(row["state"]))] += 1
    state[0] = CELLS - state[1] - state[2]
    covered = {}                              # 64 m height band -> squares that had all of it in the sensor
    top = -1
    for row in cells.values():
        for b in bands_of(row):
            covered[b] = covered.get(b, 0) + 1
            top = max(top, b)
    zs = [_int(o["z"]) for o in objs]
    in_band = {}
    for z in zs:
        in_band[max(0, z) // 64] = in_band.get(max(0, z) // 64, 0) + 1
    return {"state": state, "bands": covered, "top_band": top, "max_z": max(zs) if zs else None, "in_band": in_band}


def analyse(scan, target=None, cut=None, top=12):
    objs = list(scan["objects"].values())
    parcels = list(scan["parcels"].values())
    region = scan["region"] or {}
    scripts = sum(_int(o["scripts"]) for o in objs)
    running = sum(_int(o["running"]) for o in objs)
    li_seen = sum(_int(o["li"]) for o in objs)
    ratio, lo, hi = ratio_range(objs)
    by_parcel = {}
    for o in objs:
        p = by_parcel.setdefault(o.get("parcel_key", ""), [0, 0])
        p[0] += _int(o["scripts"])
        p[1] += _int(o["li"])
    rows, unseen_total = [], 0
    for p in parcels:
        s, l = by_parcel.get(p["parcel_key"], (0, 0))
        use, room = _int(p["li_total"]), _int(p["li_max"])
        unseen = max(0, use - l)
        unseen_total += unseen
        rows.append({"n": p["n"], "area": _int(p["area"]), "use": use, "room": room, "seen_li": l, "seen_scripts": s,
                     "unseen_li": unseen, "seen_share": (l / use if use else None)})
    rows.sort(key=lambda r: -r["unseen_li"])
    li_use = sum(r["use"] for r in rows)
    li_room = sum(r["room"] for r in rows)
    max_prims = _int(region.get("region_max_prims"))
    try:
        bonus = float(region.get("object_bonus") or 0)
    except ValueError:
        bonus = 0
    expected_room = round(max_prims * bonus) if max_prims and bonus else None
    missing_room = max(0, expected_room - li_room) if expected_room is not None else None
    fill = (li_use / li_room) if li_room else None
    extra_li = round(missing_room * fill) if missing_room and fill is not None else 0
    est = {}
    if ratio is not None:
        def total(r, with_missing):
            return round(scripts + (unseen_total + (extra_li if with_missing else 0)) * r)
        est = {"found": (total(lo if lo is not None else ratio, False), total(ratio, False),
                         total(hi if hi is not None else ratio, False)),
               "with_missing": (total(lo if lo is not None else ratio, True), total(ratio, True),
                                total(hi if hi is not None else ratio, True))}
    need = None
    if target:
        left = target - scripts
        for key, li in (("found", unseen_total), ("with_missing", unseen_total + extra_li)):
            if li > 0:
                need = need or {}
                need[key] = {"left": left, "li": li, "per_li": left / li,
                             "times_seen": (left / li / ratio) if ratio else None}
    sizes = [_int(p["rows"]) for p in scan["parts"]]
    return prepare({"objects": len(objs), "scripts": scripts, "running": running, "stopped": scripts - running,
            "li_seen": li_seen, "ratio": ratio, "ratio_low": lo, "ratio_high": hi, "parcels": rows,
            "li_use": li_use, "li_room": li_room, "unseen_li": unseen_total, "max_prims": max_prims, "bonus": bonus,
            "expected_room": expected_room, "missing_room": missing_room, "extra_li": extra_li, "fill": fill,
            "area_found": sum(r["area"] for r in rows), "estimate": est, "target": target, "need": need,
            "models": models(objs)[:top], "model_count": len({o["name"] for o in objs}),
            "cut": cut_plan(objs, cut) if cut else None, "cut_goal": cut, "coverage": coverage(scan, objs),
            "parts": len(scan["parts"]), "exports": len({(p["tag"], p["export"]) for p in scan["parts"]}),
            "repeated": scan["repeated"], "rows_read": sum(sizes), "incomplete": sum(1 for p in scan["parts"] if not p["complete"]),
            "problems": scan["problems"], "region": region}, scan)


def n(v, d=0):
    return "-" if v is None else ("{:,.%df}" % d).format(v).replace(",", "\u00a0")


def report_text(a):
    cov, reg = a["coverage"], a["region"]
    L = ["# Sim analyser report", "",
         "Private: it holds object names and positions. Hashes stand for owners, never names.", ""]
    L += ["## What was read", "",
          "- %d export(s) in %d part(s); %d part(s) seen twice were counted once; %d part(s) are cut off (no end line)." %
          (a["exports"], a["parts"], a["repeated"], a["incomplete"]),
          "- Object rows read %d, unique objects %d (%d repeats removed by object key)." %
          (a["rows_read"], a["objects"], max(0, a["rows_read"] - a["objects"])),
          "- Region type: %s." % (reg.get("product") or "unknown")]
    if a["problems"]:
        L.append("- %d line(s) could not be read (first: %s)." % (len(a["problems"]), a["problems"][0][:80]))
    L += ["", "## Seen (measured)", "",
          "| What | Number |", "|---|---|",
          "| Objects | %s |" % n(a["objects"]),
          "| Scripts | %s (%s running, %s stopped) |" % (n(a["scripts"]), n(a["running"]), n(a["stopped"])),
          "| Land impact | %s |" % n(a["li_seen"]),
          "| Scripts per land impact | %s |" % n(a["ratio"], 2)]
    if a["ratio_low"] is not None:
        L.append("| Range for that ratio (squares drawn again, 5 to 95 %%) | %s to %s |" % (n(a["ratio_low"], 2), n(a["ratio_high"], 2)))
    L.append("")
    L += ["## Where the rest may be", "",
          "- Parcels found: %d, %s m2 of the region's %s m2. Land impact in use there: %s of room %s." %
          (len(a["parcels"]), n(a["area_found"]), n(REGION_AREA), n(a["li_use"]), n(a["li_room"])),
          "- Land impact in use on found parcels that the HUD did not see an object for: **%s**." % n(a["unseen_li"])]
    if a["expected_room"] is not None:
        L.append("- The region should have room for about %s land impact (region_max_prims %s x object bonus %s, the "
                 "rule of Linden Lab's knowledge base article \"Managing parcel objects\"). Room found: %s. "
                 "**Room not found: %s** (parcels the HUD did not find)." %
                 (n(a["expected_room"]), n(a["max_prims"]), n(a["bonus"], 2), n(a["li_room"]), n(a["missing_room"])))
    else:
        L.append("- The region's land impact room could not be checked: the export has no region_max_prims or bonus.")
    L.append("")
    e = a["estimate"]
    if e:
        L += ["## Estimate of all scripts in objects (an estimate, not a count)", "",
              "Built on one assumption: the land impact nobody saw holds as many scripts per land impact as the part "
              "that was seen (range above). Scripts worn on avatars are not in it.", "",
              "| Scenario | Low | Middle | High |", "|---|---|---|---|",
              "| Seen, plus unseen land impact on found parcels | %s | %s | %s |" % tuple(n(v) for v in e["found"])]
        if a["missing_room"]:
            L.append("| ...and parcels not found filled like the found ones (%s %% full, %s land impact more) | %s | %s | %s |" %
                     (n((a["fill"] or 0) * 100), n(a["extra_li"]), *[n(v) for v in e["with_missing"]]))
        L.append("")
    if a["need"]:
        L += ["## What the rest must hold to reach %s scripts" % n(a["target"]), ""]
        for key, txt in (("found", "unseen land impact on found parcels"), ("with_missing", "that and the parcels not found")):
            r = a["need"].get(key)
            if r and r["left"] <= 0:
                L.append("- The %s scripts seen already reach the target." % n(a["scripts"]))
                break
            if r:
                L.append("- For %s: %s scripts must sit in %s land impact = **%s per land impact**%s." %
                         (txt, n(r["left"]), n(r["li"]), n(r["per_li"], 2),
                          ", %sx what was seen" % n(r["times_seen"], 1) if r["times_seen"] else ""))
        L.append("")
    L += ["## Coverage", "",
          "- Squares of 32 m: %d scanned whole, %d scanned but full (more objects can hide), %d never scanned of %d." %
          (cov["state"][1], cov["state"][2], cov["state"][0], CELLS)]
    if cov["top_band"] >= 0:
        L.append("- Highest 64 m height band that was inside the sensor: %d (up to %d m). Highest object seen: %s m." %
                 (cov["top_band"], 64 * cov["top_band"] + 64, n(cov["max_z"])))
    else:
        L.append("- No height was scanned (no coverage lines).")
    L.append("- Everything above that is unmeasured, the sky included.")
    L.append("")
    if a["parcels"]:
        L += ["## Parcels with the most land impact not seen", "",
              "| Parcel | Area m2 | In use | Room | Seen | Seen share | Seen scripts |", "|---|---|---|---|---|---|---|"]
        for r in a["parcels"][:10]:
            L.append("| %s | %s | %s | %s | %s | %s | %s |" % (r["n"], n(r["area"]), n(r["use"]), n(r["room"]), n(r["seen_li"]),
                                                       "-" if r["seen_share"] is None else "%.0f %%" % (r["seen_share"] * 100),
                                                       n(r["seen_scripts"])))
        L.append("")
    L += ["## Gain per removal: models with the most scripts per copy", "",
          "Taking one copy away saves its scripts (running or stopped: whether stopped scripts count against a region's "
          "limit is not known).", "",
          "| Model | Copies | Scripts per copy | Scripts in all | Running | Stopped | Per land impact | Owners |", "|---|---|---|---|---|---|---|---|"]
    for m in a["models"]:
        L.append("| %s | %d | %s | %s | %s | %s | %s | %d |" % (m["name"].replace("|", "/"), m["copies"], n(m["per_copy"], 1), n(m["scripts"]),
                                                       n(m["running"]), n(m["stopped"]), n(m["per_li"], 1), m["owners"]))
    L.append("")
    if a["cut_goal"]:
        c = a["cut"]
        L.append("To remove %s scripts, take away the heaviest objects first: %s." % (
            n(a["cut_goal"]), "**%s objects** (%s scripts, %s running)" % (n(c["objects"]), n(c["scripts"]), n(c["running"]))
            if c else "all that was seen is not enough (%s scripts)" % n(a["scripts"])))
        L.append("")
    return "\n".join(L)


CSS = """:root{--bg:#fff;--fg:#1b1b1f;--mute:#5b5b66;--line:#c9c9d1;--acc:#5b3bd6;--warn:#b25b00}
@media (prefers-color-scheme:dark){:root{--bg:#16161a;--fg:#ececf1;--mute:#a4a4b0;--line:#3a3a44;--acc:#a28bff;--warn:#ffb454}}
body{font:15px/1.5 system-ui,sans-serif;background:var(--bg);color:var(--fg);margin:2rem auto;max-width:60rem;padding:0 1rem}
h1,h2{font-weight:600}svg{max-width:100%;height:auto}.mute{color:var(--mute)}
table{border-collapse:collapse}td,th{border:1px solid var(--line);padding:.2rem .6rem;text-align:right}th:first-child,td:first-child{text-align:left}
.key span{display:inline-block;margin-right:1.2rem}.sw{display:inline-block;width:1.1rem;height:1.1rem;vertical-align:middle;border:1px solid var(--line);margin-right:.3rem}"""


def map_html(a):
    """A page with no script and no outside file: the 8 x 8 map of 32 m squares, coloured by scripts seen, and the heights."""
    cov = a["coverage"]
    scale, size = 2, 512
    cell_px = 32 * scale
    seen = a["_cells"]                                    # square -> scripts seen in it (set by prepare)
    most = max(seen.values(), default=0) or 1
    svg = ['<svg viewBox="-34 -10 %d %d" role="img" aria-labelledby="mt md" xmlns="http://www.w3.org/2000/svg">' % (size + 44, size + 46),
           "<title id=\"mt\">Coverage map of the region</title>",
           '<desc id="md">%d squares scanned whole, %d scanned but full, %d never scanned. Darker squares hold more scripts.</desc>' %
           (cov["state"][1], cov["state"][2], cov["state"][0]),
           '<defs><pattern id="h" width="8" height="8" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
           '<line x1="0" y1="0" x2="0" y2="8" stroke="var(--line)" stroke-width="2"/></pattern></defs>']
    for c in range(CELLS):
        x, y = (c % 8) * cell_px, size - (c // 8 + 1) * cell_px
        st = a["_state"].get(c, 0)
        s = seen.get(c, 0)
        label = "square %d (x %d-%d m, y %d-%d m): %s, %s scripts seen" % (
            c, (c % 8) * 32, (c % 8) * 32 + 32, (c // 8) * 32, (c // 8) * 32 + 32,
            ("never scanned", "scanned whole", "scanned, full")[st], n(s))
        svg.append('<g><title>%s</title>' % html.escape(label))
        if st == 0:
            svg.append('<rect x="%d" y="%d" width="%d" height="%d" fill="url(#h)" stroke="var(--line)"/>' % (x, y, cell_px, cell_px))
        else:
            op = 0.08 + 0.85 * math.sqrt(s / most)
            svg.append('<rect x="%d" y="%d" width="%d" height="%d" fill="var(--acc)" fill-opacity="%.2f" stroke="var(--line)"%s/>' % (
                x, y, cell_px, cell_px, op, ' stroke-dasharray="6 3" style="stroke:var(--warn);stroke-width:2"' if st == 2 else ""))
        svg.append("</g>")
    for o in a["_objects"]:
        svg.append('<circle cx="%.1f" cy="%.1f" r="1.4" fill="var(--fg)" fill-opacity="0.55"/>' % (
            min(255, max(0, _int(o["x"]))) * scale, size - min(255, max(0, _int(o["y"]))) * scale))
    for m in range(0, 257, 64):
        svg.append('<text x="%d" y="%d" font-size="11" fill="var(--mute)" text-anchor="middle">%d</text>' % (m * scale, size + 14, m))
        svg.append('<text x="-6" y="%d" font-size="11" fill="var(--mute)" text-anchor="end">%d</text>' % (size - m * scale + 4, m))
    svg.append("</svg>")
    top = max(8, min(64, cov["top_band"] + 2))
    bw, bh = 24, 14
    bars = ['<svg viewBox="0 0 560 %d" role="img" aria-label="Squares covered per 64 metre height band">' % (top * bh + 26)]
    for b in range(top):
        cnt, objs = cov["bands"].get(b, 0), cov["in_band"].get(b, 0)
        y = b * bh + 18
        bars.append('<g><title>%s</title><text x="0" y="%d" font-size="11" fill="var(--mute)">%d-%d m</text>'
                    '<rect x="90" y="%d" width="%d" height="%d" fill="var(--acc)"/>'
                    '<rect x="90" y="%d" width="%d" height="%d" fill="none" stroke="var(--line)"/>'
                    '<text x="%d" y="%d" font-size="11" fill="var(--fg)">%d of %d squares, %d objects</text></g>' % (
                        html.escape("%d-%d m: %d of %d squares covered, %d objects seen" % (64 * b, 64 * b + 64, cnt, CELLS, objs)),
                        y + 11, 64 * b, 64 * b + 64, y, cnt * 4, bh - 3, y, CELLS * 4, bh - 3, 90 + CELLS * 4 + 8, y + 10, cnt, CELLS, objs))
    bars.append("</svg>")
    est = a["estimate"].get("found")
    head = ("%s objects, %s scripts, %s land impact seen; %s land impact in use was not seen." %
            (n(a["objects"]), n(a["scripts"]), n(a["li_seen"]), n(a["unseen_li"])))
    return ("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>Sim analyser coverage map</title><style>%s</style></head><body><h1>Where the region was measured</h1>"
            "<p class=\"mute\">Drawn from the Sim analyser's export. It has positions only: no names of avatars or regions. Keep it private.</p>"
            "<p>%s%s</p>%s<p class=\"key\"><span><i class=\"sw\" style=\"background:var(--acc)\"></i>scanned: darker = more scripts</span>"
            "<span><i class=\"sw\" style=\"background:repeating-linear-gradient(45deg,var(--line) 0 2px,transparent 2px 6px)\"></i>never scanned</span>"
            "<span><i class=\"sw\" style=\"border:2px dashed var(--warn)\"></i>scanned but full: more can hide</span>"
            "<span>dots = objects (x east, y north, metres)</span></p>"
            "<h2>Heights</h2><p>Bars show how many of the %d squares had a 64 m band all inside the sensor. Anything above the last bar was never scanned"
            " (highest object seen: %s m).</p>%s<p class=\"mute\">Parcel borders are not in the export, so the map shows 32 m squares, not parcels.</p>"
            "</body></html>\n") % (CSS, html.escape(head),
                                    html.escape(" Estimate for all scripts in objects: %s to %s (middle %s)." % (n(est[0]), n(est[2]), n(est[1]))) if est else "",
                                    "".join(svg), CELLS, n(cov["max_z"]), "".join(bars))


def prepare(a, scan):
    """Adds what the map needs: the scripts seen in every square, the state of every square, the objects."""
    seen = {}
    for o in scan["objects"].values():
        seen[cell_of(o)] = seen.get(cell_of(o), 0) + _int(o["scripts"])
    a["_cells"] = seen
    a["_state"] = {_int(c): min(2, _int(r["state"])) for c, r in scan["cells"].items()}
    a["_objects"] = list(scan["objects"].values())
    return a
