// 7 Dec 2026 (owner's script checker gap 2): a radar asks @versionnew and looks for "RLVa" in the answer
integer CHANNEL = 2223;
default
{
    state_entry()
    {
        llListen(CHANNEL, "", llGetOwner(), "");
        llOwnerSay("@versionnew=" + (string)CHANNEL);
    }
    listen(integer channel, string name, key id, string text)
    {
        if (llSubStringIndex(text, "RLVa") >= 0) llOwnerSay("RLVa found: " + text);
        else llOwnerSay("plain RLV: " + text);
    }
}
