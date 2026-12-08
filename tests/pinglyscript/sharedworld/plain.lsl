// a second script in the same object: it has no on_damage of its own
default
{
    final_damage(integer n)
    {
        llOwnerSay("plain sees " + (string)llList2Float(llDetectedDamage(0), 0) + " health " + (string)llGetHealth(llGetKey()));
    }
}
