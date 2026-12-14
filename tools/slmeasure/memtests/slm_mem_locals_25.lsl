// slm_mem_locals_25.lsl: memory test "locals_25" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 25 local integers, measured inside the function;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "locals_25";
integer RUNS = 20;

// the memory in use from inside a function
integer probe()
{
    integer l0 = 0;
    integer l1 = 1;
    integer l2 = 2;
    integer l3 = 3;
    integer l4 = 4;
    integer l5 = 5;
    integer l6 = 6;
    integer l7 = 7;
    integer l8 = 8;
    integer l9 = 9;
    integer l10 = 10;
    integer l11 = 11;
    integer l12 = 12;
    integer l13 = 13;
    integer l14 = 14;
    integer l15 = 15;
    integer l16 = 16;
    integer l17 = 17;
    integer l18 = 18;
    integer l19 = 19;
    integer l20 = 20;
    integer l21 = 21;
    integer l22 = 22;
    integer l23 = 23;
    integer l24 = 24;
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
