// Sandbox gap item 5 (8 Dec 2026): a script that chats too much on channel 0.
// Second Life drops chat past 200 messages in 10 seconds per owner (wiki, llSay).

default
{
    state_entry()
    {
        integer i;
        for (i = 1; i <= 250; ++i)
        {
            llSay(0, "line " + (string)i);
        }
        llSetTimerEvent(11.0);
    }

    timer()
    {
        llSetTimerEvent(0.0);
        llSay(0, "after the pause");
    }
}
