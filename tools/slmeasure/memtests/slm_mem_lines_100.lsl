// slm_mem_lines_100.lsl: memory test "lines_100" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 100 plain code lines (x = x + n;);
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "lines_100";
integer RUNS = 20;

integer x;
string s;

// runs after the measurement: it is here for its size
work()
{
    x = x + 0;
    x = x + 1;
    x = x + 2;
    x = x + 3;
    x = x + 4;
    x = x + 5;
    x = x + 6;
    x = x + 7;
    x = x + 8;
    x = x + 9;
    x = x + 10;
    x = x + 11;
    x = x + 12;
    x = x + 13;
    x = x + 14;
    x = x + 15;
    x = x + 16;
    x = x + 17;
    x = x + 18;
    x = x + 19;
    x = x + 20;
    x = x + 21;
    x = x + 22;
    x = x + 23;
    x = x + 24;
    x = x + 25;
    x = x + 26;
    x = x + 27;
    x = x + 28;
    x = x + 29;
    x = x + 30;
    x = x + 31;
    x = x + 32;
    x = x + 33;
    x = x + 34;
    x = x + 35;
    x = x + 36;
    x = x + 37;
    x = x + 38;
    x = x + 39;
    x = x + 40;
    x = x + 41;
    x = x + 42;
    x = x + 43;
    x = x + 44;
    x = x + 45;
    x = x + 46;
    x = x + 47;
    x = x + 48;
    x = x + 49;
    x = x + 50;
    x = x + 51;
    x = x + 52;
    x = x + 53;
    x = x + 54;
    x = x + 55;
    x = x + 56;
    x = x + 57;
    x = x + 58;
    x = x + 59;
    x = x + 60;
    x = x + 61;
    x = x + 62;
    x = x + 63;
    x = x + 64;
    x = x + 65;
    x = x + 66;
    x = x + 67;
    x = x + 68;
    x = x + 69;
    x = x + 70;
    x = x + 71;
    x = x + 72;
    x = x + 73;
    x = x + 74;
    x = x + 75;
    x = x + 76;
    x = x + 77;
    x = x + 78;
    x = x + 79;
    x = x + 80;
    x = x + 81;
    x = x + 82;
    x = x + 83;
    x = x + 84;
    x = x + 85;
    x = x + 86;
    x = x + 87;
    x = x + 88;
    x = x + 89;
    x = x + 90;
    x = x + 91;
    x = x + 92;
    x = x + 93;
    x = x + 94;
    x = x + 95;
    x = x + 96;
    x = x + 97;
    x = x + 98;
    x = x + 99;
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
