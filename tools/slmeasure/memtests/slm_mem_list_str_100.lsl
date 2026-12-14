// slm_mem_list_str_100.lsl: memory test "list_str_100" of the SL measure kit (tools/slmeasure/README.md).
// Made by tools/slmeasure/gen_memtests.py: do not change it by hand. It holds one list literal of 100 short strings;
// compare it with slm_mem_empty.lsl. Put it in one object with slm_logger.lsl and read the result with /9 dump.
// Licensed under the GNU General Public License version 2 or later.

string NAME = "list_str_100";
integer RUNS = 20;
list gItems = ["i0", "i1", "i2", "i3", "i4", "i5", "i6", "i7", "i8", "i9", "i10", "i11", "i12", "i13", "i14", "i15", "i16", "i17", "i18", "i19", "i20", "i21", "i22", "i23", "i24", "i25", "i26", "i27", "i28", "i29", "i30", "i31", "i32", "i33", "i34", "i35", "i36", "i37", "i38", "i39", "i40", "i41", "i42", "i43", "i44", "i45", "i46", "i47", "i48", "i49", "i50", "i51", "i52", "i53", "i54", "i55", "i56", "i57", "i58", "i59", "i60", "i61", "i62", "i63", "i64", "i65", "i66", "i67", "i68", "i69", "i70", "i71", "i72", "i73", "i74", "i75", "i76", "i77", "i78", "i79", "i80", "i81", "i82", "i83", "i84", "i85", "i86", "i87", "i88", "i89", "i90", "i91", "i92", "i93", "i94", "i95", "i96", "i97", "i98", "i99"];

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
