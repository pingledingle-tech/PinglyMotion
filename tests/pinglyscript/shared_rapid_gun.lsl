// WP-08 task 29: 12 shots at once; Second Life lets 10 through in 30 seconds per receiver (the wiki)
integer i;
default
{
    state_entry()
    {
        for (i = 0; i < 12; ++i) llDamage("aaaaaaaa-0000-4000-8000-0000000000a2", 1.0, 0);
    }
}
