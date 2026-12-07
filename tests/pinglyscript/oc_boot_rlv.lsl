// compare (OpenCollar test round 2, gap 4): the viewer's answer to @versionnew is not a test input, and a timer
// set again to the same time is a heartbeat, so the start-up ends with "ready" at 4 seconds
integer ready;
default
{
    state_entry() { llListen(293847, "", llGetOwner(), ""); llOwnerSay("@versionnew=293847"); llSetTimerEvent(4.0); }
    listen(integer channel, string name, key id, string message) { llMessageLinked(LINK_SET, 0, "rlv on", ""); }
    timer()
    {
        if (!ready) llOwnerSay("ready");
        ready = TRUE;
        llSetTimerEvent(4.0);
    }
}
