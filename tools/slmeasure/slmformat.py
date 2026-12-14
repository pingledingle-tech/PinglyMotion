"""The SL measure line and CSV format (tools/slmeasure/FORMAT.md), for every tool that reads it.

    from slmformat import FIELDS, KINDS, FLAGS, MEM_FIELDS, parse_lines, parse_extra

parse_lines(text, default_tag) takes a saved chat log, a pasted dump or a CSV file of rows and returns
(rows, memtests, raw): rows are dicts with "tag" and every name of FIELDS, memtests are dicts with the names of
MEM_FIELDS except "date", and raw are the SLM lines alone (never the rest of the chat).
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


