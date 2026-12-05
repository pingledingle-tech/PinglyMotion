default
{
    state_entry() { llMessageLinked(LINK_SET, 41, "ping", NULL_KEY); }
    link_message(integer sender, integer num, string str, key id)
    {
        if (str == "pong") llOwnerSay("LSL heard pong " + (string)num);
    }
}
