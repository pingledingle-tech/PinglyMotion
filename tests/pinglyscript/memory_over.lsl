// OpenCollar test round 2, gap 3: a script far over the memory limit, run without "script_memory"
// (the lists double, so the run stays fast in the sanitizer build too)
list a = [1, 2, 3, 4];
list b;
list c;
default
{
    state_entry()
    {
        integer i;
        for (i = 0; i < 10; ++i) a += a;
        b = a + [];
        c = a + [];
        llOwnerSay("done " + (string)(llGetListLength(b) + llGetListLength(c)));
        a = b = c = [];
    }
}
