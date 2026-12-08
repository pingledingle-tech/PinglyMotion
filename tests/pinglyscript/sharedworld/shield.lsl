// turns every hit down to nothing
default
{
    state_entry()
    {
        llSetPrimitiveParams([PRIM_HEALTH, 100.0]);
    }
    on_damage(integer n)
    {
        llAdjustDamage(0, 0.0);
    }
    final_damage(integer n)
    {
        llOwnerSay("shield sees " + (string)llList2Float(llDetectedDamage(0), 0) + " health " + (string)llGetHealth(llGetKey()));
    }
}
