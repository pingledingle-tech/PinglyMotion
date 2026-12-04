// PinglyMotion: LSL questions for Second Life, part 3: god-mode functions, protected linkset data, render
// materials, day offset and ground textures (docs/LSL_GAP_FUNCTIONS.md, groups 1, 2 and 6: the answers the
// sandbox guesses).
//
// What it does: you touch the box, it asks small questions and says the answers in local chat, one line each,
// in lines that start with "LSLREF|". Copy the chat lines and give them to the project:
// tools/firestorm/compare_lsl_chat.py --script tools/firestorm/lsl_questions_misc.lsl runs THE SAME SCRIPT in
// the PinglyMotion sandbox and lists every answer that is not the same.
//
// Safety, in plain words:
//   - The god-mode functions only work for Linden staff. For you they should do nothing; the script checks
//     that. The only thing it tries to change is the next-owner permission of THIS box (it tries to take
//     "modify" away); delete the box afterwards and nothing is left.
//   - It writes a few test values into the box's own linkset data and wipes them at the end.
//   - The ground-texture call gets an empty list, so it has nothing to change even on land you manage.
//   - It sends no money, message or email to anyone, rezzes, teleports and wears nothing.
//   - Some lines in chat may be script errors from the box: those are answers too, copy them with the rest.
//   - No answer holds your name, a key or a place.
//
// How: make a box (Build > Create), open it, make a new script in Contents, delete everything in it, paste
// this file, Save. Open nearby chat. Touch the box and wait until it says "LSLREF|# done" (a few seconds).
// Copy the lines from nearby chat (select, Ctrl+C). Then delete the box.
// Not tested in Second Life by the project (it cannot run a viewer); the first run is the test.

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

// a key as text without saying the key: NULL, or "key"
string keyKind(string k)
{
    if (k == "") return "empty";
    if ((key)k == NULL_KEY) return "NULL";
    if ((key)k) return "key";
    return k;
}

questions()
{
    // god-mode functions (group 6): does the script go on, and does anything change?
    integer before = llGetObjectPermMask(MASK_NEXT);
    llSetObjectPermMask(MASK_NEXT, before & ~PERM_MODIFY);
    say("god_object_mask_changed", (string)(llGetObjectPermMask(MASK_NEXT) != before));
    string me = llGetScriptName();
    before = llGetInventoryPermMask(me, MASK_NEXT);
    llSetInventoryPermMask(me, MASK_NEXT, before & ~PERM_MODIFY);
    say("god_inventory_mask_changed", (string)(llGetInventoryPermMask(me, MASK_NEXT) != before));
    llGodLikeRezObject(NULL_KEY, llGetPos() + <0.0, 0.0, 1.0>);
    say("god_rez_went_on", "1");

    // protected linkset data (group 1)
    llLinksetDataReset();
    say("lsd_plain_write", (string)llLinksetDataWrite("q_plain", "a"));
    say("lsd_protect_over_plain", (string)llLinksetDataWriteProtected("q_plain", "b", "pw"));
    say("lsd_plain_after", llLinksetDataRead("q_plain"));
    say("lsd_protected_write", (string)llLinksetDataWriteProtected("q_prot", "c", "pw"));
    say("lsd_protected_plain_read", "[" + llLinksetDataRead("q_prot") + "]");
    say("lsd_protected_wrong_pw", "[" + llLinksetDataReadProtected("q_prot", "nope") + "]");
    say("lsd_protected_right_pw", llLinksetDataReadProtected("q_prot", "pw"));
    say("lsd_protected_plain_write", (string)llLinksetDataWrite("q_prot", "d"));
    say("lsd_protected_plain_delete", (string)llLinksetDataDelete("q_prot"));
    say("lsd_protected_wrong_delete", (string)llLinksetDataDeleteProtected("q_prot", "nope"));
    say("lsd_keys", llList2CSV(llLinksetDataListKeys(0, 10)));
    say("lsd_count", (string)llLinksetDataCountKeys());
    llLinksetDataReset();

    // render materials (group 1)
    say("mat_get_none", keyKind(llGetRenderMaterial(0)));
    say("mat_get_past_last", keyKind(llGetRenderMaterial(99)));
    say("mat_is_gltf", (string)llIsLinkGLTFMaterial(LINK_THIS, 0));
    llSetRenderMaterial("no such material", 0);
    say("mat_after_bad_name", keyKind(llGetRenderMaterial(0)));

    // day cycle (group 2): read only
    say("day_offset", (string)llGetDayOffset());
    say("region_day_offset", (string)llGetRegionDayOffset());
    say("day_length", (string)llGetDayLength());
    say("ground_texture_empty", (string)llSetGroundTexture([]));

    say("#", "done");
}

default
{
    state_entry()
    {
        llOwnerSay("Questions ready: touch to start");
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        questions();
    }
}
