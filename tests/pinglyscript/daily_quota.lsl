// Three uses a day. The day comes from llGetUnixTime, so a time_jump of one day gives a new quota.
integer day;
integer used;

default
{
    touch_start(integer n)
    {
        integer today = llGetUnixTime() / 86400;
        if (today != day)
        {
            day = today;
            used = 0;
        }
        if (used >= 3) llOwnerSay("Quota used up");
        else
        {
            ++used;
            llOwnerSay("Use " + (string)used + " of 3");
        }
    }
}
