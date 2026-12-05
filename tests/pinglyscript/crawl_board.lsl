// WP-29 crawl test (two objects): the board shows its own menu when the HUD asks for it.
integer channel = -7004;

default
{
    state_entry()
    {
        llListen(-7003, "", NULL_KEY, "");
        llListen(channel, "", NULL_KEY, "");
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (ch == -7003 && llGetSubString(msg, 0, 4) == "menu ")
            llDialog((key)llGetSubString(msg, 5, -1), "Board", ["Start", "Back", "Close"], channel);
        else if (ch == channel && msg == "Start") llSay(0, "The game starts.");
    }
}
