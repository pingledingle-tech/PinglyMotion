// Test script for the figure on the Script Lab web page (WP-28, tools/web/scriptlab/figure_test.mjs).
// Once a second: starts "wave", starts "dance1", stops "dance1", stops "wave". So the figure waves from 1 s,
// dances from 2 s, waves again from 3 s and stands from 4 s.
integer step;

default
{
    state_entry()
    {
        llRequestPermissions(llGetOwner(), PERMISSION_TRIGGER_ANIMATION);
    }

    run_time_permissions(integer perms)
    {
        if (perms & PERMISSION_TRIGGER_ANIMATION) llSetTimerEvent(1.0);
    }

    timer()
    {
        step += 1;
        if (step == 1) llStartAnimation("wave");
        else if (step == 2) llStartAnimation("dance1");
        else if (step == 3) llStopAnimation("dance1");
        else
        {
            llStopAnimation("wave");
            llSetTimerEvent(0.0);
            llOwnerSay("Done.");
        }
    }
}
