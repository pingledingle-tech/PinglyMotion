// PinglyMotion pose ball template (WP-17, examples/sit/README.md)
//
// How to use it:
// 1. Export your animation from PinglyMotion (File > Export for Second Life (.anim)) and upload it in Second Life.
// 2. Rez a small prim, put this script and the animation into its contents.
// 3. Sit on the prim: the first animation in the contents plays. Stand up: it stops.
//
// Only one animation is used: the first one, sorted by name. You never type its name.
// Change the settings below to move the avatar and to change the texts.

// ---------- settings ----------
vector   SIT_OFFSET   = <0.0, 0.0, 0.5>;  // where the avatar sits, from the centre of the prim (metres)
vector   SIT_ROTATION = <0.0, 0.0, 0.0>;  // which way the avatar faces, in degrees (x, y, z)
string   HOVER_TEXT   = "Sit here";       // text above the ball while it is free ("" for none)
vector   TEXT_COLOR   = <1.0, 1.0, 1.0>;  // colour of that text
string   SIT_TEXT     = "Sit";            // word in the right-click menu instead of "Sit Here"
integer  HIDE_WHEN_SAT = TRUE;            // TRUE: the ball turns invisible while someone sits
// ---------- end of settings ----------

key    gSitter = NULL_KEY;   // the avatar on the sit target
string gAnim   = "";         // the animation that plays

showBall(integer visible)
{
    if (HIDE_WHEN_SAT) llSetAlpha((float)visible, ALL_SIDES);
    if (visible) llSetText(HOVER_TEXT, TEXT_COLOR, 1.0);
    else llSetText("", TEXT_COLOR, 0.0);
}

stopPose()
{
    if (gAnim != "" && gSitter != NULL_KEY)
    {
        if (llGetPermissionsKey() == gSitter && (llGetPermissions() & PERMISSION_TRIGGER_ANIMATION))
            llStopAnimation(gAnim);
    }
    gSitter = NULL_KEY;
    showBall(TRUE);
}

default
{
    state_entry()
    {
        llSitTarget(SIT_OFFSET, llEuler2Rot(SIT_ROTATION * DEG_TO_RAD));
        llSetSitText(SIT_TEXT);
        llSetClickAction(CLICK_ACTION_SIT);   // a left click sits, as on every pose ball
        gAnim = llGetInventoryName(INVENTORY_ANIMATION, 0);
        if (gAnim == "") llOwnerSay("Put an animation into this object. Nothing will play until you do.");
        else llOwnerSay("Ready: sitting plays \"" + gAnim + "\".");
        showBall(TRUE);
    }

    on_rez(integer param)
    {
        llResetScript();
    }

    changed(integer change)
    {
        if (change & CHANGED_INVENTORY)
        {
            llResetScript();   // a new animation was dropped in: use it
        }
        if (change & CHANGED_LINK)
        {
            key avatar = llAvatarOnSitTarget();
            if (avatar != NULL_KEY && gSitter == NULL_KEY)
            {
                gSitter = avatar;
                showBall(FALSE);
                if (gAnim != "") llRequestPermissions(avatar, PERMISSION_TRIGGER_ANIMATION);
            }
            else if (avatar == NULL_KEY && gSitter != NULL_KEY)
            {
                stopPose();
            }
        }
    }

    run_time_permissions(integer perms)
    {
        if ((perms & PERMISSION_TRIGGER_ANIMATION) && llGetPermissionsKey() == gSitter)
        {
            llStopAnimation("sit");   // the viewer's own sit pose would mix with ours
            llStartAnimation(gAnim);
        }
    }
}
