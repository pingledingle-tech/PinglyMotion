#!/usr/bin/env python3
"""Checks a pose that a user shares for the shared pose library (WP-30, issue 20).

A shared pose is a BVH file plus the text of the sharing form (a GitHub issue). This script reads both
and gives one verdict, with plain reasons:

  OK            every check passed; the project owner still reads the pose before it is added
  NEEDS A LOOK  something the script cannot judge (unknown joints, a web link, text that looks like
                instructions to an AI, a tag that is not in the list); the owner decides
  REFUSED       the pose cannot go in (Second Life would not load it, it is too long or too big,
                the CC0 box is not ticked, it is already in the library, the name is missing)

It also prints the library entry the pose would get (source "community", CC0 1.0) with --json. It never
changes library/index.json or copies a file: adding a pose stays a step the owner takes by hand
(docs/packages/WP-30-shared-pose-library.md, task 3).

The checks of the BVH file are those of tools/check_sl_bvh.py (Second Life's uploader rules).
The text checks are a help, not a guarantee: the owner reads every pose (issue 20, "Rules").

Usage:
  pose_submission.py POSE.bvh --form ISSUE_BODY.md [--issue N] [--json]
  pose_submission.py POSE.bvh --name "Kneel and bow" --description "..." --tags kneel,calm --cc0 [--credit NAME]
Exit code: 0 for OK, 2 for NEEDS A LOOK, 1 for REFUSED (and for a usage error).

Licensed under the GNU General Public License version 2 or later.
"""

import argparse
import hashlib
import json
import os
import re
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))

import check_sl_bvh  # noqa: E402  (tools/check_sl_bvh.py: Second Life's BVH rules)

INDEX = os.path.join(ROOT, "library", "index.json")

OK = "OK"
LOOK = "NEEDS A LOOK"
REFUSED = "REFUSED"
EXIT = {OK: 0, LOOK: 2, REFUSED: 1}

MAX_BVH_BYTES = 2_000_000      # a BVH this big is far over Second Life's 250,000-byte .anim limit
MAX_NAME = 60
MAX_DESCRIPTION = 300
MAX_CREDIT = 60
MAX_TAGS = 6

SOURCE = "community"
LICENCE = "CC0 1.0"

# The labels of the sharing form (.github/ISSUE_TEMPLATE/share_a_pose.yml, WP-30 task 2).
# GitHub writes an issue form as "### <label>" followed by the answer.
FORM_LABELS = {
    "name": "Pose name",
    "description": "Short description",
    "tags": "Tags",
    "credit": "Credit (optional)",
    "licence": "Licence",
}
CC0_BOX = "my own work"   # words of the CC0 checkbox; a ticked box is "- [X] ..." in the issue

# Personal data the text must not hold (the form asks for none; an issue is public).
PERSONAL = [
    (re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}"), "an email address"),
    (re.compile(r"(https?://|www\.)", re.I), "a web link"),
    (re.compile(r"\bResident\b"), "what looks like a Second Life account name (\"Resident\")"),
    (re.compile(r"(^|\s)@[A-Za-z0-9_-]{2,}"), "an @name"),
    (re.compile(r"\+?\d[\d ()-]{7,}\d"), "what looks like a phone number"),
]

# Text that tries to give an AI assistant instructions (prompt injection). Pose names and texts end
# up in files assistants read, so such text is never added without the owner reading it.
INSTRUCTIONS = [
    re.compile(p, re.I) for p in (
        r"\bignore\b.{0,40}\b(instruction|rule|above|previous|earlier|prompt)s?\b",
        r"\bdisregard\b",
        r"\bsystem\s+prompt\b",
        r"\byou\s+(are|must|should|will)\b",
        r"\b(assistant|chatgpt|claude|gemini|copilot|llm)\b",
        r"\b(run|execute)\s+(this|the following|a)?\s*(command|script|code)\b",
        r"<\s*/?\s*(script|system|instructions?|prompt)\b",
        r"```",
        r"\{\{|\}\}",
        r"\b(curl|wget|powershell|bash|sudo)\b",
    )
]


class Result:
    def __init__(self):
        self.refused = []
        self.look = []
        self.notes = []
        self.entry = None

    @property
    def verdict(self):
        if self.refused:
            return REFUSED
        if self.look:
            return LOOK
        return OK

    def as_dict(self):
        return {"verdict": self.verdict, "refused": self.refused, "needs_a_look": self.look,
                "notes": self.notes, "entry": self.entry}


# ------------------------------------------------------------------ the form

def parse_form(text):
    """The answers of a GitHub issue form: {field: answer}, with "_No response_" as empty."""
    sections = {}
    current = None
    for line in text.replace("\r\n", "\n").split("\n"):
        m = re.match(r"^###\s+(.*?)\s*$", line)
        if m:
            current = m.group(1)
            sections[current] = []
            continue
        if current is not None:
            sections[current].append(line)
    answers = {}
    for key, label in FORM_LABELS.items():
        body = "\n".join(sections.get(label, [])).strip()
        if body == "_No response_":
            body = ""
        answers[key] = body
    licence = answers.pop("licence")
    answers["cc0"] = any(
        re.match(r"^\s*-\s*\[[xX]\]", line) and CC0_BOX in line.lower() for line in licence.split("\n"))
    return answers


def split_tags(text):
    return [t for t in (w.strip().lower() for w in re.split(r"[,\n;]+", text or "")) if t]


# ------------------------------------------------------------------ the checks

def load_skeleton_support():
    """SL joint name -> "base" or "extended" (Bento), from tools/firestorm/avatar_skeleton.xml."""
    support = {}
    for bone in ET.parse(check_sl_bvh.SKELETON).getroot().iter("bone"):
        support[bone.get("name")] = bone.get("support", "base")
    return support


def slug(text):
    s = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return s[:40].strip("-") or "pose"


def check_text(result, answers):
    name = answers.get("name", "").strip()
    description = answers.get("description", "").strip()
    credit = answers.get("credit", "").strip()

    if not name:
        result.refused.append("the pose has no name")
    elif len(name) > MAX_NAME:
        result.refused.append("the name has %d characters; at most %d" % (len(name), MAX_NAME))
    if len(description) > MAX_DESCRIPTION:
        result.refused.append("the description has %d characters; at most %d" % (len(description), MAX_DESCRIPTION))
    if len(credit) > MAX_CREDIT:
        result.refused.append("the credit has %d characters; at most %d" % (len(credit), MAX_CREDIT))
    if not answers.get("cc0"):
        result.refused.append("the CC0 box is not ticked: the pose must be the contributor's own work, given as CC0")

    for label, text in (("name", name), ("description", description), ("credit", credit)):
        for pattern, what in PERSONAL:
            if pattern.search(text):
                result.look.append("the %s holds %s; personal data stays out of the library" % (label, what))
        for pattern in INSTRUCTIONS:
            if pattern.search(text):
                result.look.append("the %s has text that looks like instructions to an AI assistant (%r)"
                                   % (label, pattern.search(text).group(0)))
                break
        if any(ord(ch) < 32 and ch not in "\n\t" for ch in text):
            result.look.append("the %s holds control characters" % label)


def check_tags(result, tags, vocabulary):
    kept = []
    for tag in tags:
        if tag in vocabulary:
            if tag not in kept:
                kept.append(tag)
        else:
            result.look.append("the tag %r is not in the library's tag list; it is left out" % tag)
    if len(kept) > MAX_TAGS:
        result.notes.append("only the first %d tags are kept" % MAX_TAGS)
        kept = kept[:MAX_TAGS]
    if not kept:
        result.notes.append("no tag from the library's tag list; the owner may add some")
    return kept


def check_bvh(result, path, index):
    """Second Life's rules for the BVH file; returns facts for the entry, or None when refused."""
    try:
        size = os.path.getsize(path)
    except OSError as e:
        result.refused.append("the BVH file cannot be read (%s)" % e.strerror)
        return None
    if size > MAX_BVH_BYTES:
        result.refused.append("the BVH file has %d bytes; at most %d" % (size, MAX_BVH_BYTES))
        return None
    with open(path, "rb") as f:
        data = f.read()
    try:
        data.decode("ascii")
    except UnicodeDecodeError:
        result.refused.append("the BVH file holds characters that are not plain text (ASCII)")
        return None

    sha = hashlib.sha256(data).hexdigest()
    for clip in index.get("clips", []):
        if clip.get("sha256") == sha:
            result.refused.append("this exact file is already in the library (%s)" % clip.get("id"))
            return None

    aliases = check_sl_bvh.load_aliases()
    try:
        joints, frames, frame_time, duration = check_sl_bvh.load(path, aliases)
    except check_sl_bvh.LoadError as e:
        result.refused.append("Second Life would not load the BVH file: %s" % e)
        return None
    except (OSError, ValueError, IndexError) as e:
        result.refused.append("the BVH file cannot be read (%s)" % e)
        return None

    if frames < 2:
        result.refused.append("the BVH file has %d frame(s); Second Life needs a reference frame and a pose" % frames)
        return None
    if frame_time <= 0:
        result.refused.append("the frame time is %g; it must be above 0" % frame_time)
        return None
    if duration > check_sl_bvh.MAX_ANIM_DURATION:
        result.refused.append("it lasts %.1f s; Second Life allows at most %.0f s"
                              % (duration, check_sl_bvh.MAX_ANIM_DURATION))
        return None

    moving = check_sl_bvh.animated_joints(joints, aliases)
    if not moving:
        result.refused.append("no joint moves away from frame 0, so Second Life would play nothing")
        return None

    unknown = [j.name for j in joints if j.name not in aliases]
    if unknown:
        shown = ", ".join(n[:30] for n in unknown[:8]) + (" ..." if len(unknown) > 8 else "")
        result.look.append("Second Life ignores %d joint name(s) it does not know: %s" % (len(unknown), shown))

    support = load_skeleton_support()
    known = [aliases[j.name] for j in joints if j.name in aliases]
    bento = any(support.get(n) == "extended" for n in known)
    fps = round(1.0 / frame_time)
    return {
        "skeleton": "sl-bento" if bento else "sl-classic",
        "joints": len(known),
        "frames": frames,
        "fps": fps,
        "duration_s": round((frames - 1) * frame_time, 2),
        "bytes": size,
        "sha256": sha,
        "moving": len(moving),
    }


def build_entry(answers, tags, facts, index, issue=None):
    taken = {c.get("id") for c in index.get("clips", [])}
    base = "community-" + slug(answers["name"])
    clip_id, n = base, 2
    while clip_id in taken:
        clip_id = "%s-%d" % (base, n)
        n += 1
    credit = answers.get("credit", "").strip()
    return {
        "id": clip_id,
        "name": answers["name"].strip(),
        "description": answers.get("description", "").strip(),
        "tags": tags,
        "source": SOURCE,
        "licence": LICENCE,
        "credit": ("Pose shared by %s, CC0 1.0." % credit) if credit else "Pose shared by a PinglyMotion user, CC0 1.0.",
        "origin": ("Shared pose, issue %d" % issue) if issue else "Shared pose",
        "skeleton": facts["skeleton"],
        "joints": facts["joints"],
        "frames": facts["frames"],
        "fps": facts["fps"],
        "duration_s": facts["duration_s"],
        "file": "community/%s.bvh" % clip_id.replace("community-", "community_", 1),
        "bytes": facts["bytes"],
        "sha256": facts["sha256"],
    }


def check(bvh_path, answers, index, issue=None):
    result = Result()
    check_text(result, answers)
    tags = check_tags(result, split_tags(answers.get("tags", "")), set(index.get("tag_vocabulary", [])))
    facts = check_bvh(result, bvh_path, index)
    if facts:
        result.notes.append("%d joints, %d frames, %.2f s, %d joints move"
                            % (facts["joints"], facts["frames"], facts["duration_s"], facts["moving"]))
    if facts and not result.refused:
        result.entry = build_entry(answers, tags, facts, index, issue)
    return result


# ------------------------------------------------------------------ command line

def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("bvh", help="the shared BVH file")
    parser.add_argument("--form", help="the issue text of the sharing form (a file)")
    parser.add_argument("--issue", type=int, help="the issue number, for the entry's origin")
    parser.add_argument("--name", default="")
    parser.add_argument("--description", default="")
    parser.add_argument("--tags", default="")
    parser.add_argument("--credit", default="")
    parser.add_argument("--cc0", action="store_true", help="the contributor gave the pose as CC0")
    parser.add_argument("--index", default=INDEX, help=argparse.SUPPRESS)
    parser.add_argument("--json", action="store_true", help="print the verdict and the entry as JSON")
    args = parser.parse_args(argv)

    if args.form:
        try:
            with open(args.form, encoding="utf-8") as f:
                answers = parse_form(f.read())
        except (OSError, UnicodeDecodeError) as e:
            print("cannot read the form text: %s" % e, file=sys.stderr)
            return 1
    else:
        answers = {"name": args.name, "description": args.description, "tags": args.tags,
                   "credit": args.credit, "cc0": args.cc0}
    with open(args.index, encoding="utf-8") as f:
        index = json.load(f)

    result = check(args.bvh, answers, index, args.issue)
    if args.json:
        print(json.dumps(result.as_dict(), indent=1, ensure_ascii=True))
    else:
        print(result.verdict)
        for line in result.refused:
            print("  refused: " + line)
        for line in result.look:
            print("  look:    " + line)
        for line in result.notes:
            print("  note:    " + line)
        if result.entry:
            print("  entry:   %s -> library/%s" % (result.entry["id"], result.entry["file"]))
    return EXIT[result.verdict]


if __name__ == "__main__":
    sys.exit(main())
