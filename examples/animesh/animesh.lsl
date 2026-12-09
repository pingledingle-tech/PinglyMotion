// Animesh player (PinglyMotion, WP-32): makes an Animesh object (a pet, a creature, an NPC) play the animations
// in its contents. Touch it to play the next one; or let it change by itself every LOOP_SECONDS.
// How to use it: examples/animesh/README.md. Checked and run with the Pingly LSL/RLV Script Checker (pinglyscript);
// a pass there is a result in the sandbox, not in Second Life.
// Licensed under the GNU General Public License version 2 or later.

// ---------- settings ----------
integer START_PLAYING = TRUE;   // play the first animation as soon as the object is rezzed or the script starts
integer TOUCH_TO_CHANGE = TRUE; // a touch plays the next animation (after the last comes the first again)
integer OWNER_ONLY = FALSE;     // TRUE: only the owner's touch changes it
float LOOP_SECONDS = 0.0;       // more than 0: change to the next animation by itself every so many seconds
integer SAY_NAME = TRUE;        // tell the owner which animation plays
// ---------- settings ----------

integer current = -1;           // the number of the animation that plays, -1 for none

stopAll()
{
    list playing = llGetObjectAnimationNames();
    integer i;
    integer n = llGetListLength(playing);
    for (i = 0; i < n; ++i) llStopObjectAnimation(llList2String(playing, i));
}

play(integer number)
{
    integer count = llGetInventoryNumber(INVENTORY_ANIMATION);
    stopAll();
    if (count == 0)
    {
        llOwnerSay("Put an animation in this object's contents, and tick Animated Mesh in its Features.");
        return;
    }
    current = number % count;
    string name = llGetInventoryName(INVENTORY_ANIMATION, current);
    llStartObjectAnimation(name);
    if (SAY_NAME) llOwnerSay("Playing \"" + name + "\" (" + (string)(current + 1) + " of " + (string)count + ").");
}

begin()
{
    if (START_PLAYING) play(0);
    else
    {
        current = -1;
        stopAll();
    }
    llSetTimerEvent(LOOP_SECONDS); // 0 (the default) turns the timer off
}

default
{
    state_entry()
    {
        begin();
    }

    on_rez(integer start_param)
    {
        begin();
    }

    touch_start(integer total)
    {
        if (!TOUCH_TO_CHANGE) return;
        if (OWNER_ONLY && llDetectedKey(0) != llGetOwner()) return;
        play(current + 1);
    }

    timer()
    {
        play(current + 1);
    }

    changed(integer change)
    {
        // a new or removed animation: start again from the first
        if (change & CHANGED_INVENTORY) begin();
        if (change & CHANGED_OWNER) llResetScript();
    }
}
