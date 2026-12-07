#!/usr/bin/env python3
"""Keeps the translations of the program up to date (docs/TRANSLATION.md). Standard library only.

  python3 tools/translations.py status                 how many texts each language has done
  python3 tools/translations.py export ja > ja.tsv     the texts of one language that need a translation
  python3 tools/translations.py import ja ja.tsv       puts the translated lines back into the .ts file
  python3 tools/translations.py check                  placeholders, line breaks and & keys of every
                                                       finished translation; exit 1 on a problem

The export has one line per English text that has no finished translation, even when the same text
is used in many places:  <id> TAB <English text> TAB <empty>.  Fill in the third column and import
the file; every place that uses the text gets it. Line breaks are written \\n, a tab \\t and a
backslash \\\\. The id is made from the English text, so an old export still fits after the code
changed: a line whose text is gone is skipped and reported.

When the English texts change: `cmake --build <build folder> --target update_translations` (lupdate
marks the changed texts "unfinished" in every language), then export, translate and import again.

A text that has a plural form (numerus="yes") gets one form here: Japanese and Chinese have no
plural; a language with more forms needs Qt Linguist for those texts.
"""

import hashlib
import os
import re
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, ".."))
FOLDER = os.path.join(ROOT, "translations")
SOURCE = "en"   # the English source file: the list of every text, no translations

PLACEHOLDER = re.compile(r"%L?\d+|%n")
TAG = re.compile(r"</?([a-zA-Z][a-zA-Z0-9]*)[^>]*>")


def ts_path(code):
    return os.path.join(FOLDER, "pinglymotion_%s.ts" % code)


def languages():
    """The language codes with a file, the English source file left out."""
    result = []
    for name in sorted(os.listdir(FOLDER)):
        m = re.fullmatch(r"pinglymotion_([A-Za-z_]+)\.ts", name)
        if m and m.group(1) != SOURCE:
            result.append(m.group(1))
    return result


def text_id(source):
    return hashlib.sha1(source.encode("utf-8")).hexdigest()[:10]


def escape(text):
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "")


def unescape(text):
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c == "\\" and i + 1 < len(text):
            n = text[i + 1]
            out.append({"n": "\n", "t": "\t", "\\": "\\"}.get(n, "\\" + n))
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def messages(tree):
    for message in tree.iter("message"):
        yield message, message.findtext("source") or ""


def translation_text(message):
    """The finished translation of a message, or None."""
    t = message.find("translation")
    if t is None or t.get("type") in ("unfinished", "vanished", "obsolete"):
        return None
    if message.get("numerus") == "yes":
        forms = [f.text or "" for f in t.findall("numerusform")]
        return forms[0] if forms and forms[0] else None
    return t.text or None


def set_translation(message, text):
    t = message.find("translation")
    if t is None:
        t = ET.SubElement(message, "translation")
    for child in list(t):
        t.remove(child)
    t.attrib.pop("type", None)
    if message.get("numerus") == "yes":
        t.text = None
        form = ET.SubElement(t, "numerusform")
        form.text = text
    else:
        t.text = text


def load(code):
    path = ts_path(code)
    if not os.path.exists(path):
        sys.exit("No file %s: add the language to PINGLYMOTION_TS_FILES in src/CMakeLists.txt and run "
                 "the update_translations target (docs/TRANSLATION.md)." % os.path.relpath(path, ROOT))
    return ET.parse(path)


def xml_text(text):
    """Text as lupdate writes it: & < > and both quote marks as entities."""
    return (text or "").replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;") \
        .replace('"', "&quot;").replace("'", "&apos;")


def write_element(out, element, depth):
    """One element the way lupdate writes it: <context> at the left edge, 4 spaces per level below,
    an element without children on one line (also when it is empty: <a></a>, never <a/>)."""
    pad = "    " * depth
    attrs = "".join(' %s="%s"' % (k, xml_text(v)) for k, v in element.attrib.items())
    children = list(element)
    if not children:
        out.write("%s<%s%s>%s</%s>\n" % (pad, element.tag, attrs, xml_text(element.text), element.tag))
        return
    out.write("%s<%s%s>\n" % (pad, element.tag, attrs))
    for child in children:
        write_element(out, child, depth + 1)
    out.write("%s</%s>\n" % (pad, element.tag))


def save(tree, code):
    """Writes the file the way lupdate does, so its next run changes nothing."""
    root = tree.getroot()
    attrs = "".join(' %s="%s"' % (k, xml_text(v)) for k, v in root.attrib.items())
    with open(ts_path(code), "w", encoding="utf-8", newline="\n") as out:
        out.write('<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n<TS%s>\n' % attrs)
        for context in root:
            write_element(out, context, 0)
        out.write("</TS>\n")


def problems(source, translation):
    """What is wrong with a translation, as short English lines (empty when it is fine)."""
    found = []
    if sorted(PLACEHOLDER.findall(source)) != sorted(PLACEHOLDER.findall(translation)):
        found.append("placeholders differ (%s / %s)" % (" ".join(PLACEHOLDER.findall(source)) or "none",
                                                         " ".join(PLACEHOLDER.findall(translation)) or "none"))
    if source.count("\n") != translation.count("\n"):
        found.append("line breaks differ (%d / %d)" % (source.count("\n"), translation.count("\n")))
    # a Qt key letter is "&" before a letter ("&Open"); "&&" is a written "&", "& " is a word
    keys = lambda s: len(re.findall(r"(?<!&)&(?=[^\s&])(?![a-zA-Z#][a-zA-Z0-9]*;)", s))
    if keys(source) != keys(translation):
        found.append("& keys differ")
    if sorted(m.group(1).lower() for m in TAG.finditer(source)) != \
       sorted(m.group(1).lower() for m in TAG.finditer(translation)):
        found.append("HTML tags differ")
    return found


def cmd_status():
    total = sum(1 for _ in messages(load(SOURCE)))
    print("%d English texts" % total)
    for code in languages():
        tree = load(code)
        done = sum(1 for m, _ in messages(tree) if translation_text(m))
        print("%-6s %5d of %d done (%d%%)" % (code, done, total, 100 * done // max(total, 1)))
    return 0


def cmd_export(code, everything=False):
    tree = load(code)
    seen = set()
    out = sys.stdout
    for message, source in messages(tree):
        have = translation_text(message)
        if (have and not everything) or source in seen or not source.strip():
            continue
        seen.add(source)
        out.write("%s\t%s\t%s\n" % (text_id(source), escape(source), escape(have or "")))
    return 0


def cmd_import(code, path):
    tree = load(code)
    by_id = {}
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line.strip():
                continue
            parts = line.split("\t")
            if len(parts) < 3 or not parts[2].strip():
                continue
            by_id[parts[0]] = (number, unescape(parts[1]), unescape(parts[2]))
    used, bad = set(), 0
    for message, source in messages(tree):
        entry = by_id.get(text_id(source))
        if not entry or entry[1] != source:
            continue
        number, _, text = entry
        wrong = problems(source, text)
        if wrong:
            if number not in used:
                print("line %d: %s: %s" % (number, "; ".join(wrong), source[:60]), file=sys.stderr)
                bad += 1
            used.add(number)
            continue
        set_translation(message, text)
        used.add(number)
    skipped = [n for n, (number, _, _) in by_id.items() if number not in used]
    save(tree, code)
    print("%s: %d lines used, %d with a problem (not imported), %d no longer in the program"
          % (code, len(used) - bad, bad, len(skipped)))
    return 1 if bad else 0


def cmd_check():
    failed = 0
    for code in languages():
        for message, source in messages(load(code)):
            text = translation_text(message)
            if not text:
                continue
            for problem in problems(source, text):
                print("%s: %s: %s" % (code, problem, source[:70]))
                failed += 1
    print("check: %d problem(s)" % failed)
    return 1 if failed else 0


def main(argv):
    if len(argv) >= 1 and argv[0] == "status":
        return cmd_status()
    if len(argv) >= 2 and argv[0] == "export":
        return cmd_export(argv[1], "--all" in argv[2:])
    if len(argv) == 3 and argv[0] == "import":
        return cmd_import(argv[1], argv[2])
    if len(argv) == 1 and argv[0] == "check":
        return cmd_check()
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
