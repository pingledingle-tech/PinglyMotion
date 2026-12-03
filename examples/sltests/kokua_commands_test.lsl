// Kokua command test (WP-08). Does the viewer answer these commands? Wear it as a HUD or rez it
// in a box, touch it, and read the lines that start with RESULTAT in local chat.
//
// Needs: RLV on in the viewer. Run it in Kokua first, then (optional) in Firestorm to compare.
// It changes nothing lasting: the only restriction it sets is cleared at the end.
// How to use (plain words, in Norwegian): README.md in the same folder.
//
// Licensed under the GNU General Public License version 2 or later.

integer gChan;
integer gHandle;
list gQueries = ["getcam_zoom", "getcam_zoommax", "getcam_zoommin", "getcommand:setsphere", "versionnum"];
integer gIndex;

ask()
{
    if (gIndex >= llGetListLength(gQueries))
    {
        llSetTimerEvent(0.0);
        llOwnerSay("RESULTAT done");
        llListenRemove(gHandle);
        return;
    }
    llOwnerSay("@" + llList2String(gQueries, gIndex) + "=" + (string)gChan);
    llSetTimerEvent(3.0);
}

default
{
    state_entry()
    {
        gChan = 1000 + (integer)llFrand(60000.0);
        llOwnerSay("Kokua command test ready. Touch to start.");
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        llListenRemove(gHandle);
        gHandle = llListen(gChan, "", llGetOwner(), "");
        gIndex = 0;
        llOwnerSay("RESULTAT start (only the viewer's own answers count)");
        ask();
    }

    listen(integer channel, string name, key id, string msg)
    {
        llOwnerSay("RESULTAT " + llList2String(gQueries, gIndex) + " answered: [" + msg + "]");
        gIndex++;
        ask();
    }

    timer()
    {
        llSetTimerEvent(0.0);
        llOwnerSay("RESULTAT " + llList2String(gQueries, gIndex) + " no answer in 3 seconds (the viewer does not know it)");
        gIndex++;
        ask();
    }
}
