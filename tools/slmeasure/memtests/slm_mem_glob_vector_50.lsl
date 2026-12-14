// slm_mem_glob_vector_50.lsl: memory test "glob_vector_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 vector globals;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "glob_vector_50";
integer RUNS = 20;
vector gV0 = <0.0, 1.0, 2.0>;
vector gV1 = <1.0, 1.0, 2.0>;
vector gV2 = <2.0, 1.0, 2.0>;
vector gV3 = <3.0, 1.0, 2.0>;
vector gV4 = <4.0, 1.0, 2.0>;
vector gV5 = <5.0, 1.0, 2.0>;
vector gV6 = <6.0, 1.0, 2.0>;
vector gV7 = <7.0, 1.0, 2.0>;
vector gV8 = <8.0, 1.0, 2.0>;
vector gV9 = <9.0, 1.0, 2.0>;
vector gV10 = <10.0, 1.0, 2.0>;
vector gV11 = <11.0, 1.0, 2.0>;
vector gV12 = <12.0, 1.0, 2.0>;
vector gV13 = <13.0, 1.0, 2.0>;
vector gV14 = <14.0, 1.0, 2.0>;
vector gV15 = <15.0, 1.0, 2.0>;
vector gV16 = <16.0, 1.0, 2.0>;
vector gV17 = <17.0, 1.0, 2.0>;
vector gV18 = <18.0, 1.0, 2.0>;
vector gV19 = <19.0, 1.0, 2.0>;
vector gV20 = <20.0, 1.0, 2.0>;
vector gV21 = <21.0, 1.0, 2.0>;
vector gV22 = <22.0, 1.0, 2.0>;
vector gV23 = <23.0, 1.0, 2.0>;
vector gV24 = <24.0, 1.0, 2.0>;
vector gV25 = <25.0, 1.0, 2.0>;
vector gV26 = <26.0, 1.0, 2.0>;
vector gV27 = <27.0, 1.0, 2.0>;
vector gV28 = <28.0, 1.0, 2.0>;
vector gV29 = <29.0, 1.0, 2.0>;
vector gV30 = <30.0, 1.0, 2.0>;
vector gV31 = <31.0, 1.0, 2.0>;
vector gV32 = <32.0, 1.0, 2.0>;
vector gV33 = <33.0, 1.0, 2.0>;
vector gV34 = <34.0, 1.0, 2.0>;
vector gV35 = <35.0, 1.0, 2.0>;
vector gV36 = <36.0, 1.0, 2.0>;
vector gV37 = <37.0, 1.0, 2.0>;
vector gV38 = <38.0, 1.0, 2.0>;
vector gV39 = <39.0, 1.0, 2.0>;
vector gV40 = <40.0, 1.0, 2.0>;
vector gV41 = <41.0, 1.0, 2.0>;
vector gV42 = <42.0, 1.0, 2.0>;
vector gV43 = <43.0, 1.0, 2.0>;
vector gV44 = <44.0, 1.0, 2.0>;
vector gV45 = <45.0, 1.0, 2.0>;
vector gV46 = <46.0, 1.0, 2.0>;
vector gV47 = <47.0, 1.0, 2.0>;
vector gV48 = <48.0, 1.0, 2.0>;
vector gV49 = <49.0, 1.0, 2.0>;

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
