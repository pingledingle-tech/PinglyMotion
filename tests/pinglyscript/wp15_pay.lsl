default
{
    state_entry()
    {
        llRequestPermissions(llGetOwner(), PERMISSION_DEBIT);
    }
    run_time_permissions(integer p)
    {
        if (p & PERMISSION_DEBIT)
        {
            llGiveMoney("a0000000-0000-4000-8000-000000000001", 30);
            llGiveMoney("a0000000-0000-4000-8000-000000000001", 50);
        }
    }
    money(key id, integer amount)
    {
        llOwnerSay("Paid " + (string)amount);
    }
}
