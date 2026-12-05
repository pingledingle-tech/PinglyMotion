// issue 647: an empty llTextBox answer keeps the old name
string gName = "Pony";
default
{
    state_entry()
    {
        llListen(-77, "", llGetOwner(), "");
        llTextBox(llGetOwner(), "New name (empty keeps the old one)", -77);
    }
    listen(integer c, string n, key id, string m)
    {
        if (m == "") llOwnerSay("Kept " + gName);
        else { gName = m; llOwnerSay("Renamed to " + gName); }
    }
}
