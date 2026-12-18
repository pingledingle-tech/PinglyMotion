// OpenCollar test round 2, gap 5 (as in oc_capture): a key tested for both start values gives no key-not-null,
// also where it is tested against NULL_KEY alone later (pinglyscript list of 11 Dec, item 5)
key g_kCaptor;
default
{
    touch_start(integer n)
    {
        if (g_kCaptor == NULL_KEY || g_kCaptor == "") g_kCaptor = llDetectedKey(0);
        else llOwnerSay("Captured by " + (string)g_kCaptor);
        if (g_kCaptor != NULL_KEY) llOwnerSay("Captor set");
    }
}
