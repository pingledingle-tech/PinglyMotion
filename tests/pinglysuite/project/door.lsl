// a door that says Ready and answers "open" on channel 7 (Test Center example)
default
{
    state_entry()
    {
        llListen(7, "", llGetOwner(), "");
        llOwnerSay("Ready");
    }

    listen(integer channel, string name, key id, string text)
    {
        if (text == "open") llOwnerSay("Opening");
    }
}
