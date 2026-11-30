default
{
    state_entry()
    {
        llListen(-4242, "", NULL_KEY, "");
    }
    listen(integer c, string n, key id, string m)
    {
        if (m == "lock")
        {
            llOwnerSay("@detach=n");
            llOwnerSay("locked");
        }
    }
}
