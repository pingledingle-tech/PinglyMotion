// PinglyMotion furniture template (WP-17, examples/sit/README.md)
//
// How to use it:
// 1. Export your animations from PinglyMotion (File > Export for Second Life (.anim)) and upload them in Second Life.
// 2. Put this script and the animations into the contents of a chair, bed, sofa or any prim.
// 3. Sit on it: the first animation (sorted by name) plays and a menu lists all of them.
//    Touch the object to get the menu again. "Stand" stands you up.
//
// One script animates one avatar (a Second Life rule). For two people, link two prims
// and put this script, with the animations, into each of them.

// ---------- settings ----------
vector  SIT_OFFSET   = <0.0, 0.0, 0.5>;  // where the avatar sits, from the centre of the prim (metres)
vector  SIT_ROTATION = <0.0, 0.0, 0.0>;  // which way the avatar faces, in degrees (x, y, z)
string  SIT_TEXT     = "Sit";            // word in the right-click menu instead of "Sit Here"
integer MENU_ON_SIT  = TRUE;             // TRUE: the menu opens by itself when someone sits
integer OWNER_CHOOSES = TRUE;            // TRUE: the owner may choose too, not only the sitter
float   MENU_TIMEOUT = 60.0;             // seconds before an unanswered menu stops listening
// ---------- end of settings ----------

key     gSitter  = NULL_KEY;  // the avatar on the sit target
string  gAnim    = "";        // the animation that plays now
integer gPage    = 0;         // the menu page shown last
integer gChannel = 0;         // the menu channel, new for each object
integer gListen  = 0;         // the open listen, 0 when none

integer animCount()
{
    return llGetInventoryNumber(INVENTORY_ANIMATION);
}

// The button text for an animation: a dialog button holds at most 24 characters.
string buttonFor(string name)
{
    return llGetSubString(name, 0, 23);
}

closeMenu()
{
    if (gListen) llListenRemove(gListen);
    gListen = 0;
    llSetTimerEvent(0.0);
}

showMenu(key who)
{
    integer count = animCount();
    if (count == 0)
    {
        llRegionSayTo(who, 0, "There are no animations in this object yet.");
        return;
    }
    integer pages = (count + 8) / 9;
    if (gPage >= pages) gPage = 0;
    if (gPage < 0) gPage = pages - 1;

    list buttons = [];
    integer i = gPage * 9;
    integer last = i + 9;
    if (last > count) last = count;
    for (; i < last; ++i) buttons += buttonFor(llGetInventoryName(INVENTORY_ANIMATION, i));

    list nav = ["Stand"];
    if (pages > 1) nav = ["<< Back", "Stand", "Next >>"];

    string text = "Choose an animation";
    if (pages > 1) text += " (page " + (string)(gPage + 1) + " of " + (string)pages + ")";
    if (gAnim != "") text += "\nNow: " + gAnim;

    closeMenu();
    gListen = llListen(gChannel, "", who, "");
    llDialog(who, text, nav + buttons, gChannel);
    llSetTimerEvent(MENU_TIMEOUT);
}

// Plays the animation with this button text from the page shown; TRUE when one was found.
integer playButton(string button)
{
    integer count = animCount();
    integer i = gPage * 9;
    integer last = i + 9;
    if (last > count) last = count;
    for (; i < last; ++i)
    {
        string name = llGetInventoryName(INVENTORY_ANIMATION, i);
        if (buttonFor(name) == button)
        {
            play(name);
            return TRUE;
        }
    }
    return FALSE;
}

play(string name)
{
    if (gSitter == NULL_KEY) return;
    if (llGetPermissionsKey() != gSitter || !(llGetPermissions() & PERMISSION_TRIGGER_ANIMATION)) return;
    if (gAnim != "" && gAnim != name) llStopAnimation(gAnim);
    gAnim = name;
    llStartAnimation(gAnim);
}

standUp()
{
    closeMenu();
    if (gSitter != NULL_KEY && gAnim != "")
    {
        if (llGetPermissionsKey() == gSitter && (llGetPermissions() & PERMISSION_TRIGGER_ANIMATION))
            llStopAnimation(gAnim);
    }
    gSitter = NULL_KEY;
    gAnim = "";
    gPage = 0;
}

default
{
    state_entry()
    {
        llSitTarget(SIT_OFFSET, llEuler2Rot(SIT_ROTATION * DEG_TO_RAD));
        llSetSitText(SIT_TEXT);
        gChannel = -1000000 - (integer)llFrand(1000000.0);
        integer count = animCount();
        if (count == 0) llOwnerSay("Put one or more animations into this object.");
        else llOwnerSay("Ready: " + (string)count + " animation(s) to choose from.");
    }

    on_rez(integer param)
    {
        llResetScript();
    }

    changed(integer change)
    {
        if (change & CHANGED_INVENTORY)
        {
            if (gSitter == NULL_KEY) llResetScript();   // new animations: start over with them
        }
        if (change & CHANGED_LINK)
        {
            key avatar = llAvatarOnSitTarget();
            if (avatar != NULL_KEY && gSitter == NULL_KEY)
            {
                gSitter = avatar;
                if (animCount() > 0) llRequestPermissions(avatar, PERMISSION_TRIGGER_ANIMATION);
            }
            else if (avatar == NULL_KEY && gSitter != NULL_KEY)
            {
                standUp();
            }
        }
    }

    run_time_permissions(integer perms)
    {
        if ((perms & PERMISSION_TRIGGER_ANIMATION) && llGetPermissionsKey() == gSitter)
        {
            llStopAnimation("sit");   // the viewer's own sit pose would mix with ours
            play(llGetInventoryName(INVENTORY_ANIMATION, 0));
            if (MENU_ON_SIT) showMenu(gSitter);
        }
    }

    touch_start(integer total)
    {
        key who = llDetectedKey(0);
        if (gSitter == NULL_KEY)
        {
            llRegionSayTo(who, 0, "Sit on me first (right-click > " + SIT_TEXT + ").");
            return;
        }
        if (who == gSitter || (OWNER_CHOOSES && who == llGetOwner())) showMenu(who);
    }

    listen(integer channel, string name, key id, string message)
    {
        if (gSitter == NULL_KEY) { closeMenu(); return; }
        if (message == "Stand")
        {
            key sitter = gSitter;
            closeMenu();
            llUnSit(sitter);   // changed() follows and stops the animation
            return;
        }
        if (message == "Next >>") { ++gPage; showMenu(id); return; }
        if (message == "<< Back") { --gPage; showMenu(id); return; }
        if (playButton(message)) showMenu(id);
    }

    timer()
    {
        closeMenu();
    }
}
