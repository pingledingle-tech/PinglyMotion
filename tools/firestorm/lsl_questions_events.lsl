// PinglyMotion, WP-08: LSL questions about events and time for Second Life (Firestorm or any viewer).
//
// What it does: you touch the box, it asks how Second Life handles events and time (how long a function
// makes the script wait, in which order events come, what a state change keeps, how many events the queue
// holds, how fast a timer can run, how many listens a script may open) and says the answers in local chat,
// one line each, in lines that start with "LSLREF|". These are the answers the sandbox only guesses today.
// Copy those chat lines and give them to the project: tools/firestorm/compare_lsl_chat.py runs THE SAME
// SCRIPT in the PinglyMotion sandbox and lists every answer that is not the same.
//
// Safety, in plain words:
//   - Questions only. It sends no money, no message and no email to anyone, rezzes, teleports and wears
//     nothing. It "moves" the box to where it already is, turns it to the rotation it already has and
//     sets its colour, size and floating text to what they already are (to time those functions); the
//     only visible change is that the box's texture becomes plain white.
//   - It asks the server once whether you are online (llRequestAgentData), to time that call.
//   - If anything looks wrong: delete the box.
//   - No answer holds your name, a key or a place.
//
// How: make a box on land where you may build (Build > Create), open it, make a new script in Contents,
// delete everything in it, paste this file, Save. Open nearby chat. Touch the box and wait about
// 15 seconds until it says "LSLREF|# done". Copy the lines from nearby chat (select the chat text, Ctrl+C).
// The last questions open many listens; if Second Life stops the script there, the chat shows a script
// error and no "done" line: copy the chat anyway, the lines before it are the answer.

integer phase;          // which group of questions runs now
integer count;          // events counted in the current group
string order;           // the order the link messages came in
string log;             // what happened around the state change
integer sawTimer;       // a timer event came in the second state
integer sawOldLink;     // a link message sent before the state change came in the second state
float start;            // llGetTime() when the current group started

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

// seconds with one decimal, as text
string tenths(float seconds)
{
    return (string)(llRound(seconds * 10.0) / 10.0);
}

// how long one call took, measured by the caller: say it in tenths of a second
float t;
mark() { t = llGetTime(); }
took(string id) { say("wait_" + id, tenths(llGetTime() - t)); }

// Group 1: how long functions make the script wait (the forced delays), and the memory limit
delays()
{
    vector pos = llGetPos();
    rotation rot = llGetRot();
    vector size = llGetScale();
    mark(); llSetPos(pos); took("set_pos");
    mark(); llSetRot(rot); took("set_rot");
    mark(); llSetLocalRot(llGetLocalRot()); took("set_local_rot");
    mark(); llSetScale(size); took("set_scale");
    mark(); llSetColor(<1.0, 1.0, 1.0>, ALL_SIDES); took("set_color");
    mark(); llSetText("", <1.0, 1.0, 1.0>, 0.0); took("set_text");
    mark(); llSetTexture(TEXTURE_BLANK, ALL_SIDES); took("set_texture");
    mark(); llSetLinkTexture(LINK_THIS, TEXTURE_BLANK, ALL_SIDES); took("set_link_texture");
    mark(); llSetPrimitiveParams([PRIM_SIZE, size]); took("set_prim_params");
    mark(); llSetLinkPrimitiveParams(LINK_THIS, [PRIM_SIZE, size]); took("set_link_prim_params");
    mark(); llSetLinkPrimitiveParamsFast(LINK_THIS, [PRIM_SIZE, size]); took("set_link_prim_params_fast");
    mark(); llRequestAgentData(llGetOwner(), DATA_ONLINE); took("request_agent_data");
    mark(); llMessageLinked(LINK_THIS, 0, "", NULL_KEY); took("message_linked");
    say("memory_limit", (string)llGetMemoryLimit());
    say("memory_set_60000", (string)llSetMemoryLimit(60000));
    say("memory_limit_after", (string)llGetMemoryLimit());
    llSetMemoryLimit(65536);
}

default
{
    state_entry()
    {
        if (phase == 3)
        {   // back from the second state: group 4, how fast a timer can run
            phase = 4;
            count = 0;
            start = llGetTime();
            llSetTimerEvent(0.01);
            return;
        }
        llOwnerSay("LSL event questions ready: touch to start");
    }

    state_exit()
    {
        log += "exit_default,";
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner() || phase != 0) return;
        delays();
        // Group 2: link messages to the script itself, their order, and how many the queue holds
        phase = 1;
        order = "";
        count = 0;
        llMessageLinked(LINK_THIS, 1, "a", NULL_KEY);
        llMessageLinked(LINK_THIS, 1, "b", NULL_KEY);
        llMessageLinked(LINK_THIS, 1, "c", NULL_KEY);
        integer i;
        for (i = 0; i < 100; ++i) llMessageLinked(LINK_THIS, 2, "", NULL_KEY);
        llSetTimerEvent(3.0);
    }

    dataserver(key id, string data)
    {
    }

    link_message(integer sender, integer num, string text, key id)
    {
        if (num == 1) order += text;
        else if (num == 2 || num == 4) ++count;
        else if (num == 6)
        {   // 1.5 seconds after llSetTimerEvent(0.0): did any timer event come?
            say("timer_after_zero", (string)count);
            phase = 7;
            llSetTimerEvent(1.0);
        }
    }

    timer()
    {
        if (phase == 1)
        {
            llSetTimerEvent(0.0);
            say("link_order", order);
            say("link_queue_100", (string)count);
            // events that come while the script sleeps wait in the queue
            count = 0;
            integer i;
            for (i = 0; i < 10; ++i) llMessageLinked(LINK_THIS, 4, "", NULL_KEY);
            llSleep(1.0);
            say("link_during_event", (string)count);
            phase = 2;
            llSetTimerEvent(2.0);
        }
        else if (phase == 2)
        {
            say("link_after_sleep_10", (string)count);
            // Group 3: a state change with a timer running and a link message waiting
            log = "";
            phase = 3;
            llSetTimerEvent(1.0);
            llMessageLinked(LINK_THIS, 3, "", NULL_KEY);
            state second;
        }
        else if (phase == 4)
        {
            ++count;
            if (llGetTime() - start >= 2.0)
            {   // timer events per second with llSetTimerEvent(0.01), to the nearest 5
                say("timer_per_second_0.01", (string)(llRound(count / 2.0 / 5.0) * 5));
                phase = 5;
                count = 0;
                llSetTimerEvent(0.5);
                start = llGetTime();
            }
        }
        else if (phase == 5)
        {
            say("timer_first_0.5", tenths(llGetTime() - start));
            // Group 5: does llSetTimerEvent(0.0) stop the timer
            phase = 6;
            count = 0;
            llSetTimerEvent(0.0);
            llSleep(1.5);
            llMessageLinked(LINK_THIS, 6, "", NULL_KEY);
        }
        else if (phase == 6) ++count;
        else if (phase == 7)
        {   // Group 6: how many listens one script may open (65 in the wiki); the last questions
            llSetTimerEvent(0.0);
            integer i;
            integer opened = 0;
            for (i = 1; i <= 70; ++i)
            {
                integer h = llListen(-7000 - i, "", NULL_KEY, "");
                if (h != 0) ++opened;
                if (i >= 63) say("listen_" + (string)i, (string)opened);
            }
            say("listen_opened", (string)opened);
            say("#", "done");
        }
    }
}

state second
{
    state_entry()
    {
        log += "entry_second";
        sawTimer = FALSE;
        sawOldLink = FALSE;
        // the timer set to 1 second in the first state would fire during this sleep if it is kept
        llSleep(1.5);
        llMessageLinked(LINK_THIS, 5, "", NULL_KEY);
    }

    timer()
    {
        sawTimer = TRUE;
    }

    link_message(integer sender, integer num, string text, key id)
    {
        if (num == 3) sawOldLink = TRUE;
        else if (num == 5)
        {
            say("state_order", log);
            say("state_keeps_timer", (string)sawTimer);
            say("state_keeps_queued_link", (string)sawOldLink);
            llSetTimerEvent(0.0);
            state default;
        }
    }
}
