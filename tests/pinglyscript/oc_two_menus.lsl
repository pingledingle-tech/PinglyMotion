// OpenCollar stress test, 6 Dec 2026, item 3: each avatar gets its own menu on its own channel
default
{
    state_entry() { llListen(-100, "", NULL_KEY, ""); llListen(-200, "", NULL_KEY, ""); }
    touch_start(integer n)
    {
        key who = llDetectedKey(0);
        if (who == llGetOwner()) llDialog(who, "Owner menu", ["Lock", "Unlock"], -100);
        else llDialog(who, "Guest menu", ["Hello"], -200);
    }
    listen(integer c, string n, key id, string m) { llOwnerSay(n + " pressed " + m + " on " + (string)c); }
}
