// slm_mem_glob_list_50.lsl: memory test "glob_list_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 list globals of three items;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_list_50";
integer RUNS = 20;
list gV0 = [0, 1.5, "a"];
list gV1 = [1, 1.5, "a"];
list gV2 = [2, 1.5, "a"];
list gV3 = [3, 1.5, "a"];
list gV4 = [4, 1.5, "a"];
list gV5 = [5, 1.5, "a"];
list gV6 = [6, 1.5, "a"];
list gV7 = [7, 1.5, "a"];
list gV8 = [8, 1.5, "a"];
list gV9 = [9, 1.5, "a"];
list gV10 = [10, 1.5, "a"];
list gV11 = [11, 1.5, "a"];
list gV12 = [12, 1.5, "a"];
list gV13 = [13, 1.5, "a"];
list gV14 = [14, 1.5, "a"];
list gV15 = [15, 1.5, "a"];
list gV16 = [16, 1.5, "a"];
list gV17 = [17, 1.5, "a"];
list gV18 = [18, 1.5, "a"];
list gV19 = [19, 1.5, "a"];
list gV20 = [20, 1.5, "a"];
list gV21 = [21, 1.5, "a"];
list gV22 = [22, 1.5, "a"];
list gV23 = [23, 1.5, "a"];
list gV24 = [24, 1.5, "a"];
list gV25 = [25, 1.5, "a"];
list gV26 = [26, 1.5, "a"];
list gV27 = [27, 1.5, "a"];
list gV28 = [28, 1.5, "a"];
list gV29 = [29, 1.5, "a"];
list gV30 = [30, 1.5, "a"];
list gV31 = [31, 1.5, "a"];
list gV32 = [32, 1.5, "a"];
list gV33 = [33, 1.5, "a"];
list gV34 = [34, 1.5, "a"];
list gV35 = [35, 1.5, "a"];
list gV36 = [36, 1.5, "a"];
list gV37 = [37, 1.5, "a"];
list gV38 = [38, 1.5, "a"];
list gV39 = [39, 1.5, "a"];
list gV40 = [40, 1.5, "a"];
list gV41 = [41, 1.5, "a"];
list gV42 = [42, 1.5, "a"];
list gV43 = [43, 1.5, "a"];
list gV44 = [44, 1.5, "a"];
list gV45 = [45, 1.5, "a"];
list gV46 = [46, 1.5, "a"];
list gV47 = [47, 1.5, "a"];
list gV48 = [48, 1.5, "a"];
list gV49 = [49, 1.5, "a"];

// the memory in use from inside a function
integer probe()
{
    return llGetUsedMemory();
}

// one measurement more in the result of this test: used at the start / used inside probe() / free
keep(string where, integer most)
{
    integer used = llGetUsedMemory();
    integer inner = probe();
    integer free = llGetFreeMemory();
    string k = "slm" + where + ":" + NAME;
    list p = llParseStringKeepNulls(llLinksetDataRead(k), ["|"], []);
    integer runs = (integer)llList2String(p, 1);
    if (runs >= most) return;
    string vals = llList2String(p, 2);
    if (vals != "") vals += ";";
    vals = NAME + "|" + (string)(runs + 1) + "|" + vals + (string)used + "/" + (string)inner + "/" + (string)free;
    llLinksetDataWrite(k, vals);
    if (where == "m" && runs + 1 < most) llSetTimerEvent(1.0);
    else if (where == "m") llOwnerSay("SLM|M|memtest|" + vals);
}

default
{
    state_entry()
    {
        keep("m", RUNS);
    }

    timer()
    {
        llResetScript();
    }

    changed(integer change)
    {
        if (change & (CHANGED_REGION | CHANGED_TELEPORT)) keep("x", RUNS);
    }
}
