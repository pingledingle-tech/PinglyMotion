// OpenCollar test round 2, gap 3: a script far over the memory limit, run without "script_memory"
list a;
list b;
list c;
default
{
    state_entry()
    {
        integer i;
        for (i = 0; i < 3000; ++i) { a += [i]; b += [i]; c += [i]; }
        a = b = c = [];
        llOwnerSay("done");
    }
}
