// WP-09 parts 3 and 4 example: the buyer's station takes each serial number once and refuses it the second time.
list seen = [];

default
{
    state_entry()
    {
        llListen(4, "", NULL_KEY, "");
    }

    listen(integer channel, string name, key id, string message)
    {
        if (llListFindList(seen, [message]) != -1)
        {
            llSay(0, "refused " + message + " from " + llKey2Name(llGetOwnerKey(id)));
            return;
        }
        seen += [message];
        llSay(0, "accepted " + message + " from " + llKey2Name(llGetOwnerKey(id)));
    }
}
