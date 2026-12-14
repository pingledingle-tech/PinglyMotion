// Test helper for the sandbox only: drives the cart on chat channel 5 ("go", "stop"), so the logger sees speed.
// Licensed under the GNU General Public License version 2 or later.
default
{
    state_entry()
    {
        llListen(5, "", llGetOwner(), "");
    }

    listen(integer channel, string name, key id, string msg)
    {
        llSetStatus(STATUS_PHYSICS, TRUE);
        llSetBuoyancy(1.0);
        if (msg == "go") llSetVelocity(<0.5, 0.0, 0.0>, FALSE);
        else llSetVelocity(ZERO_VECTOR, FALSE);
    }
}
