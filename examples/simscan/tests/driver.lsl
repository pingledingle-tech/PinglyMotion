// Test helper only (not part of the HUD): passes a chat line on channel 5 to the scanner,
// and "max N" on channel 6 changes the sensor limit the scanner reads, as a user could.
default
{
    state_entry()
    {
        llListen(5, "", llGetOwner(), "");
        llListen(6, "", llGetOwner(), "");
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (ch == 6) llLinksetDataWrite("cfg:max", llGetSubString(msg, 4, -1));
        else llMessageLinked(LINK_SET, 7100, msg, NULL_KEY);
    }
}
