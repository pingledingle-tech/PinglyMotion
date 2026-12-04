// Sends a link message at once and another after two seconds
default
{
    state_entry()
    {
        llMessageLinked(LINK_SET, 1, "hello", NULL_KEY);
        llSetTimerEvent(2.0);
    }

    timer()
    {
        llMessageLinked(LINK_SET, 2, "again", NULL_KEY);
        llSetTimerEvent(0.0);
    }
}
