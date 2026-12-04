// PinglyMotion, WP-08 part 5: the SECOND object for rlv_two_objects.lsl. Wear it together with the first one.
// It only passes on RLV lines that the first object sends on one private channel, and only from objects of
// the same owner and only lines that start with "@". It never says anything else and sets nothing by itself.

integer HELPER = -73517291;

default
{
    state_entry()
    {
        llOwnerSay("@clear");
        llListen(HELPER, "", NULL_KEY, "");
    }

    on_rez(integer param)
    {
        llResetScript();
    }

    attach(key id)
    {
        if (id == NULL_KEY) llOwnerSay("@clear");
    }

    listen(integer channel, string name, key id, string message)
    {
        if (llGetOwnerKey(id) != llGetOwner()) return;
        if (llGetSubString(message, 0, 0) != "@") return;
        llOwnerSay(message);
    }
}
