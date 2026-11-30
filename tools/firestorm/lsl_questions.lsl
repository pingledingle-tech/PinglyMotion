// PinglyMotion, WP-08 part 5: LSL questions for Second Life (Firestorm or any viewer).
//
// What it does: you touch the object, it works out a list of small LSL questions (how a float becomes
// text, what an integer does when it overflows, how a string function cuts, how long a function waits,
// how long a message can be) and says the answers in local chat, one line each, in lines that start with
// "LSLREF|". Copy those chat lines and give them to the project: tools/firestorm/compare_lsl_chat.py runs
// THE SAME SCRIPT in the PinglyMotion sandbox and lists every answer that is not the same.
//
// Safety, in plain words:
//   - Questions only. It sends no money, no message and no email to anyone, rezzes, teleports and wears
//     nothing and changes nothing. The only side effect is one dialog box to you (to measure how long
//     llDialog waits): ignore it or press ok.
//   - If anything looks wrong: take the object off or delete it.
//   - No answer holds your name, a key or a place.
//
// How: make a box (Build > Create), open it, make a new script in Contents, delete everything in it,
// paste this file, Save. Open nearby chat. Touch the box and wait about 5 seconds until it says
// "LSLREF|# done". Copy the lines from nearby chat (select the chat text, Ctrl+C).
// Not tested in Second Life by the project (it cannot run a viewer); the first run is the test.

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

// a string of n letters "x"
string xs(integer n)
{
    string out = "";
    integer i;
    for (i = 0; i < n; ++i) out += "x";
    return out;
}

// seconds with one decimal, as text
string tenths(float seconds)
{
    return (string)(llRound(seconds * 10.0) / 10.0);
}

questions()
{
    // numbers as text
    say("float_0.1", (string)0.1);
    say("float_third", (string)(1.0 / 3.0));
    say("float_big", (string)1.0e20);
    say("float_small", (string)0.0000001);
    say("float_from_text", (string)((float)"1.5e2"));
    say("float_equal", (string)(0.1 + 0.2 == 0.3));
    say("pow", (string)llPow(2.0, 0.5));
    say("vector_text", (string)<1.0, 2.5, -3.0>);
    say("rotation_text", (string)ZERO_ROTATION);
    // integers
    say("int_add_overflow", (string)(2147483647 + 1));
    say("int_sub_overflow", (string)(-2147483647 - 2));
    say("int_mul_overflow", (string)(65536 * 65536));
    say("int_from_hex", (string)((integer)"0x10"));
    say("int_from_junk", (string)((integer)"12abc"));
    say("int_from_float", (string)((integer)3.99) + "," + (string)((integer)-3.99));
    say("int_divide", (string)(-7 / 2) + "," + (string)(7 / 2));
    say("int_modulo", (string)(7 % 3) + "," + (string)(-7 % 3));
    say("round", (string)llRound(2.5) + "," + (string)llRound(-2.5) + "," + (string)llRound(3.5));
    say("floor_ceil", (string)llFloor(-0.5) + "," + (string)llCeil(-0.5));
    // text
    say("substring_negative", llGetSubString("hello", -3, -1));
    say("substring_swapped", llGetSubString("hello", 3, 1));
    say("delete_negative", llDeleteSubString("hello", -2, -1));
    say("insert", llInsertString("hello", 2, "XX"));
    say("index_missing", (string)llSubStringIndex("hello", "z"));
    say("length_utf8", (string)llStringLength("æøå") + "," + (string)llStringLength("a"));
    say("to_upper", llToUpper("abc xyz"));
    say("md5", llMD5String("a", 0));
    say("base64", llStringToBase64("PinglyMotion"));
    say("escape", llEscapeURL("a b/c"));
    // lists
    say("list_csv", llList2CSV([1, 2.5, "a", <1.0, 2.0, 3.0>]));
    say("list_float_text", llList2String([0.1], 0));
    say("list_dump", llDumpList2String([1, 2.0, "x"], "-"));
    say("list_find_missing", (string)llListFindList([1, 2, 3], [4]));
    say("list_insert_negative", llList2CSV(llListInsertList([1, 2, 3], [9], -1)));
    say("list_sort", llList2CSV(llListSort([3, 1, 2], 1, TRUE)));
    say("parse_drops_empty", (string)llGetListLength(llParseString2List("a,,b", [","], [])) + "," + (string)llGetListLength(llParseStringKeepNulls("a,,b", [","], [])));
    // how long a message can be: the received line is measured by the converter
    llOwnerSay("LSLREF|long_1022|" + xs(1022 - 17));
    llOwnerSay("LSLREF|long_1023|" + xs(1023 - 17));
    llOwnerSay("LSLREF|long_1024|" + xs(1024 - 17));
    llOwnerSay("LSLREF|long_1025|" + xs(1025 - 17));
    llOwnerSay("LSLREF|long_2000|" + xs(2000 - 17));
    // how long a function makes the script wait (seconds, one decimal)
    float t = llGetTime();
    llSleep(0.5);
    say("wait_sleep_0.5", tenths(llGetTime() - t));
    t = llGetTime();
    llDialog(llGetOwner(), "LSL question test: ignore this dialog", ["ok"], -5173);
    say("wait_dialog", tenths(llGetTime() - t));
    say("#", "done");
}

default
{
    state_entry()
    {
        llOwnerSay("LSL questions ready: touch to start");
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        questions();
    }
}
