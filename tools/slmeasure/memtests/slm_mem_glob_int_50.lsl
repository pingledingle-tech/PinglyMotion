// slm_mem_glob_int_50.lsl: memory test "glob_int_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 integer globals;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_int_50";
integer RUNS = 20;
integer gV0 = 0;
integer gV1 = 1;
integer gV2 = 2;
integer gV3 = 3;
integer gV4 = 4;
integer gV5 = 5;
integer gV6 = 6;
integer gV7 = 7;
integer gV8 = 8;
integer gV9 = 9;
integer gV10 = 10;
integer gV11 = 11;
integer gV12 = 12;
integer gV13 = 13;
integer gV14 = 14;
integer gV15 = 15;
integer gV16 = 16;
integer gV17 = 17;
integer gV18 = 18;
integer gV19 = 19;
integer gV20 = 20;
integer gV21 = 21;
integer gV22 = 22;
integer gV23 = 23;
integer gV24 = 24;
integer gV25 = 25;
integer gV26 = 26;
integer gV27 = 27;
integer gV28 = 28;
integer gV29 = 29;
integer gV30 = 30;
integer gV31 = 31;
integer gV32 = 32;
integer gV33 = 33;
integer gV34 = 34;
integer gV35 = 35;
integer gV36 = 36;
integer gV37 = 37;
integer gV38 = 38;
integer gV39 = 39;
integer gV40 = 40;
integer gV41 = 41;
integer gV42 = 42;
integer gV43 = 43;
integer gV44 = 44;
integer gV45 = 45;
integer gV46 = 46;
integer gV47 = 47;
integer gV48 = 48;
integer gV49 = 49;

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
