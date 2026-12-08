// WP-08 task 29: llAdjustDamage outside on_damage is an error in Second Life (the wiki), so no_errors must fail
default
{
    state_entry()
    {
        llDamage(llGetOwner(), 10.0, 0);
    }
    final_damage(integer n)
    {
        llAdjustDamage(0, 0.0);
        llOwnerSay("health " + (string)llGetHealth(llGetOwner()));
    }
}
