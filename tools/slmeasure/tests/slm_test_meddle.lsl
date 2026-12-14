// Test helper for the sandbox only: on chat channel 5 "guard" it changes the logger's row counter in Linkset
// Data, as if the script had lost its memory, so the logger must flag the next row with L.
// Licensed under the GNU General Public License version 2 or later.
default
{
    state_entry()
    {
        llListen(5, "", llGetOwner(), "");
    }

    listen(integer channel, string name, key id, string msg)
    {
        if (msg == "guard") llLinksetDataWrite("slm:guard", "999");
    }
}
