#!/usr/bin/env python3
"""The crawl's world snapshot copies every part of the state (WP-08 task 39).

Sandbox::restoreFrom, Interpreter::restoreFrom, RlvWorld::restoreFrom, RlvState::copyStateFrom and RlvRelay::restoreFrom
list the members they copy. A member added to one of these classes later and not copied would make a run from the
snapshot differ from a fresh run (the crawler then falls back to fresh runs, slower). This test reads the class
definitions and fails when a data member is neither copied nor named on the function's "kept:" line.

Licensed under the GNU General Public License version 2 or later."""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DECL = re.compile(r"^\s+(?!return\b|using\b|friend\b|static\b)[A-Za-z_][\w:<>,\s\*&]*?[\s\*&](m_\w+)\s*(?:\[[^\]]*\])?\s*(?:=[^;]*|\{[^;]*\})?;\s*$")


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def class_body(text, start):
    i = text.index(start)
    return text[i:text.index("\n};", i)]


def members(body):
    names = []
    for line in body.splitlines():
        code = line.split("//")[0]
        m = DECL.match(code)
        if m and "(" not in code.split(m.group(1))[0]:
            names.append(m.group(1))
    return names


def function_body(text, signature):
    i = text.index(signature)
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[j:k + 1]
    raise ValueError(signature)


failures = []
CASES = [
    ("Interpreter", "src/scriptlab/lsl/interp.h", "class Interpreter\n", "src/scriptlab/lsl/interp.cpp", "void Interpreter::restoreFrom("),
    ("Sandbox", "src/scriptlab/lsl/sandbox.h", "class Sandbox\n", "src/scriptlab/lsl/sandbox_snapshot.cpp", "bool Sandbox::restoreFrom("),
    ("RlvWorld", "src/scriptlab/lsl/rlvworld.h", "class RlvWorld", "src/scriptlab/lsl/rlvworld.h", "void restoreFrom(const RlvWorld& other)"),
    ("RlvState", "src/scriptlab/rlvstate.h", "class RlvState", "src/scriptlab/rlvstate.h", "void copyStateFrom(const RlvState& other)"),
    ("RlvRelay", "src/scriptlab/lsl/relay.h", "class RlvRelay", "src/scriptlab/lsl/relay.h", "void restoreFrom(const RlvRelay& other)"),
]
for name, header, start, source, signature in CASES:
    declared = members(class_body(read(header), start))
    if len(declared) < 4:
        failures.append("%s: found only %d members; the test no longer reads the class" % (name, len(declared)))
    body = function_body(read(source), signature)
    kept = re.search(r"// kept: ([^\n(]*)", body)
    kept = kept.group(1).split() if kept else []
    body = re.sub(r"//[^\n]*", "", body)
    for m in declared:
        if m not in kept and not re.search(r"\b%s\s*=|\b%s\[i\]\s*=|\b%s(?:->|\.)\w*restoreFrom|\b%s\.copyStateFrom" % (m, m, m, m), body):
            failures.append("%s::%s is not copied by %s and not on its \"kept:\" line" % (name, m, signature.strip()))

# the slot fields of the sandbox, and the world of one object, which holds only references back
sandbox = read("src/scriptlab/lsl/sandbox.h")
slot = sandbox[sandbox.index("    struct Slot\n"):]
slot = slot[:slot.index("\n    };")]
restore = function_body(read("src/scriptlab/lsl/sandbox_snapshot.cpp"), "bool Sandbox::restoreFrom(")
for line in slot.splitlines():
    m = re.match(r"^\s+[\w:<>,\s]+?\s(\w+)\s*(?:=[^;]*)?;", line.split("//")[0])
    if m and m.group(1) not in ("script", "world", "interp") and "a.%s = b.%s;" % (m.group(1), m.group(1)) not in restore:
        failures.append("Sandbox::Slot::%s is not copied by Sandbox::restoreFrom" % m.group(1))
object_world = class_body(read("src/scriptlab/lsl/sandbox_internal.h"), "class ObjectWorld")
if sorted(members(object_world)) != ["m_sandbox", "m_slot"]:
    failures.append("ObjectWorld has members besides m_sandbox and m_slot (%s): copy them in Sandbox::restoreFrom" % ", ".join(members(object_world)))
world = function_body(read("src/scriptlab/lsl/world.h"), "void restoreFrom(const World& other)")
if "World::operator=(other)" not in world:
    failures.append("World::restoreFrom no longer copies the whole world")

if failures:
    print("FAIL:\n- " + "\n- ".join(failures))
    sys.exit(1)
print("PASS test_snapshot_members")
