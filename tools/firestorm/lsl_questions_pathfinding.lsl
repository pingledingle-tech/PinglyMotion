// PinglyMotion: LSL questions for Second Life, part 2: pathfinding (docs/LSL_GAP_FUNCTIONS.md, group 5).
//
// What it does: you touch the box, it asks the pathfinding functions small questions and says the answers in
// local chat, one line each, in lines that start with "LSLREF|". Copy the chat lines and give them to the
// project: tools/firestorm/compare_lsl_chat.py --script tools/firestorm/lsl_questions_pathfinding.lsl runs THE
// SAME SCRIPT in the PinglyMotion sandbox and lists every answer that is not the same.
//
// Safety, in plain words:
//   - The box turns itself into a pathfinding character for about 15 seconds and may walk up to 2 metres,
//     then it stops and turns back into a plain box. Rez it on land where you may rez, on flat ground.
//   - It sends no money, message or email to anyone, rezzes, teleports and wears nothing.
//   - Some lines in chat may be script errors from the box (for example "You must call llCreateCharacter
//     before ..."): those are answers too, copy them with the rest.
//   - If anything looks wrong: delete the box.
//   - No answer holds your name, a key or a place: positions are given relative to the box.
//
// How: make a box (Build > Create) ON THE GROUND (not on a floor or a platform), open it, make a new script
// in Contents, delete everything in it, paste this file, Save. Open nearby chat. Touch the box and wait
// about 20 seconds until it says "LSLREF|# done". Copy the lines from nearby chat (select, Ctrl+C).
// Not tested in Second Life by the project (it cannot run a viewer); the first run is the test.

integer step;          // which question runs now
list codes;            // path_update codes heard since the last question
vector home;           // where the box stood at the touch

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

// a list as text; vectors relative to the box, rounded to whole metres, so no place is said
string show(list l)
{
    list out = [];
    integer i;
    for (i = 0; i < llGetListLength(l); ++i)
    {
        if (llGetListEntryType(l, i) == TYPE_VECTOR)
        {
            vector v = llList2Vector(l, i) - home;
            out += "<" + (string)llRound(v.x) + "," + (string)llRound(v.y) + "," + (string)llRound(v.z) + ">";
        }
        else out += llList2String(l, i);
    }
    return "[" + llDumpList2String(out, ",") + "]";
}

string pathType()
{
    return llList2String(llGetObjectDetails(llGetKey(), [OBJECT_PATHFINDING_TYPE]), 0);
}

// say what path_update said since the last question, then ask the next one after "wait" seconds
next(string id, float wait)
{
    if (id != "") say(id, show(codes));
    codes = [];
    ++step;
    llSetTimerEvent(wait);
}

ask()
{
    if (step == 1)
    {
        // no character yet: does the call raise path_update? (the error text, if any, shows in chat)
        llNavigateTo(home + <2.0, 0.0, 0.0>, []);
        next("", 2.0);
    }
    else if (step == 2)
    {
        say("nochar_navigate_pu", show(codes));
        codes = [];
        say("type_before", pathType());
        say("closest_here", show(llGetClosestNavPoint(home, [])));
        say("closest_high", show(llGetClosestNavPoint(home + <0.0, 0.0, 50.0>, [])));
        say("static_2m", show(llGetStaticPath(home, home + <2.0, 0.0, 0.0>, 0.5, [])));
        say("static_r_-1", show(llGetStaticPath(home, home + <2.0, 0.0, 0.0>, -1.0, [])));
        say("static_r_0.1", show(llGetStaticPath(home, home + <2.0, 0.0, 0.0>, 0.1, [])));
        say("static_r_6", show(llGetStaticPath(home, home + <2.0, 0.0, 0.0>, 6.0, [])));
        say("static_outside", show(llGetStaticPath(home, <300.0, 128.0, home.z>, 0.5, [])));
        llCreateCharacter([CHARACTER_DESIRED_SPEED, 1.0, CHARACTER_MAX_SPEED, 1.0]);
        say("type_character", pathType());
        llNavigateTo(home + <2.0, 0.0, 0.0>, []);
        next("", 8.0);
    }
    else if (step == 3)
    {
        say("navigate_2m_pu", show(codes));
        vector v = llGetPos() - home;
        say("navigate_2m_moved", (string)(llRound(llVecMag(<v.x, v.y, 0.0>) * 2.0) / 2.0));
        codes = [];
        llNavigateTo(<300.0, 128.0, home.z>, []);
        next("", 2.0);
    }
    else if (step == 4)
    {
        say("navigate_outside_pu", show(codes));
        codes = [];
        llPatrolPoints([home], []);
        next("", 2.0);
    }
    else if (step == 5)
    {
        say("patrol_one_point_pu", show(codes));
        codes = [];
        llFleeFrom(llGetPos(), 0.0, []);
        next("", 2.0);
    }
    else if (step == 6)
    {
        say("flee_zero_pu", show(codes));
        codes = [];
        llExecCharacterCmd(CHARACTER_CMD_STOP, []);
        llDeleteCharacter();
        say("type_after_delete", pathType());
        // after delete: is it an error again, or silent?
        llNavigateTo(home, []);
        next("", 2.0);
    }
    else if (step == 7)
    {
        say("deleted_navigate_pu", show(codes));
        say("#", "done");
        llSetTimerEvent(0.0);
        step = 0;
    }
}

default
{
    state_entry()
    {
        llOwnerSay("Pathfinding questions ready: touch to start");
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner() || step != 0) return;
        home = llGetPos();
        codes = [];
        step = 1;
        ask();
    }

    path_update(integer type, list reserved)
    {
        codes += type;
    }

    timer()
    {
        llSetTimerEvent(0.0);
        ask();
    }
}
