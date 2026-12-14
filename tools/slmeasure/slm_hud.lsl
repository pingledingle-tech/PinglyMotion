// SL measure HUD (tools/slmeasure/README.md): buttons for every logger you wear and for your carts in the
// region. Wear it as a HUD and touch it. It sends the commands of slm_logger.lsl on channel 9 to your own
// objects in the region (and by link message to a logger in the HUD itself), and shows their answers as
// floating text. The log itself always comes to your own chat, where you copy it or find it in the chat log.
// It answers only you and your own objects, and sends nothing out of Second Life.
// Licensed under the GNU General Public License version 2 or later.

integer CHANNEL = 9;        // the same channel as in slm_logger.lsl
integer HUD_CMD = -73932;
integer HUD_REPLY = -73933;
integer LINES = 6;          // answers shown in the floating text
list MENU = ["Rate 30", "Rate 60", "Rate 300", "Pause", "Resume", "Mark", "Status", "Dump", "Dump 50", "Clear", "Mem clear", "Close"];

integer gMenu;              // the menu's own chat channel
integer gHandle;
integer gAsked;             // 1 menu, 2 text box for a mark, 3 clear question
list gShown;

show(string line)
{
    gShown += [llGetSubString(line, 0, 120)];
    if (llGetListLength(gShown) > LINES) gShown = llDeleteSubList(gShown, 0, 0);
    llSetText(llDumpList2String(gShown, "\n"), <1.0, 1.0, 1.0>, 1.0);
}

send(string cmd)
{
    show("> " + cmd);
    llMessageLinked(LINK_SET, HUD_CMD, cmd, "");
    llRegionSay(CHANNEL, cmd);
}

ask(integer what, string text, list buttons)
{
    llListenRemove(gHandle);
    gMenu = -1000000 - (integer)llFrand(1000000000.0);
    gHandle = llListen(gMenu, "", llGetOwner(), "");
    gAsked = what;
    if (what == 2) llTextBox(llGetOwner(), text, gMenu);
    else llDialog(llGetOwner(), text, buttons, gMenu);
    llSetTimerEvent(120.0);
}

default
{
    state_entry()
    {
        llListen(CHANNEL, "", NULL_KEY, "");
        llSetText("SL measure: touch me", <1.0, 1.0, 1.0>, 1.0);
    }

    changed(integer change)
    {
        if (change & CHANGED_OWNER) llResetScript();
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) == llGetOwner()) ask(1, "SL measure: what shall your loggers do?", MENU);
    }

    listen(integer channel, string name, key id, string msg)
    {
        if (channel == CHANNEL)
        {
            // answers from your loggers in other objects
            if (llGetOwnerKey(id) == llGetOwner() && llGetSubString(msg, 0, 2) == "SLM") show(msg);
            return;
        }
        llListenRemove(gHandle);
        llSetTimerEvent(0.0);
        integer what = gAsked;
        gAsked = 0;
        if (what == 2)
        {
            send("mark " + msg);
        }
        else if (what == 3)
        {
            if (msg == "Yes, delete") send("clear yes");
        }
        else if (msg == "Mark") ask(2, "A short note for the log (no names, please):", []);
        else if (msg == "Clear") ask(3, "Delete the whole log of every logger?", ["Yes, delete", "No"]);
        else if (msg == "Mem clear") send("memclear");
        else if (msg != "Close") send(llToLower(msg));
    }

    link_message(integer sender, integer num, string str, key id)
    {
        if (num == HUD_REPLY) show(str);
    }

    timer()
    {
        llListenRemove(gHandle);
        llSetTimerEvent(0.0);
        gAsked = 0;
    }
}
