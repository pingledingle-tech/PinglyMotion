// slm_mem_func_50.lsl: memory test "func_50" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds 50 small user functions;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "func_50";
integer RUNS = 20;

integer f0(integer a)
{
    return a + 0;
}

integer f1(integer a)
{
    return a + 1;
}

integer f2(integer a)
{
    return a + 2;
}

integer f3(integer a)
{
    return a + 3;
}

integer f4(integer a)
{
    return a + 4;
}

integer f5(integer a)
{
    return a + 5;
}

integer f6(integer a)
{
    return a + 6;
}

integer f7(integer a)
{
    return a + 7;
}

integer f8(integer a)
{
    return a + 8;
}

integer f9(integer a)
{
    return a + 9;
}

integer f10(integer a)
{
    return a + 10;
}

integer f11(integer a)
{
    return a + 11;
}

integer f12(integer a)
{
    return a + 12;
}

integer f13(integer a)
{
    return a + 13;
}

integer f14(integer a)
{
    return a + 14;
}

integer f15(integer a)
{
    return a + 15;
}

integer f16(integer a)
{
    return a + 16;
}

integer f17(integer a)
{
    return a + 17;
}

integer f18(integer a)
{
    return a + 18;
}

integer f19(integer a)
{
    return a + 19;
}

integer f20(integer a)
{
    return a + 20;
}

integer f21(integer a)
{
    return a + 21;
}

integer f22(integer a)
{
    return a + 22;
}

integer f23(integer a)
{
    return a + 23;
}

integer f24(integer a)
{
    return a + 24;
}

integer f25(integer a)
{
    return a + 25;
}

integer f26(integer a)
{
    return a + 26;
}

integer f27(integer a)
{
    return a + 27;
}

integer f28(integer a)
{
    return a + 28;
}

integer f29(integer a)
{
    return a + 29;
}

integer f30(integer a)
{
    return a + 30;
}

integer f31(integer a)
{
    return a + 31;
}

integer f32(integer a)
{
    return a + 32;
}

integer f33(integer a)
{
    return a + 33;
}

integer f34(integer a)
{
    return a + 34;
}

integer f35(integer a)
{
    return a + 35;
}

integer f36(integer a)
{
    return a + 36;
}

integer f37(integer a)
{
    return a + 37;
}

integer f38(integer a)
{
    return a + 38;
}

integer f39(integer a)
{
    return a + 39;
}

integer f40(integer a)
{
    return a + 40;
}

integer f41(integer a)
{
    return a + 41;
}

integer f42(integer a)
{
    return a + 42;
}

integer f43(integer a)
{
    return a + 43;
}

integer f44(integer a)
{
    return a + 44;
}

integer f45(integer a)
{
    return a + 45;
}

integer f46(integer a)
{
    return a + 46;
}

integer f47(integer a)
{
    return a + 47;
}

integer f48(integer a)
{
    return a + 48;
}

integer f49(integer a)
{
    return a + 49;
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
