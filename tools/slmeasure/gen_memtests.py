#!/usr/bin/env python3
"""Makes the fixed A/B memory test scripts of the SL measure kit (tools/slmeasure/README.md).

Every script is the same small measuring frame plus one kind of code in a known amount: globals of one type,
user functions, calls of ll functions with numbers or strings, plain code lines, local variables, long strings
and lists. Compared with slm_mem_empty.lsl (the frame alone), the difference is what that code costs in
Second Life. Each script measures itself 20 times (it resets itself in between) and once more after every
region crossing, and keeps the numbers in the object's Linkset Data, where slm_logger.lsl prints them with
`/9 dump`.

    python3 tools/slmeasure/gen_memtests.py            write tools/slmeasure/memtests/ and its test file
    python3 tools/slmeasure/gen_memtests.py --check    exit 1 when the files there are not what it makes
    python3 tools/slmeasure/gen_memtests.py --list     the tests, one per line: name, family, size

Licensed under the GNU General Public License version 2 or later."""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "memtests")
RUNS = 20

# name, family, size, what it holds
TESTS = [
    ("empty", "empty", 0, "only the measuring frame: the A of every A/B pair"),
    ("glob_int_50", "glob_int", 50, "50 integer globals"),
    ("glob_float_50", "glob_float", 50, "50 float globals"),
    ("glob_string_50", "glob_string", 50, "50 string globals of 4 characters"),
    ("glob_key_50", "glob_key", 50, "50 key globals"),
    ("glob_vector_50", "glob_vector", 50, "50 vector globals"),
    ("glob_rot_50", "glob_rot", 50, "50 rotation globals"),
    ("glob_list_50", "glob_list", 50, "50 list globals of three items"),
    ("func_50", "func", 50, "50 small user functions"),
    ("llnum_50", "llnum", 50, "50 lines that call an ll function with a number"),
    ("llstr_50", "llstr", 50, "50 lines that call an ll function with a string"),
    ("lines_100", "lines", 100, "100 plain code lines (x = x + n;)"),
    ("locals_1", "locals", 1, "1 local integer, measured inside the function"),
    ("locals_12", "locals", 12, "12 local integers, measured inside the function"),
    ("locals_13", "locals", 13, "13 local integers, measured inside the function"),
    ("locals_24", "locals", 24, "24 local integers, measured inside the function"),
    ("locals_25", "locals", 25, "25 local integers, measured inside the function"),
    ("string_1000", "string", 1000, "one string literal of 1000 characters"),
    ("string_4000", "string", 4000, "one string literal of 4000 characters"),
    ("list_int_100", "list_int", 100, "one list literal of 100 integers"),
    ("list_str_100", "list_str", 100, "one list literal of 100 short strings"),
    ("heap_list_100", "heap_list", 100, "a list of 100 integers built while running, measured inside the function"),
    ("heap_str_1000", "heap_str", 1000, "a string of 1000 characters built while running, measured inside the function"),
]


def body(family, n):
    """The globals, the functions and the inside of probe() for one test."""
    g, funcs, inner, work = [], [], [], []
    if family == "glob_int":
        g = ["integer gV%d = %d;" % (i, i) for i in range(n)]
    elif family == "glob_float":
        g = ["float gV%d = %d.5;" % (i, i) for i in range(n)]
    elif family == "glob_string":
        g = ['string gV%d = "s%03d";' % (i, i) for i in range(n)]
    elif family == "glob_key":
        g = ['key gV%d = "00000000-0000-4000-8000-%012d";' % (i, i) for i in range(n)]
    elif family == "glob_vector":
        g = ["vector gV%d = <%d.0, 1.0, 2.0>;" % (i, i) for i in range(n)]
    elif family == "glob_rot":
        g = ["rotation gV%d = <%d.0, 0.0, 0.0, 1.0>;" % (i, i) for i in range(n)]
    elif family == "glob_list":
        g = ['list gV%d = [%d, 1.5, "a"];' % (i, i) for i in range(n)]
    elif family == "func":
        funcs = ["integer f%d(integer a)\n{\n    return a + %d;\n}\n" % (i, i) for i in range(n)]
    elif family == "llnum":
        work = ["    x = llAbs(x - %d);" % i for i in range(n)]
    elif family == "llstr":
        work = ['    s = llToUpper(s + "%d");' % i for i in range(n)]
    elif family == "lines":
        work = ["    x = x + %d;" % i for i in range(n)]
    elif family == "locals":
        inner = ["    integer l%d = %d;" % (i, i) for i in range(n)]
    elif family == "string":
        g = ['string gText = "%s";' % ("abcdefghij" * (n // 10))]
    elif family == "list_int":
        g = ["list gItems = [%s];" % ", ".join(str(i) for i in range(n))]
    elif family == "list_str":
        g = ["list gItems = [%s];" % ", ".join('"i%d"' % i for i in range(n))]
    elif family == "heap_list":
        inner = ["    list l;", "    integer i;", "    for (i = 0; i < %d; ++i) l += i;" % n]
    elif family == "heap_str":
        inner = ["    string t;", "    integer i;", "    for (i = 0; i < %d; ++i) t += \"abcdefghij\";" % (n // 10)]
    return g, funcs, inner, work


def script(name, family, n, what):
    g, funcs, inner, work = body(family, n)
    lines = [
        "// slm_mem_%s.lsl: memory test \"%s\" of the SL measure kit (tools/slmeasure/README.md)." % (name, name),
        "// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds %s;" % what,
        "// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.",
        "// Licensed under the GNU General Public License version 2 or later.",
        "",
        'string NAME = "%s";' % name,
        "integer RUNS = %d;" % RUNS,
    ]
    lines += g
    lines.append("")
    for f in funcs:
        lines.append(f)
    if work:
        lines += ["integer x;", "string s;", "", "// runs after the measurement: it is here for its size", "work()", "{"] + work + ["}", ""]
    lines += ["// the memory in use from inside a function", "integer probe()", "{"] + inner + [
        "    return llGetUsedMemory();",
        "}",
        "",
        "// one measurement more in the result of this test: used at the start / used inside probe() / free",
        "keep(string where, integer most)",
        "{",
        "    integer used = llGetUsedMemory();",
        "    integer inner = probe();",
        "    integer free = llGetFreeMemory();",
        '    string k = "slm" + where + ":" + NAME;',
        '    list p = llParseStringKeepNulls(llLinksetDataRead(k), ["|"], []);',
        "    integer runs = (integer)llList2String(p, 1);",
        "    if (runs >= most) return;",
        "    string vals = llList2String(p, 2);",
        '    if (vals != "") vals += ";";',
        '    vals = NAME + "|" + (string)(runs + 1) + "|" + vals + (string)used + "/" + (string)inner + "/" + (string)free;',
        "    llLinksetDataWrite(k, vals);",
        '    if (where == "m" && runs + 1 < most) llSetTimerEvent(1.0);',
        '    else if (where == "m") llOwnerSay("SLM|M|memtest|" + vals);',
        "}",
        "",
        "default",
        "{",
        "    state_entry()",
        "    {",
    ]
    lines.append('        keep("m", RUNS);')
    if work:
        lines.append("        work();")
    lines += [
        "    }",
        "",
        "    timer()",
        "    {",
        "        llResetScript();",
        "    }",
        "",
        "    changed(integer change)",
        "    {",
        '        if (change & (CHANGED_REGION | CHANGED_TELEPORT)) keep("x", RUNS);',
        "    }",
        "}",
        "",
    ]
    return "\n".join(lines)


def test_file():
    """One test file that runs every memory test in one object, with a region crossing at the end."""
    return {
        "note": "Made by tools/slmeasure/gen_memtests.py. Every memory test measures itself %d times (it resets itself "
                "in between), says its result once, and adds one measurement after a region crossing. The numbers are "
                "the sandbox's estimate, not Second Life's." % RUNS,
        "seconds": RUNS + 15,
        "objects": [{
            "name": "Memory tests",
            "scripts": [{"name": "slm_logger", "file": "../slm_logger.lsl"}]
                       + [{"name": "slm_mem_" + t[0], "file": "slm_mem_%s.lsl" % t[0]} for t in TESTS],
        }],
        "inputs": [{"at": RUNS + 10, "type": "changed", "object": "Memory tests", "change": "region"},
                   {"at": RUNS + 12, "channel": 9, "text": "dump"}],
        "expect": [{"said": "SLM|M|memtest|%s|%d|" % (t[0], RUNS)} for t in TESTS]
                  + [{"said": "SLM|X|Memory tests|%s|1|" % t[0]} for t in TESTS]
                  + [{"said": "SLM|M|Memory tests|%s|%d|" % (t[0], RUNS)} for t in TESTS]
                  + [{"no_errors": True}],
    }


def files():
    out = {"slm_mem_%s.lsl" % t[0]: script(*t) for t in TESTS}
    out["memtests.pinglytest.json"] = json.dumps(test_file(), indent=1) + "\n"
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--check", action="store_true", help="only check that the files are current")
    ap.add_argument("--list", action="store_true", help="list the tests")
    args = ap.parse_args()
    if args.list:
        for name, family, n, _ in TESTS:
            print("%s\t%s\t%d" % (name, family, n))
        return 0
    want = files()
    if args.check:
        bad = []
        for name, text in sorted(want.items()):
            path = os.path.join(OUT, name)
            if not os.path.isfile(path) or open(path, encoding="utf-8").read() != text:
                bad.append(name)
        extra = sorted(set(n for n in os.listdir(OUT) if n.startswith("slm_mem_")) - set(want)) if os.path.isdir(OUT) else []
        for name in bad + extra:
            print("not current: tools/slmeasure/memtests/%s (run python3 tools/slmeasure/gen_memtests.py)" % name)
        return 1 if bad or extra else 0
    os.makedirs(OUT, exist_ok=True)
    for name in os.listdir(OUT):
        if name.startswith("slm_mem_") and name not in want:
            os.remove(os.path.join(OUT, name))
    for name, text in want.items():
        with open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print("wrote %d files to tools/slmeasure/memtests/" % len(want))
    return 0


if __name__ == "__main__":
    sys.exit(main())
