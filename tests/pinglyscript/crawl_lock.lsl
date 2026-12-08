// Crawler 2.0 test: a lock button changes the main menu (as OpenCollar's Lock does), and most buttons close the menu.
// The crawler must still press every button, in fewer runs than one fresh run per press.
integer channel = -7002;
integer locked = FALSE;
integer bell = FALSE;

mainMenu(key id)
{
    string lock = "□ Lock";
    if (locked) lock = "■ Lock";
    list buttons = [lock, "Bell", "Poses", "Wave", "Close"];
    if (locked) buttons = ["Weld"] + buttons;
    llDialog(id, "Collar menu, locked " + (string)locked, buttons, channel);
}

posesMenu(key id)
{
    llDialog(id, "Poses", ["Sit", "Kneel", "Stand", "Back"], channel);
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

    listen(integer ch, string name, key id, string msg)
    {
        if (msg == "□ Lock" || msg == "■ Lock")
        {
            locked = !locked;
            mainMenu(id);
        }
        else if (msg == "Weld") llOwnerSay("Welded.");
        else if (msg == "Bell")
        {
            bell = !bell;
            llOwnerSay("Bell " + (string)bell);
        }
        else if (msg == "Poses") posesMenu(id);
        else if (msg == "Back") mainMenu(id);
        else if (msg == "Wave") llOwnerSay("Waves.");
        else if (msg == "Close") llOwnerSay("Closed.");
        else llOwnerSay("Pose " + msg);
    }
}
