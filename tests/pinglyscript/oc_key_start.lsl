// OpenCollar stress test, 6 Dec 2026 (new warning 1): a key without a start value is "", not NULL_KEY
key g_kOwner;
key g_kLeash = NULL_KEY;
default
{
    state_entry()
    {
        if (g_kOwner == NULL_KEY) llOwnerSay("no owner");
        if (g_kLeash != NULL_KEY) llOwnerSay("leashed");
    }
}
