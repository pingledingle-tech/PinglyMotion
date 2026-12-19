// OpenCollar test round 3 (19 Dec 2026): a collar that locks itself; after a relog the viewer holds no restriction
// until the script sets it again
default
{
    state_entry()
    {
        llOwnerSay("@detach=n");
    }
}
