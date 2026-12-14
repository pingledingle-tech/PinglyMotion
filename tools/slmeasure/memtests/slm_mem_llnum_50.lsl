// slm_mem_llnum_50.lsl: memory test "llnum_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 lines that call an ll function with a number;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "llnum_50";
integer RUNS = 20;

integer x;
string s;

// runs after the measurement: it is here for its size
work()
{
    x = llAbs(x - 0);
    x = llAbs(x - 1);
    x = llAbs(x - 2);
    x = llAbs(x - 3);
    x = llAbs(x - 4);
    x = llAbs(x - 5);
    x = llAbs(x - 6);
    x = llAbs(x - 7);
    x = llAbs(x - 8);
    x = llAbs(x - 9);
    x = llAbs(x - 10);
    x = llAbs(x - 11);
    x = llAbs(x - 12);
    x = llAbs(x - 13);
    x = llAbs(x - 14);
    x = llAbs(x - 15);
    x = llAbs(x - 16);
    x = llAbs(x - 17);
    x = llAbs(x - 18);
    x = llAbs(x - 19);
    x = llAbs(x - 20);
    x = llAbs(x - 21);
    x = llAbs(x - 22);
    x = llAbs(x - 23);
    x = llAbs(x - 24);
    x = llAbs(x - 25);
    x = llAbs(x - 26);
    x = llAbs(x - 27);
    x = llAbs(x - 28);
    x = llAbs(x - 29);
    x = llAbs(x - 30);
    x = llAbs(x - 31);
    x = llAbs(x - 32);
    x = llAbs(x - 33);
    x = llAbs(x - 34);
    x = llAbs(x - 35);
    x = llAbs(x - 36);
    x = llAbs(x - 37);
    x = llAbs(x - 38);
    x = llAbs(x - 39);
    x = llAbs(x - 40);
    x = llAbs(x - 41);
    x = llAbs(x - 42);
    x = llAbs(x - 43);
    x = llAbs(x - 44);
    x = llAbs(x - 45);
    x = llAbs(x - 46);
    x = llAbs(x - 47);
    x = llAbs(x - 48);
    x = llAbs(x - 49);
}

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
        work();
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
