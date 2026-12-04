// Hears chat on channel 0 and says who touched it.
default
{
    state_entry()
    {
        llListen(0, "", NULL_KEY, "");
    }

    listen(integer channel, string name, key id, string message)
    {
        llOwnerSay("heard " + name + ": " + message);
    }

    touch_start(integer total)
    {
        llOwnerSay("touched by " + llDetectedName(0));
    }
}
