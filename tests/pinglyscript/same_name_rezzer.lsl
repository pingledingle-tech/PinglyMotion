// same_name_rezzer.lsl: rezzes two copies of the object "Worker Bucket" from its inventory, side by side, so two objects with
// the same name are in the region at once. Then it asks same_name_counter.lsl (in the same object) to count them.
// Licensed under the GNU General Public License version 2 or later.

integer rezzed;

default
{
    state_entry()
    {
        llRezObject("Worker Bucket", llGetPos() + <2.0, 0.0, 0.0>, ZERO_VECTOR, ZERO_ROTATION, 0);
        llRezObject("Worker Bucket", llGetPos() + <4.0, 0.0, 0.0>, ZERO_VECTOR, ZERO_ROTATION, 0);
    }

    object_rez(key id)
    {
        ++rezzed;
        llOwnerSay("Rezzed " + llKey2Name(id) + " " + (string)id);
        // give the copies a moment to start their listeners
        if (rezzed == 2) llSetTimerEvent(1.0);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        llMessageLinked(LINK_THIS, 0, "count", NULL_KEY);
    }
}
