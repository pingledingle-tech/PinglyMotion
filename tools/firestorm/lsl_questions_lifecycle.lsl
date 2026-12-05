// PinglyMotion: LSL questions for Second Life, part 4: what an object keeps when it is taken, rezzed again,
// copied, reset, rezzed by another object and given to another avatar (WP-09). The sandbox makes documented choices here (docs/CONTROL.md,
// "Objects in the world" and "Objects that are copied and given"); one real run checks them.
//
// What it does: the box says what it still knows after each thing you do with it, in local chat, one line each,
// in lines that start with "LSLREF|". Copy the chat lines and give them to the project:
// tools/firestorm/compare_lsl_chat.py --test tools/firestorm/lsl_questions_lifecycle.json runs THE SAME STEPS in
// the PinglyMotion sandbox and lists every answer that is not the same. An answer can also differ in its name
// (the name holds a count): then the line shows as ONLY-SL and ONLY-BOX, and that is a difference too.
//
// Safety, in plain words:
//   - It names itself "Q box", writes a few counters into its own linkset data and listens to you on channel 7.
//   - "/7 rez" rezzes the first object in its Contents once, half a metre above it. Nothing else is rezzed.
//   - It sends no money, message or email to anyone, gives nothing by itself, teleports and wears nothing.
//   - No answer holds your name, a key or a place.
//
// How (the steps are also in docs/testing/next-beta.md, WP-09):
//   1. Make a box (Build > Create). Open it, make a new script in Contents, delete everything in it, paste this
//      file, Save. Open nearby chat.
//   2. Touch the box.
//   3. Take the box (right-click > Take), then drag "Q box" from your inventory to the ground.
//   4. Copy it: Edit, hold Shift and drag an arrow. Touch both boxes, one after the other.
//   5. Delete one of the two boxes (either). Say "/7 reset" in chat.
//   6. Drag "Q box" from your inventory into the box's Contents. Say "/7 rez".
//   7. Copy every line from nearby chat (select, Ctrl+C). Delete the boxes.
//   8. Give "Q box" from your inventory to your second avatar (drag it onto their profile). As the second avatar,
//      accept it and drag it to the ground. Copy that avatar's nearby chat too: the box now speaks to its new owner.
//      Delete the box and "Q box" in both inventories.
// Not tested in Second Life by the project (it cannot run a viewer); the first run is the test.

integer gTouches = 0;   // a global: is it kept when the box is taken, copied, reset or rezzed by an object?
string gKey = "";       // the key the box had when it last spoke
string gOwner = "";     // the owner when it last spoke
integer gListen = 0;

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

integer bump(string name)
{
    integer n = (integer)llLinksetDataRead(name) + 1;
    llLinksetDataWrite(name, (string)n);
    return n;
}

// "same", "new" or "unknown": the key now against the key when the box last spoke
string keyNow()
{
    if (gKey == "") return "unknown";
    if (llGetKey() == (key)gKey) return "same";
    return "new";
}

report(string prefix)
{
    say(prefix + "_key", keyNow());
    say(prefix + "_global_touches", (string)gTouches);
    say(prefix + "_lsd_touches", (string)((integer)llLinksetDataRead("q_touches")));
    say(prefix + "_had_listen", (string)(gListen != 0));
    gKey = (string)llGetKey();
    gOwner = (string)llGetOwner();
    llListenRemove(gListen);
    gListen = llListen(7, "", llGetOwner(), "");
}

// who rezzed this object: "avatar" (the owner), "object", "none" or "other"
string rezzer()
{
    key k = llList2Key(llGetObjectDetails(llGetKey(), [OBJECT_REZZER_KEY]), 0);
    if (k == NULL_KEY) return "none";
    if (k == llGetOwner()) return "avatar";
    if (llList2Key(llGetObjectDetails(k, [OBJECT_OWNER]), 0) == llGetOwner()) return "object";
    return "other";
}

default
{
    state_entry()
    {
        llSetObjectName("Q box");
        report("start" + (string)bump("q_starts"));
    }

    on_rez(integer param)
    {
        // a rez in Second Life always gives a new key; the sandbox also raises on_rez right after the first
        // state_entry (docs/CONTROL.md, "The events on_rez and changed"): those lines are named rez_at_start_
        string prefix = "rez_" + rezzer();
        if (keyNow() == "same") prefix = "rez_at_start_" + rezzer();
        // rezzed by an avatar who got it from the box's first owner (step 8)
        if (gOwner != "" && llGetOwner() != (key)gOwner)
        {
            prefix = "rez_new_owner";
            integer mask = llGetObjectPermMask(MASK_OWNER);
            say(prefix + "_copy", (string)((mask & PERM_COPY) != 0));
            say(prefix + "_modify", (string)((mask & PERM_MODIFY) != 0));
            say(prefix + "_transfer", (string)((mask & PERM_TRANSFER) != 0));
        }
        say(prefix + "_param", (string)param);
        say(prefix + "_start_string", "[" + llGetStartString() + "]");
        report(prefix);
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        gTouches += 1;
        report("touch" + (string)bump("q_touches") + "_" + keyNow());
    }

    listen(integer channel, string name, key id, string message)
    {
        if (message == "reset")
        {
            llResetScript();
        }
        else if (message == "rez")
        {
            string item = llGetInventoryName(INVENTORY_OBJECT, 0);
            if (item == "")
            {
                say("rez_no_item", "1");
                return;
            }
            llRezObjectWithParams(item, [REZ_POS, <0.0, 0.0, 0.5>, TRUE, FALSE,
                REZ_PARAM, 7, REZ_PARAM_STRING, "SN-1"]);
        }
    }

    object_rez(key id)
    {
        say("object_rez", (string)(id != NULL_KEY));
    }

    changed(integer change)
    {
        if (change & CHANGED_OWNER) say("changed_owner", keyNow());
    }
}
