integer gChan = 7;
default
{
    state_entry()
    {
        integer unused;
        llOwnerSay("Ready");
        llOwnerSay("@detach=n,sendim=n");
        llListen(gChan, "", llGetOwner(), "");
        llLinksetDataWrite("mode", "locked");
    }
    listen(integer c, string n, key id, string m)
    {
        if (m == "menu") llDialog(id, "Pick", ["Lock", "Unlock"], -5);
        if (m == "free") { llOwnerSay("@clear"); state free; }
    }
}
state free
{
    state_entry() { llOwnerSay("Free now"); }
}
