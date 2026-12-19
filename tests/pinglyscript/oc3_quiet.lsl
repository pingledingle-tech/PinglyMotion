// OpenCollar test round 3 (19 Dec 2026): "if (a != b) return FALSE;" checks that two lists have the same length (in
// LSL != between lists compares only their lengths) before their items are compared, so it is no list-compare mistake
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
    touch_start(integer n)
    {
        if (same([1, 2], [1, 2])) llOwnerSay("Same");
    }
}
