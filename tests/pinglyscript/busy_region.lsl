// A busy region (29 Dec 2026): the frame rate looks healthy, but not every script gets its turn in every frame. In an ordinary
// busy region the job stays quick; in the worst region measured (overloaded_region.json) it takes almost five times as long.
default
{
    state_entry()
    {
        llOwnerSay("scripts run " + (string)llRound(llGetSimStats(SIM_STAT_SCRIPT_RUN_PCT)) + " percent at "
            + (string)llRound(llGetRegionFPS()) + " fps");
        float start = llGetTime();
        integer i;
        string text;
        list numbers;
        for (i = 0; i < 100; ++i)
        {
            text = (string)i + text;
            numbers += i;
        }
        if (llGetTime() - start > 0.08) llOwnerSay("slow job");
        else llOwnerSay("quick job " + (string)(llStringLength(text) + llGetListLength(numbers)));
    }
}
