// OpenCollar test round 3 (19 Dec 2026, as in oc_capture): the key is compared with "" in one place, but also set to
// "" and later tested against NULL_KEY alone, which is FALSE for the empty key: key-not-null still warns
key g_kCaptor;
default
{
    touch_start(integer n)
    {
        if (g_kCaptor == "") g_kCaptor = llDetectedKey(0);
        else g_kCaptor = "";
    }
    timer()
    {
        if (g_kCaptor != NULL_KEY) llOwnerSay("Captor set");
    }
}
