list big;
default
{
    state_entry()
    {
        integer i;
        for (i = 0; i < 3500; ++i) big += [i];
        big = [];
        llOwnerSay("done");
    }
}
