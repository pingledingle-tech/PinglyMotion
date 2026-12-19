// OpenCollar test round 3 (19 Dec 2026): two patterns that are not mistakes. The attach handler only tells the
// wearer (llGetOwner), who is not told anything at a logout, and "if (a != b) return FALSE;" checks the lengths of two
// lists before their items are compared
key g_kWearer;
integer same(list a, list b)
{
    if (a != b) return FALSE;
    integer i;
    for (i = 0; i < llGetListLength(a); ++i)
        if (llList2String(a, i) != llList2String(b, i)) return FALSE;
    return TRUE;
}
default
{
    state_entry()
    {
        g_kWearer = llGetOwner();
    }
    attach(key id)
    {
        if (id == NULL_KEY) llInstantMessage(g_kWearer, "Collar taken off.");
        else if (same([1, 2], [1, 2])) llOwnerSay("Same");
    }
}
