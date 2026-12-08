// Sandbox gap item 3 (8 Dec 2026): every touch shows a menu, and llDialog sleeps the script for a second.
integer menus;

default
{
    touch_start(integer n)
    {
        ++menus;
        llDialog(llDetectedKey(0), "Menu " + (string)menus, ["OK"], -99);
        llOwnerSay("menu " + (string)menus);
    }
}
