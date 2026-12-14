// slm_mem_glob_key_50.lsl: memory test "glob_key_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 key globals;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_key_50";
integer RUNS = 20;
key gV0 = "00000000-0000-4000-8000-000000000000";
key gV1 = "00000000-0000-4000-8000-000000000001";
key gV2 = "00000000-0000-4000-8000-000000000002";
key gV3 = "00000000-0000-4000-8000-000000000003";
key gV4 = "00000000-0000-4000-8000-000000000004";
key gV5 = "00000000-0000-4000-8000-000000000005";
key gV6 = "00000000-0000-4000-8000-000000000006";
key gV7 = "00000000-0000-4000-8000-000000000007";
key gV8 = "00000000-0000-4000-8000-000000000008";
key gV9 = "00000000-0000-4000-8000-000000000009";
key gV10 = "00000000-0000-4000-8000-000000000010";
key gV11 = "00000000-0000-4000-8000-000000000011";
key gV12 = "00000000-0000-4000-8000-000000000012";
key gV13 = "00000000-0000-4000-8000-000000000013";
key gV14 = "00000000-0000-4000-8000-000000000014";
key gV15 = "00000000-0000-4000-8000-000000000015";
key gV16 = "00000000-0000-4000-8000-000000000016";
key gV17 = "00000000-0000-4000-8000-000000000017";
key gV18 = "00000000-0000-4000-8000-000000000018";
key gV19 = "00000000-0000-4000-8000-000000000019";
key gV20 = "00000000-0000-4000-8000-000000000020";
key gV21 = "00000000-0000-4000-8000-000000000021";
key gV22 = "00000000-0000-4000-8000-000000000022";
key gV23 = "00000000-0000-4000-8000-000000000023";
key gV24 = "00000000-0000-4000-8000-000000000024";
key gV25 = "00000000-0000-4000-8000-000000000025";
key gV26 = "00000000-0000-4000-8000-000000000026";
key gV27 = "00000000-0000-4000-8000-000000000027";
key gV28 = "00000000-0000-4000-8000-000000000028";
key gV29 = "00000000-0000-4000-8000-000000000029";
key gV30 = "00000000-0000-4000-8000-000000000030";
key gV31 = "00000000-0000-4000-8000-000000000031";
key gV32 = "00000000-0000-4000-8000-000000000032";
key gV33 = "00000000-0000-4000-8000-000000000033";
key gV34 = "00000000-0000-4000-8000-000000000034";
key gV35 = "00000000-0000-4000-8000-000000000035";
key gV36 = "00000000-0000-4000-8000-000000000036";
key gV37 = "00000000-0000-4000-8000-000000000037";
key gV38 = "00000000-0000-4000-8000-000000000038";
key gV39 = "00000000-0000-4000-8000-000000000039";
key gV40 = "00000000-0000-4000-8000-000000000040";
key gV41 = "00000000-0000-4000-8000-000000000041";
key gV42 = "00000000-0000-4000-8000-000000000042";
key gV43 = "00000000-0000-4000-8000-000000000043";
key gV44 = "00000000-0000-4000-8000-000000000044";
key gV45 = "00000000-0000-4000-8000-000000000045";
key gV46 = "00000000-0000-4000-8000-000000000046";
key gV47 = "00000000-0000-4000-8000-000000000047";
key gV48 = "00000000-0000-4000-8000-000000000048";
key gV49 = "00000000-0000-4000-8000-000000000049";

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
