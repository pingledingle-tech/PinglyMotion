// opens a listen at start and says what it hears (Test Center: a test that depends on the script order)
default
{
    state_entry()
    {
        llListen(5, "", NULL_KEY, "");
    }

    listen(integer channel, string name, key id, string text)
    {
        llOwnerSay("heard " + text);
    }
}
