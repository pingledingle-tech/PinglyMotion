// OpenCollar stress test, 6 Dec 2026 (new warning 2): every touch opens one more listener and none is closed
default
{
    touch_start(integer n)
    {
        llListen(-1000 - n, "", llDetectedKey(0), "");
        llOwnerSay("menu");
    }
}
