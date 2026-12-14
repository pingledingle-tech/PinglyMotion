// slm_mem_glob_float_50.lsl: memory test "glob_float_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 float globals;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_float_50";
integer RUNS = 20;
float gV0 = 0.5;
float gV1 = 1.5;
float gV2 = 2.5;
float gV3 = 3.5;
float gV4 = 4.5;
float gV5 = 5.5;
float gV6 = 6.5;
float gV7 = 7.5;
float gV8 = 8.5;
float gV9 = 9.5;
float gV10 = 10.5;
float gV11 = 11.5;
float gV12 = 12.5;
float gV13 = 13.5;
float gV14 = 14.5;
float gV15 = 15.5;
float gV16 = 16.5;
float gV17 = 17.5;
float gV18 = 18.5;
float gV19 = 19.5;
float gV20 = 20.5;
float gV21 = 21.5;
float gV22 = 22.5;
float gV23 = 23.5;
float gV24 = 24.5;
float gV25 = 25.5;
float gV26 = 26.5;
float gV27 = 27.5;
float gV28 = 28.5;
float gV29 = 29.5;
float gV30 = 30.5;
float gV31 = 31.5;
float gV32 = 32.5;
float gV33 = 33.5;
float gV34 = 34.5;
float gV35 = 35.5;
float gV36 = 36.5;
float gV37 = 37.5;
float gV38 = 38.5;
float gV39 = 39.5;
float gV40 = 40.5;
float gV41 = 41.5;
float gV42 = 42.5;
float gV43 = 43.5;
float gV44 = 44.5;
float gV45 = 45.5;
float gV46 = 46.5;
float gV47 = 47.5;
float gV48 = 48.5;
float gV49 = 49.5;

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
