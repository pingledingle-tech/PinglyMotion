// PinglyMotion, WP-08 part 5: RLV questions with TWO worn objects, for Firestorm (or any RLV viewer).
//
// The one-object script (rlv_questions.lsl) cannot ask what happens when two objects hold restrictions.
// This script is the FIRST object; rlv_two_objects_helper.lsl goes in a SECOND object. Wear both. Touch the
// first one; it asks the questions one by one, sends the lines marked "object second" through the second
// object, and says the questions and answers in local chat in lines that start with "RLVREF|". Copy those
// lines and give them to the project: tools/firestorm/chat_to_rlvref.py turns them into a reference file.
//
// Safety, in plain words:
//   - Questions only. It never sends money, teleports, sits, wears or takes off anything, and sends no
//     message to anyone. The only things either object sets are the two restrictions that hide hover text
//     (@showhovertextworld, @showhovertexthud) and a notification on channel 2222; both objects send @clear
//     at the start, after every case and at the end, and when they are taken off or reset.
//   - The two objects talk to each other on one private channel, and the second object only obeys objects
//     that belong to the same owner, and only lines that start with "@".
//   - If anything looks wrong: take the objects off, or type @clear in the RLV console, or relog.
//
// How: RLV must be on. Wear both objects (one script in each). Open nearby chat. Touch the FIRST object and
// wait about a minute until it says "RLVREF|# done". Not tested in Second Life by the project yet.
// A second avatar is not part of this script: what one avatar's objects do to another needs a second person.

list LINES = [
    "case status_all_objects",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @getstatusall=2222",
    "case status_own_object_only",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @showhovertexthud=n",
    "send @getstatus=2222",
    "case clear_all_of_one_object",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @showhovertexthud=n",
    "object first",
    "send @clear",
    "send @getstatusall=2222",
    "case same_restriction_lift_one",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @showhovertextworld=n",
    "object first",
    "send @showhovertextworld=y",
    "send @getstatusall=2222",
    "case status_all_two_holders_separator",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @showhovertexthud=n",
    "send @getstatusall:;|=2222",
    "case clear_filter_other_object",
    "object first",
    "send @showhovertextworld=n",
    "object second",
    "send @showhovertexthud=n",
    "send @clear=world",
    "send @getstatusall=2222",
    "case notify_hears_other_object",
    "object first",
    "send @notify:2222=add",
    "object second",
    "send @showhovertextworld=n",
    "send @showhovertextworld=y",
    "case notify_both_objects",
    "object first",
    "send @notify:2222=add",
    "object second",
    "send @notify:2222=add",
    "send @showhovertexthud=n"
];

integer HELPER = -73517291;   // the private channel to the second object
integer gIndex;
integer gHeard;
integer gAsked;
integer gNotify;
integer gInCase;
string gObject = "first";

say(string text)
{
    llOwnerSay("RLVREF|" + text);
}

// a line for the viewer, from this object or through the second one
rlv(string cmd)
{
    if (gObject == "second") llRegionSay(HELPER, cmd);
    else llOwnerSay(cmd);
}

clearBoth()
{
    llOwnerSay("@clear");
    llRegionSay(HELPER, "@clear");
}

integer isQuestion(string cmd)
{
    integer i = llStringLength(cmd) - 1;
    while (i >= 0 && llGetSubString(cmd, i, i) != "=") i--;
    if (i < 0) return FALSE;
    string tail = llGetSubString(cmd, i + 1, -1);
    if (tail == "") return FALSE;
    return (string)((integer)tail) == tail;
}

integer next()
{
    integer count = llGetListLength(LINES);
    while (gIndex < count)
    {
        string line = llList2String(LINES, gIndex);
        gIndex++;
        if (llGetSubString(line, 0, 4) == "case ")
        {
            if (gInCase) clearBoth();
            gInCase = TRUE;
            gNotify = FALSE;
            gObject = "first";
            say(line);
        }
        else if (llGetSubString(line, 0, 6) == "object ")
        {
            gObject = llGetSubString(line, 7, -1);
            say(line);
        }
        else if (llGetSubString(line, 0, 4) == "send ")
        {
            string cmd = llGetSubString(line, 5, -1);
            say(line);
            gHeard = 0;
            gAsked = isQuestion(cmd) || gNotify;
            if (llSubStringIndex(cmd, "@notify:") == 0) gNotify = TRUE;
            rlv(cmd);
            llSetTimerEvent(2.0);
            return FALSE;
        }
    }
    clearBoth();
    say("# done");
    llSetTimerEvent(0.0);
    return TRUE;
}

default
{
    state_entry()
    {
        clearBoth();
        llOwnerSay("Wear this and the helper object, then touch me to ask the two-object RLV questions (about a minute).");
    }

    on_rez(integer param)
    {
        llResetScript();
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) == llGetOwner()) state asking;
    }
}

state asking
{
    state_entry()
    {
        clearBoth();
        say("# start, two objects, " + (string)llGetListLength(LINES) + " lines");
        llListen(2222, "", llGetOwner(), "");
        gIndex = 0;
        gInCase = FALSE;
        if (next()) state default;
    }

    listen(integer channel, string name, key id, string message)
    {
        gHeard++;
        say("answer " + (string)channel + " " + message);
        say("# the answer has " + (string)llStringLength(message) + " characters");
    }

    timer()
    {
        llSetTimerEvent(0.0);
        if (gAsked && gHeard == 0) say("silent");
        if (next()) state default;
    }

    state_exit()
    {
        clearBoth();
    }

    on_rez(integer param)
    {
        llResetScript();
    }
}
