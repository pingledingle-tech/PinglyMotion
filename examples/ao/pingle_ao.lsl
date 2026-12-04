// Pingle AO: a pose HUD for Second Life, built for PinglyMotion (WP-04, docs/packages/WP-04-pingle-ao.md).
//
// Wear it as a HUD. Touch it for the menu (or touch a button prim named like a pose, or "Hover").
// The pose animations go in the AO's contents, named exactly like the poses: Stand, Bundle, Kne,
// Kneel up, TT Bow, Doggie, Belly, Lay, Crawl (and Crawl walk, and the neck layer Neck). Reset gives
// back Second Life's own animations.
//
// Hover (RLV @adjustheight, in centimetres) is the owner's own hand value, kept in the AO's linkset data:
//   hover:base:<pose>       start value per pose (from PinglyMotion; the table BASE below when not set)
//   hover:outfit:<outfit>   offset for one outfit, added to every pose of that outfit
//   hover:<outfit>:<pose>   the value saved for exactly that pose and outfit; it wins over the two above
// So: hover = hover:<outfit>:<pose> when saved, else base + outfit offset.
//   sit:<pose>              "ground" or "stand": how the pose is played (see GROUND_POSES)
// A "stand" pose replaces Standing and Turning. A "ground" pose replaces Sitting on Ground and the AO sits
// the avatar on the ground with RLV @sitground=force; choosing a "stand" pose after it stands up again
// (@unsit=force), but never while sitting on an object. Change it per pose in Setup.
// Outfit: Setup > Outfit chooses the outfit worn now, or adds one (a name you type) or removes one.
//   ao:outfits              the outfit names, separated by "|"; ao:outfit is the one worn now
// Restraints (owner's wish; the details are a suggestion): before a ground pose the AO looks at the names of the
// worn attachments. When one looks like a restraint (RESTRAINT_WORDS), the restraint may have its own ground sit
// animation and its own height (@adjustheight), so the AO only sits down: no animation of its own, no hover,
// no crawl. Set RESTRAINT_CHECK to FALSE to turn this off.
// Sitting on an object (suggestion): the furniture decides the height, so the AO sends no hover while
// llGetAgentInfo says AGENT_ON_OBJECT; when the avatar stands up it sends the pose's hover again.
// Set LEAVE_HOVER_ON_OBJECT to FALSE to turn this off.
// Crawl (suggestion for the details): a move key in a ground pose stands up (@unsit=force) and crawls with
// the animation "Crawl walk" at the Crawl pose's hover; letting go sits down in the pose again
// (@sitground=force) at the pose's hover. The Crawl pose itself also walks with "Crawl walk".
// Neck layer (the old HUD's neck_0): the animation "Neck" (priority 5, only neck and head) plays on top of the poses
// in NECK_POSES, so the head looks forward instead of hanging; it stops with any other pose and with Reset.
// Hover menu: the buttons move the hover at once (the RLV "slider"); Save keeps it for this pose and
// outfit; Save outfit keeps the difference for every pose of the outfit; Clear forgets this pose's value.
//
// Nothing here was tried in Second Life. It was checked in PinglyMotion's Script Lab sandbox only
// (tests/tst_pingleao.cpp). RLV must be on in the viewer; the region must allow hover.
//
// Licensed under the GNU General Public License version 2 or later.

list POSES = ["Stand", "Bundle", "Kne", "Kneel up", "TT Bow", "Doggie", "Belly", "Lay", "Crawl", "Reset"];
// start hover per pose in cm, same order as POSES: PinglyMotion's suggest_hover for each animation in this folder
// (lowest contact point on the floor, default shape; a start value only, the owner sets the real one with Hover and
// Save). Not the old HUD's hand values: those belonged to other, bought animations.
list BASE = [0.0, -0.3, -0.3, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
// the states a standing pose replaces, so nothing jumps when turning
list STAND_STATES = ["Standing", "Turning Left", "Turning Right"];
// suggestion (not decided by the owner): the poses that start as ground sit; Setup changes it per pose
list GROUND_POSES = ["Bundle", "Kne", "Kneel up", "TT Bow", "Doggie", "Belly", "Lay"];
// crawling: the pose whose animation is the crawl's idle and whose hover the crawl uses, the walking
// animation, the states it replaces, and how long after the last move key the AO sits down again (seconds)
string CRAWL_POSE = "Crawl";
string CRAWL_WALK = "Crawl walk";
list WALK_STATES = ["Walking", "Running"];
// the neck layer: its animation and the poses it plays on top of (the head would hang in them without it)
string NECK_ANIM = "Neck";
list NECK_POSES = ["Doggie", "Belly", "Crawl"];
float CRAWL_STOP_DELAY = 0.6;   // suggestion
integer MOVE_KEYS = 0xF;        // CONTROL_FWD | CONTROL_BACK | CONTROL_LEFT | CONTROL_RIGHT
// suggestion: no hover while sitting on an object; how often the AO looks whether that changed (seconds)
integer LEAVE_HOVER_ON_OBJECT = TRUE;
// suggestion: words in a worn attachment's name (lower case) that mean a restraint
integer RESTRAINT_CHECK = TRUE;
list RESTRAINT_WORDS = ["restraint", "cuff", "shackle", "rope", "bind", "hogtie"];
float POLL = 2.0;

string DEFAULT_OUTFIT = "Standard";
integer MAX_OUTFITS = 9;   // one menu page
// hover limits in cm (the viewer's own limits were not checked; see "Not tested" in WP-04)
float HOVER_MIN = -200.0;
float HOVER_MAX = 200.0;

integer PERMS = 0x8014;   // PERMISSION_OVERRIDE_ANIMATIONS | PERMISSION_TRIGGER_ANIMATION | PERMISSION_TAKE_CONTROLS

integer gMenuChannel;
string gPose = "";       // the pose chosen now ("" = none yet)
string gOutfit = "";     // the outfit worn now
float gHover = 0.0;      // the hover sent last (cm), saved or not
string gMode = "";       // how the current pose plays: "stand", "ground" or "" (none yet)
integer gCrawling = FALSE;  // TRUE while crawling out of a ground pose
integer gWalkSet = FALSE;   // TRUE while WALK_STATES are overridden
integer gStopPending = FALSE;  // TRUE between letting go of the move keys and sitting down again
integer gHeld = FALSE;      // TRUE while a hover is held back because the avatar sits on an object
integer gNeck = FALSE;      // TRUE while the neck layer plays
string gMenu = "";          // the menu open now, for answers that are names: "outfit", "remove", "newoutfit"

say(string text)
{
    llOwnerSay(text);
}

// a hover value with one decimal: -21.0, 2.5, -0.1
string fmt(float cm)
{
    integer t = llRound(cm * 10.0);
    string sign = "";
    if (t < 0)
    {
        sign = "-";
        t = -t;
    }
    return sign + (string)(t / 10) + "." + (string)(t % 10);
}

// the same with a plus sign for an offset
string signed(float cm)
{
    if (llRound(cm * 10.0) > 0) return "+" + fmt(cm);
    return fmt(cm);
}

float clampHover(float cm)
{
    if (cm < HOVER_MIN) return HOVER_MIN;
    if (cm > HOVER_MAX) return HOVER_MAX;
    return cm;
}

float baseHover(string pose)
{
    string v = llLinksetDataRead("hover:base:" + pose);
    if (v != "") return (float)v;
    integer i = llListFindList(POSES, [pose]);
    if (i < 0) return 0.0;
    return llList2Float(BASE, i);
}

float outfitOffset()
{
    return (float)llLinksetDataRead("hover:outfit:" + gOutfit);
}

string savedHover(string pose)
{
    return llLinksetDataRead("hover:" + gOutfit + ":" + pose);
}

float hoverFor(string pose)
{
    string v = savedHover(pose);
    if (v != "") return (float)v;
    return baseHover(pose) + outfitOffset();
}

integer holdHover()
{
    return LEAVE_HOVER_ON_OBJECT && (llGetAgentInfo(llGetOwner()) & AGENT_ON_OBJECT);
}

sendHover(float cm)
{
    gHover = (float)fmt(clampHover(cm));   // rounded to 0.1 cm, so steps never drift
    gHeld = holdHover();
    if (!gHeld) llOwnerSay("@adjustheight:" + fmt(gHover) + "=force");
}

// every POLL seconds: after standing up from an object, the held hover is sent
poll()
{
    if (gHeld && !holdHover()) sendHover(gHover);
}

integer mayOverride()
{
    return (llGetPermissions() & PERMISSION_OVERRIDE_ANIMATIONS) != 0;
}

askPermissions()
{
    if (llGetAttached()) llRequestPermissions(llGetOwner(), PERMS);
}

resetStates(list states)
{
    integer i;
    for (i = 0; i < llGetListLength(states); ++i) llResetAnimationOverride(llList2String(states, i));
}

// "ground" or "stand" for a pose: the saved choice, else the list above
string sitMode(string pose)
{
    string v = llLinksetDataRead("sit:" + pose);
    if (v != "") return v;
    if (llListFindList(GROUND_POSES, [pose]) != -1) return "ground";
    return "stand";
}

integer onObject()
{
    return (llGetAgentInfo(llGetOwner()) & AGENT_ON_OBJECT) != 0;
}

integer hasAnimation(string pose)
{
    if (llGetInventoryType(pose) == INVENTORY_ANIMATION) return TRUE;
    say("The animation \"" + pose + "\" is missing. Put it in the AO's contents.");
    return FALSE;
}

setStates(list states, string animation)
{
    integer i;
    for (i = 0; i < llGetListLength(states); ++i) llSetAnimationOverride(llList2String(states, i), animation);
}

// walk with the crawl, or give walking back
crawlWalk(integer on)
{
    if (on)
    {
        if (llGetInventoryType(CRAWL_WALK) == INVENTORY_ANIMATION)
        {
            setStates(WALK_STATES, CRAWL_WALK);
            gWalkSet = TRUE;
        }
        else say("The animation \"" + CRAWL_WALK + "\" is missing. Put it in the AO's contents.");
    }
    else if (gWalkSet)
    {
        resetStates(WALK_STATES);
        gWalkSet = FALSE;
    }
}

startCrawl()
{
    gCrawling = TRUE;
    llOwnerSay("@unsit=force");
    if (llGetInventoryType(CRAWL_POSE) == INVENTORY_ANIMATION) setStates(STAND_STATES, CRAWL_POSE);
    crawlWalk(TRUE);
    sendHover(hoverFor(CRAWL_POSE));
}

stopCrawl()
{
    gCrawling = FALSE;
    gStopPending = FALSE;
    crawlWalk(FALSE);
    resetStates(STAND_STATES);
    if (onObject()) return;
    llOwnerSay("@sitground=force");
    sendHover(hoverFor(gPose));
}

// the neck layer plays on top of the poses in NECK_POSES and stops with every other pose
neckLayer(string pose)
{
    integer want = llListFindList(NECK_POSES, [pose]) != -1 && llGetInventoryType(NECK_ANIM) == INVENTORY_ANIMATION
        && (llGetPermissions() & PERMISSION_TRIGGER_ANIMATION) != 0;
    if (want && !gNeck)
    {
        llStartAnimation(NECK_ANIM);
        gNeck = TRUE;
    }
    else if (!want && gNeck)
    {
        llStopAnimation(NECK_ANIM);
        gNeck = FALSE;
    }
}

// the name of a worn attachment that looks like a restraint, or ""
string wornRestraint()
{
    if (!RESTRAINT_CHECK) return "";
    list worn = llGetAttachedList(llGetOwner());
    integer i;
    integer w;
    for (i = 0; i < llGetListLength(worn); ++i)
    {
        string name = llList2String(llGetObjectDetails(llList2Key(worn, i), [OBJECT_NAME]), 0);
        string low = llToLower(name);
        for (w = 0; w < llGetListLength(RESTRAINT_WORDS); ++w)
            if (llSubStringIndex(low, llList2String(RESTRAINT_WORDS, w)) != -1) return name;
    }
    return "";
}

setPose(string pose)
{
    if (!mayOverride())
    {
        say("The AO has no permission yet. Take it off and wear it again.");
        askPermissions();
        return;
    }
    string mode = sitMode(pose);
    if (pose == "Reset") mode = "stand";
    if (mode == "ground" && onObject())
    {
        say("You sit on something. " + pose + " plays when you sit on the ground.");
        return;
    }
    if (gCrawling)
    {
        gCrawling = FALSE;
        gStopPending = FALSE;
        llSetTimerEvent(POLL);
        if (mode == "ground") resetStates(STAND_STATES);
    }
    gPose = pose;
    llLinksetDataWrite("ao:pose", pose);
    crawlWalk(FALSE);
    if (mode == "ground")
    {
        string restraint = wornRestraint();
        if (gMode == "stand") resetStates(STAND_STATES);
        if (restraint != "")
        {
            llResetAnimationOverride("Sitting on Ground");
            llOwnerSay("@sitground=force");
            say("You wear " + restraint + ". The AO only sits you down and leaves the animation and the hover to it.");
            gMode = mode;
            neckLayer("");
            return;
        }
        if (hasAnimation(pose)) llSetAnimationOverride("Sitting on Ground", pose);
        llOwnerSay("@sitground=force");
    }
    else
    {
        if (gMode == "ground")
        {
            llResetAnimationOverride("Sitting on Ground");
            if (!onObject()) llOwnerSay("@unsit=force");
        }
        if (pose == "Reset") resetStates(STAND_STATES);
        else if (hasAnimation(pose)) setStates(STAND_STATES, pose);
        if (pose == CRAWL_POSE) crawlWalk(TRUE);
    }
    gMode = mode;
    neckLayer(pose);
    sendHover(hoverFor(pose));
}

setupMenu()
{
    gMenu = "";
    string text = "Setup\nOutfit: " + gOutfit;
    if (gPose == "" || gPose == "Reset")
    {
        llDialog(llGetOwner(), text, ["Outfit", "Back"], gMenuChannel);
        return;
    }
    text += "\n" + gPose + " plays ";
    if (sitMode(gPose) == "ground") text += "as ground sit (replaces Sitting on Ground).";
    else text += "standing (replaces Standing and Turning).";
    llDialog(llGetOwner(), text, ["Ground sit", "Standing", "Outfit", "Back"], gMenuChannel);
}

list outfits()
{
    list names = llParseString2List(llLinksetDataRead("ao:outfits"), ["|"], []);
    if (llListFindList(names, [DEFAULT_OUTFIT]) == -1) names = [DEFAULT_OUTFIT] + names;
    return names;
}

outfitMenu()
{
    gMenu = "outfit";
    list names = outfits();
    list buttons = names;
    if (llGetListLength(names) < MAX_OUTFITS) buttons += ["New outfit"];
    if (llGetListLength(names) > 1) buttons += ["Remove"];
    llDialog(llGetOwner(), "Outfit worn now: " + gOutfit + "\nChoose the outfit you wear, so the AO uses its hover.",
        buttons + ["Back"], gMenuChannel);
}

chooseOutfit(string name)
{
    gOutfit = name;
    llLinksetDataWrite("ao:outfit", name);
    string text = "Outfit: " + name + ".";
    if (gPose != "")
    {
        if (gCrawling) sendHover(hoverFor(CRAWL_POSE));
        else sendHover(hoverFor(gPose));
        text += " Hover for " + gPose + ": " + fmt(gHover) + " cm.";
    }
    say(text);
}

// a typed outfit name: why it cannot be used, or "" when it can
string badOutfitName(string name)
{
    if (name == "") return "The name is empty.";
    if (llStringLength(name) > 20) return "Use at most 20 letters.";
    if (llSubStringIndex(name, ":") != -1 || llSubStringIndex(name, "|") != -1) return "Do not use : or | in the name.";
    if (llListFindList(["base", "outfit", "New outfit", "Remove", "Back"], [name]) != -1) return "That word is used by the AO. Choose another name.";
    if (llListFindList(outfits(), [name]) != -1) return "You already have that outfit.";
    return "";
}

addOutfit(string name)
{
    name = llStringTrim(name, STRING_TRIM);
    string bad = badOutfitName(name);
    if (bad != "")
    {
        say(bad);
        outfitMenu();
        return;
    }
    llLinksetDataWrite("ao:outfits", llDumpList2String(outfits() + [name], "|"));
    chooseOutfit(name);
    outfitMenu();
}

removeMenu()
{
    gMenu = "remove";
    list names = outfits();
    names = llDeleteSubList(names, llListFindList(names, [DEFAULT_OUTFIT]), llListFindList(names, [DEFAULT_OUTFIT]));
    llDialog(llGetOwner(), "Remove which outfit? Its saved hover goes too.", names + ["Back"], gMenuChannel);
}

removeOutfit(string name)
{
    list names = outfits();
    integer i = llListFindList(names, [name]);
    if (i == -1 || name == DEFAULT_OUTFIT) return;
    llLinksetDataWrite("ao:outfits", llDumpList2String(llDeleteSubList(names, i, i), "|"));
    llLinksetDataDelete("hover:outfit:" + name);
    for (i = 0; i < llGetListLength(POSES); ++i) llLinksetDataDelete("hover:" + name + ":" + llList2String(POSES, i));
    say("Removed the outfit " + name + ".");
    if (gOutfit == name) chooseOutfit(DEFAULT_OUTFIT);
}

setSitMode(string mode)
{
    llLinksetDataWrite("sit:" + gPose, mode);
    if (mode == "ground") say(gPose + " now plays as ground sit.");
    else say(gPose + " now plays standing.");
    setPose(gPose);
}

mainMenu()
{
    gMenu = "";
    string text = "Pingle AO\nOutfit: " + gOutfit;
    if (gPose != "") text += "\nPose: " + gPose + ", hover " + fmt(gHover) + " cm";
    llDialog(llGetOwner(), text, POSES + ["Hover", "Setup"], gMenuChannel);
}

hoverMenu()
{
    if (gPose == "")
    {
        say("Choose a pose first.");
        mainMenu();
        return;
    }
    gMenu = "";
    string text = "Hover for " + gPose + " in " + gOutfit + ": " + fmt(gHover) + " cm.\n";
    string saved = savedHover(gPose);
    if (saved != "") text += "Saved for this pose and outfit: " + fmt((float)saved) + " cm.\n";
    else text += "Start value " + fmt(baseHover(gPose)) + ", outfit " + signed(outfitOffset()) + ".\n";
    if (holdHover()) text += "You sit on something, so the AO does not send it now.\n";
    text += "Move it, then Save (this pose) or Save outfit (every pose in " + gOutfit + ").";
    // llDialog fills rows of three from the bottom left
    llDialog(llGetOwner(), text,
        ["-0.1", "+0.1", "Back", "-0.5", "+0.5", "Clear", "-1", "+1", "Save outfit", "-5", "+5", "Save"], gMenuChannel);
}

saveHover()
{
    llLinksetDataWrite("hover:" + gOutfit + ":" + gPose, fmt(gHover));
    say("Saved: " + gPose + " in " + gOutfit + ", hover " + fmt(gHover) + " cm.");
}

saveOutfit()
{
    float offset = gHover - baseHover(gPose);
    llLinksetDataWrite("hover:outfit:" + gOutfit, fmt(offset));
    llLinksetDataDelete("hover:" + gOutfit + ":" + gPose);
    say("Saved for every pose in " + gOutfit + ": " + signed(offset) + " cm. Poses with their own saved value keep it.");
}

clearHover()
{
    llLinksetDataDelete("hover:" + gOutfit + ":" + gPose);
    sendHover(hoverFor(gPose));
    say("Cleared: " + gPose + " in " + gOutfit + " uses " + fmt(gHover) + " cm again.");
}

default
{
    state_entry()
    {
        gMenuChannel = -1000000 - (integer)llFrand(1000000.0);
        llListen(gMenuChannel, "", llGetOwner(), "");
        gOutfit = llLinksetDataRead("ao:outfit");
        if (gOutfit == "") gOutfit = DEFAULT_OUTFIT;
        askPermissions();
    }

    attach(key id)
    {
        if (id != NULL_KEY) askPermissions();
    }

    changed(integer change)
    {
        if (change & CHANGED_OWNER) llResetScript();
    }

    run_time_permissions(integer perms)
    {
        if (!(perms & PERMISSION_OVERRIDE_ANIMATIONS)) return;
        if (perms & PERMISSION_TAKE_CONTROLS) llTakeControls(MOVE_KEYS, TRUE, TRUE);
        llSetTimerEvent(POLL);
        string pose = llLinksetDataRead("ao:pose");
        if (pose != "") setPose(pose);
    }

    control(key id, integer level, integer edge)
    {
        if (level & MOVE_KEYS)
        {
            if (gStopPending) llSetTimerEvent(POLL);
            gStopPending = FALSE;
            if (!gCrawling && gMode == "ground" && !onObject() && wornRestraint() == "") startCrawl();
        }
        else if (gCrawling)
        {
            gStopPending = TRUE;
            llSetTimerEvent(CRAWL_STOP_DELAY);
        }
    }

    timer()
    {
        if (gStopPending) stopCrawl();
        llSetTimerEvent(POLL);
        poll();
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        integer link = llDetectedLinkNumber(0);
        string button = "";
        if (link > 1) button = llGetLinkName(link);   // a button prim of a HUD with several prims
        if (llListFindList(POSES, [button]) != -1) setPose(button);
        else if (button == "Hover") hoverMenu();
        else mainMenu();
    }

    listen(integer channel, string name, key id, string message)
    {
        string menu = gMenu;
        gMenu = "";
        if (menu == "newoutfit")
        {
            addOutfit(message);
            return;
        }
        if (menu == "outfit" || menu == "remove")
        {
            if (message == "Back")
            {
                if (menu == "remove") outfitMenu();
                else setupMenu();
            }
            else if (menu == "outfit" && message == "New outfit")
            {
                gMenu = "newoutfit";
                llTextBox(llGetOwner(), "Name of the new outfit (at most 20 letters):", gMenuChannel);
            }
            else if (menu == "outfit" && message == "Remove") removeMenu();
            else if (llListFindList(outfits(), [message]) != -1)
            {
                if (menu == "outfit") chooseOutfit(message);
                else removeOutfit(message);
                outfitMenu();
            }
            return;
        }
        if (message == "Outfit") outfitMenu();
        else if (llListFindList(POSES, [message]) != -1)
        {
            setPose(message);
            mainMenu();
        }
        else if (message == "Hover") hoverMenu();
        else if (message == "Back") mainMenu();
        else if (message == "Setup") setupMenu();
        else if (gPose == "") mainMenu();
        else if (llListFindList(["-5", "-1", "-0.5", "-0.1", "+0.1", "+0.5", "+1", "+5"], [message]) != -1)
        {
            float step = (float)message;
            if (llGetSubString(message, 0, 0) == "+") step = (float)llDeleteSubString(message, 0, 0);
            sendHover(gHover + step);
            hoverMenu();
        }
        else if (message == "Save")
        {
            saveHover();
            hoverMenu();
        }
        else if (message == "Save outfit")
        {
            saveOutfit();
            hoverMenu();
        }
        else if (message == "Ground sit" || message == "Standing")
        {
            if (message == "Ground sit") setSitMode("ground");
            else setSitMode("stand");
            setupMenu();
        }
        else if (message == "Clear")
        {
            clearHover();
            hoverMenu();
        }
    }
}
