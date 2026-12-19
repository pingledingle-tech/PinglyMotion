// Test helper only (not part of the HUD): passes a chat line on channel 5 to the scanner,
// "max N" on channel 6 changes the sensor limit the scanner reads, as a user could, and a line on channel 7
// goes to the export script (7102: "all", "flush", "report"); "name=value" on channel 8 writes the HUD's linkset data
// (an empty value deletes it), as if another script of the HUD had written it.
default
{
    state_entry()
    {
        llListen(5, "", llGetOwner(), "");
        llListen(6, "", llGetOwner(), "");
        llListen(7, "", llGetOwner(), "");
        llListen(8, "", llGetOwner(), "");
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (ch == 6) llLinksetDataWrite("cfg:max", llGetSubString(msg, 4, -1));
        else if (ch == 7) llMessageLinked(LINK_SET, 7102, msg, NULL_KEY);
        else if (ch == 8)
        {
            integer at = llSubStringIndex(msg, "=");
            string value = "";
            if (at < llStringLength(msg) - 1) value = llGetSubString(msg, at + 1, -1);
            llLinksetDataWrite(llGetSubString(msg, 0, at - 1), value);
        }
        else llMessageLinked(LINK_SET, 7100, msg, NULL_KEY);
    }
}
