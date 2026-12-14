// slm_mem_glob_string_50.lsl: memory test "glob_string_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 string globals of 4 characters;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_string_50";
integer RUNS = 20;
string gV0 = "s000";
string gV1 = "s001";
string gV2 = "s002";
string gV3 = "s003";
string gV4 = "s004";
string gV5 = "s005";
string gV6 = "s006";
string gV7 = "s007";
string gV8 = "s008";
string gV9 = "s009";
string gV10 = "s010";
string gV11 = "s011";
string gV12 = "s012";
string gV13 = "s013";
string gV14 = "s014";
string gV15 = "s015";
string gV16 = "s016";
string gV17 = "s017";
string gV18 = "s018";
string gV19 = "s019";
string gV20 = "s020";
string gV21 = "s021";
string gV22 = "s022";
string gV23 = "s023";
string gV24 = "s024";
string gV25 = "s025";
string gV26 = "s026";
string gV27 = "s027";
string gV28 = "s028";
string gV29 = "s029";
string gV30 = "s030";
string gV31 = "s031";
string gV32 = "s032";
string gV33 = "s033";
string gV34 = "s034";
string gV35 = "s035";
string gV36 = "s036";
string gV37 = "s037";
string gV38 = "s038";
string gV39 = "s039";
string gV40 = "s040";
string gV41 = "s041";
string gV42 = "s042";
string gV43 = "s043";
string gV44 = "s044";
string gV45 = "s045";
string gV46 = "s046";
string gV47 = "s047";
string gV48 = "s048";
string gV49 = "s049";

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
