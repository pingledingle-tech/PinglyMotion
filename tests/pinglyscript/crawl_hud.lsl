// WP-29 crawl test (two objects): the HUD's menu has one button that asks the board for its menu.
integer channel = -7002;

default
{
    state_entry()
    {
        llListen(channel, "", NULL_KEY, "");
    }

    touch_start(integer n)
    {
        llDialog(llDetectedKey(0), "HUD", ["Board", "Close"], channel);
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (msg == "Board") llRegionSay(-7003, "menu " + (string)id);
    }
}
