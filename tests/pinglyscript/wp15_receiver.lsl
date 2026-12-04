// Gets link messages; started later than the sender (start_delay in wp15_start_delay.json)
default
{
    state_entry()
    {
        llOwnerSay("started");
    }

    link_message(integer sender, integer num, string text, key id)
    {
        llOwnerSay("got " + text);
    }
}
