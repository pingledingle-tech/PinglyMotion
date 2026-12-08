// A door that locks after four touches (pinglyscript cover, mutate and states: WP-08 item 31)
integer open = FALSE;
integer uses = 0;

say(string text)
{
    llOwnerSay(text);
}

default
{
    state_entry()
    {
        say("closed");
    }

    touch_start(integer n)
    {
        uses = uses + 1;
        if (uses > 3)
        {
            say("locked");
            state locked;
        }
        open = !open;
        if (open) say("open");
        else say("closed");
    }
}

state locked
{
    state_entry()
    {
        llSetTimerEvent(5.0);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        uses = 0;
        state default;
    }
}

state broken
{
    state_entry()
    {
        say("never");
    }
}
