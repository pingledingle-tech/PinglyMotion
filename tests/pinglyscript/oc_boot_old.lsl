// compare (OpenCollar stress test, 6 Dec 2026, new item 4): the old version asks around and is ready after 3 seconds
default
{
    state_entry() { llMessageLinked(LINK_SET, 0, "menu?", ""); llMessageLinked(LINK_SET, 0, "settings?", ""); llSetTimerEvent(3.0); }
    timer() { llSetTimerEvent(0.0); llOwnerSay("ready"); }
}
