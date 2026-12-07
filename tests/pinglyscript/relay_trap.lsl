// OpenCollar test round 2, gap 1: a trap on the floor speaks to the avatar with llRegionSayTo, as every RLV relay
// controller does; the relay the avatar wears must hear it
default
{
    state_entry() { llSetTimerEvent(1.0); }
    timer()
    {
        llSetTimerEvent(0.0);
        llRegionSayTo(llGetOwner(), -1812221819, "trap," + (string)llGetOwner() + ",@sit:" + (string)llGetKey() + "=force");
        llRegionSayTo(llGetOwner(), 0, "You stepped on a trap.");
    }
}
