// OpenCollar test round 3 (19 Dec 2026): "Wait" answers 4 seconds later (OpenCollar asks its other scripts and shows
// the menu again when they answer or a 2 to 5 second timeout ends), so it is not a silent button; "Quiet" really says
// nothing. "Back" goes to the main menu; with "skip": ["Back"] the crawl stays in the submenu that it starts in.
integer channel = -7003;
key who;

mainMenu(key id)
{
    llDialog(id, "Main", ["Tools", "Close"], channel);
}

toolsMenu(key id)
{
    llDialog(id, "Tools", ["Wait", "Quiet", "Back", "Close"], channel);
}

default
{
    state_entry()
    {
        llListen(channel, "", NULL_KEY, "");
    }

    touch_start(integer n)
    {
        mainMenu(llDetectedKey(0));
    }

    listen(integer c, string name, key id, string text)
    {
        who = id;
        if (text == "Tools") toolsMenu(id);
        else if (text == "Back") mainMenu(id);
        else if (text == "Wait") llSetTimerEvent(4.0);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        llOwnerSay("Done waiting");
        toolsMenu(who);
    }
}
