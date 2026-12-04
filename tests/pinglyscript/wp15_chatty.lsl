// Says a line 20 times a second: a long run makes a long log
integer count;

default
{
    state_entry()
    {
        llSetTimerEvent(0.05);
    }

    timer()
    {
        count += 1;
        llOwnerSay("line " + (string)count);
    }
}
