// slm_mem_glob_rot_50.lsl: memory test "glob_rot_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 rotation globals;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_rot_50";
integer RUNS = 20;
rotation gV0 = <0.0, 0.0, 0.0, 1.0>;
rotation gV1 = <1.0, 0.0, 0.0, 1.0>;
rotation gV2 = <2.0, 0.0, 0.0, 1.0>;
rotation gV3 = <3.0, 0.0, 0.0, 1.0>;
rotation gV4 = <4.0, 0.0, 0.0, 1.0>;
rotation gV5 = <5.0, 0.0, 0.0, 1.0>;
rotation gV6 = <6.0, 0.0, 0.0, 1.0>;
rotation gV7 = <7.0, 0.0, 0.0, 1.0>;
rotation gV8 = <8.0, 0.0, 0.0, 1.0>;
rotation gV9 = <9.0, 0.0, 0.0, 1.0>;
rotation gV10 = <10.0, 0.0, 0.0, 1.0>;
rotation gV11 = <11.0, 0.0, 0.0, 1.0>;
rotation gV12 = <12.0, 0.0, 0.0, 1.0>;
rotation gV13 = <13.0, 0.0, 0.0, 1.0>;
rotation gV14 = <14.0, 0.0, 0.0, 1.0>;
rotation gV15 = <15.0, 0.0, 0.0, 1.0>;
rotation gV16 = <16.0, 0.0, 0.0, 1.0>;
rotation gV17 = <17.0, 0.0, 0.0, 1.0>;
rotation gV18 = <18.0, 0.0, 0.0, 1.0>;
rotation gV19 = <19.0, 0.0, 0.0, 1.0>;
rotation gV20 = <20.0, 0.0, 0.0, 1.0>;
rotation gV21 = <21.0, 0.0, 0.0, 1.0>;
rotation gV22 = <22.0, 0.0, 0.0, 1.0>;
rotation gV23 = <23.0, 0.0, 0.0, 1.0>;
rotation gV24 = <24.0, 0.0, 0.0, 1.0>;
rotation gV25 = <25.0, 0.0, 0.0, 1.0>;
rotation gV26 = <26.0, 0.0, 0.0, 1.0>;
rotation gV27 = <27.0, 0.0, 0.0, 1.0>;
rotation gV28 = <28.0, 0.0, 0.0, 1.0>;
rotation gV29 = <29.0, 0.0, 0.0, 1.0>;
rotation gV30 = <30.0, 0.0, 0.0, 1.0>;
rotation gV31 = <31.0, 0.0, 0.0, 1.0>;
rotation gV32 = <32.0, 0.0, 0.0, 1.0>;
rotation gV33 = <33.0, 0.0, 0.0, 1.0>;
rotation gV34 = <34.0, 0.0, 0.0, 1.0>;
rotation gV35 = <35.0, 0.0, 0.0, 1.0>;
rotation gV36 = <36.0, 0.0, 0.0, 1.0>;
rotation gV37 = <37.0, 0.0, 0.0, 1.0>;
rotation gV38 = <38.0, 0.0, 0.0, 1.0>;
rotation gV39 = <39.0, 0.0, 0.0, 1.0>;
rotation gV40 = <40.0, 0.0, 0.0, 1.0>;
rotation gV41 = <41.0, 0.0, 0.0, 1.0>;
rotation gV42 = <42.0, 0.0, 0.0, 1.0>;
rotation gV43 = <43.0, 0.0, 0.0, 1.0>;
rotation gV44 = <44.0, 0.0, 0.0, 1.0>;
rotation gV45 = <45.0, 0.0, 0.0, 1.0>;
rotation gV46 = <46.0, 0.0, 0.0, 1.0>;
rotation gV47 = <47.0, 0.0, 0.0, 1.0>;
rotation gV48 = <48.0, 0.0, 0.0, 1.0>;
rotation gV49 = <49.0, 0.0, 0.0, 1.0>;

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
