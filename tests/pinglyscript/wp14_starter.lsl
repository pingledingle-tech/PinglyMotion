// Sets the quiet script running after 3 seconds.
default
{
    state_entry()
    {
        llSetTimerEvent(3.0);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        llSetScriptState("Updater", TRUE);
    }
}
