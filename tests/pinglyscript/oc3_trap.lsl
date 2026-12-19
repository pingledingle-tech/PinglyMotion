// OpenCollar test round 3 (19 Dec 2026): a rezzed trap that listens on channel 7; with "stays" it is left in its
// region when the owner teleports away, so it hears nothing until the owner comes back
default
{
    state_entry()
    {
        llListen(7, "", NULL_KEY, "");
    }
    listen(integer channel, string name, key id, string text)
    {
        llOwnerSay("Trap heard " + text);
    }
    changed(integer change)
    {
        if (change & CHANGED_REGION) llOwnerSay("Trap moved region");
    }
}
