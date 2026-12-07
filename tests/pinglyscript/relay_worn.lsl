// OpenCollar test round 2, gap 1: a worn relay listens on the relay channel and answers the controller
default
{
    state_entry() { llListen(-1812221819, "", NULL_KEY, ""); }
    listen(integer channel, string name, key id, string message)
    {
        llOwnerSay("relay heard " + llList2String(llParseString2List(message, [","], []), 0));
        llRegionSayTo(id, -1812221819, "trap," + (string)id + ",ok");
    }
}
