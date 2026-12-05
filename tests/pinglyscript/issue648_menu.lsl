// issue 648: a menu that opens on touch
default
{
    state_entry() { llListen(-5, "", NULL_KEY, ""); }
    touch_start(integer n) { llDialog(llDetectedKey(0), "Pick", ["Lock", "Close"], -5); }
    listen(integer c, string n, key id, string m) { llOwnerSay("Pressed " + m); }
}
