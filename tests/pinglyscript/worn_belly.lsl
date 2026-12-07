// worn by the avatar who is fed: hears the feeder on its channel
default
{
    state_entry() { llListen(-4711, "", NULL_KEY, ""); }
    listen(integer channel, string name, key id, string text)
    {
        llOwnerSay(llGetObjectName() + " heard " + name + ": " + text);
    }
}
