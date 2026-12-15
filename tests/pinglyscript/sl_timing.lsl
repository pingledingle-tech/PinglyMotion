// Example for the "timing" option (15 Dec 2026, docs/SCRIPT_LAB.md "Time like a real region"): a watcher that
// counts late timer ticks, warns when the region is slow and says when it crossed into another region.
// Licensed under the GNU General Public License version 2 or later.

float RATE = 1.0;       // seconds between ticks
float LATE = 0.2;       // a tick this much later than RATE counts as late
float SLOW_FPS = 40.0;  // below this frame rate the region is slow

float gLast;
integer gLate;
integer gSlow;

default
{
    state_entry()
    {
        gLast = llGetTime();
        llSetTimerEvent(RATE);
    }

    timer()
    {
        float now = llGetTime();
        if (now - gLast > RATE + LATE) ++gLate;
        gLast = now;
        float fps = llGetRegionFPS();
        if (fps < SLOW_FPS && !gSlow) llOwnerSay("Region is slow: " + (string)llRound(fps) + " fps");
        gSlow = fps < SLOW_FPS;
    }

    changed(integer change)
    {
        if (change & CHANGED_REGION) llOwnerSay("Now in " + llGetRegionName());
    }

    touch_start(integer n)
    {
        llOwnerSay("Late ticks: " + (string)gLate);
    }
}
