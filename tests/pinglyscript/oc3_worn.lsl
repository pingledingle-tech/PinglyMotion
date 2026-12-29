// OpenCollar test round 3 (19 Dec 2026): a worn object that tells a teleport from a crossing and calls the trap
default
{
    changed(integer change)
    {
        if (change & CHANGED_TELEPORT) llOwnerSay("Teleported to " + llGetRegionName());
        else if (change & CHANGED_REGION) llOwnerSay("Crossed to " + llGetRegionName());
        llSay(7, "worn " + llGetRegionName());
    }
}
