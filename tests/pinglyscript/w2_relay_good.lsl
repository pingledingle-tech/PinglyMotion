// a small RLV relay that follows the protocol (test fixture)
integer RELAY = -1812221819;
list held;

answer(key to, string ident, string command, string ack)
{
    llRegionSayTo(to, RELAY, ident + "," + (string)to + "," + command + "," + ack);
}

default
{
    state_entry() { llListen(RELAY, "", NULL_KEY, ""); }
    listen(integer channel, string name, key id, string message)
    {
        list parts = llParseStringKeepNulls(message, [","], []);
        if (llGetListLength(parts) != 3) return;
        if ((key)llList2String(parts, 1) != llGetOwner()) return;
        string ident = llList2String(parts, 0);
        list commands = llParseString2List(llList2String(parts, 2), ["|"], []);
        integer i;
        for (i = 0; i < llGetListLength(commands); ++i)
        {
            string c = llList2String(commands, i);
            if (c == "!version") answer(id, ident, c, "1100");
            else if (c == "!implversion") answer(id, ident, c, "PinglyTestRelay 1.0");
            else if (c == "!release")
            {
                llOwnerSay("@clear");
                held = [];
                answer(id, ident, c, "ok");
            }
            else if (llGetSubString(c, 0, 0) == "@")
            {
                llOwnerSay(c);
                held += [c];
                answer(id, ident, c, "ok");
            }
            else answer(id, ident, c, "ko");
        }
    }
}
