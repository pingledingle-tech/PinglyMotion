// slm_mem_llstr_50.lsl: memory test "llstr_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 lines that call an ll function with a string;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "llstr_50";
integer RUNS = 20;

integer x;
string s;

// runs after the measurement: it is here for its size
work()
{
    s = llToUpper(s + "0");
    s = llToUpper(s + "1");
    s = llToUpper(s + "2");
    s = llToUpper(s + "3");
    s = llToUpper(s + "4");
    s = llToUpper(s + "5");
    s = llToUpper(s + "6");
    s = llToUpper(s + "7");
    s = llToUpper(s + "8");
    s = llToUpper(s + "9");
    s = llToUpper(s + "10");
    s = llToUpper(s + "11");
    s = llToUpper(s + "12");
    s = llToUpper(s + "13");
    s = llToUpper(s + "14");
    s = llToUpper(s + "15");
    s = llToUpper(s + "16");
    s = llToUpper(s + "17");
    s = llToUpper(s + "18");
    s = llToUpper(s + "19");
    s = llToUpper(s + "20");
    s = llToUpper(s + "21");
    s = llToUpper(s + "22");
    s = llToUpper(s + "23");
    s = llToUpper(s + "24");
    s = llToUpper(s + "25");
    s = llToUpper(s + "26");
    s = llToUpper(s + "27");
    s = llToUpper(s + "28");
    s = llToUpper(s + "29");
    s = llToUpper(s + "30");
    s = llToUpper(s + "31");
    s = llToUpper(s + "32");
    s = llToUpper(s + "33");
    s = llToUpper(s + "34");
    s = llToUpper(s + "35");
    s = llToUpper(s + "36");
    s = llToUpper(s + "37");
    s = llToUpper(s + "38");
    s = llToUpper(s + "39");
    s = llToUpper(s + "40");
    s = llToUpper(s + "41");
    s = llToUpper(s + "42");
    s = llToUpper(s + "43");
    s = llToUpper(s + "44");
    s = llToUpper(s + "45");
    s = llToUpper(s + "46");
    s = llToUpper(s + "47");
    s = llToUpper(s + "48");
    s = llToUpper(s + "49");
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
