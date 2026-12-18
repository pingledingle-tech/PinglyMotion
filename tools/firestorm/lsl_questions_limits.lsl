// PinglyMotion, WP-08: LSL questions about Second Life's limits (Firestorm or any viewer).
//
// What it does: you touch the box, it measures limits the sandbox only takes from the wiki today and says the
// answers in local chat, one line each, in lines that start with "LSLREF|":
//   1. forced delays: how long 24 functions make the script wait (the wiki's table; not measured before),
//   2. llDialog: which menus Second Life shows and which it refuses (message and button lengths, 12 buttons,
//      empty and odd buttons); a refused menu shows a script error in chat and the script does not wait,
//   3. chat throttles: 250 llOwnerSay lines and then 250 llSay lines on channel 0 as fast as the script can;
//      Second Life drops chat above its limit, so the number of lines that arrive is the answer.
// Copy ALL the chat lines and give them to the project: tools/firestorm/compare_lsl_chat.py --script
// tools/firestorm/lsl_questions_limits.lsl runs THE SAME SCRIPT in the PinglyMotion sandbox and lists every answer
// that is not the same (the flood lines are counted, not compared one by one).
//
// Safety, in plain words:
//   - Questions only. It sends no money and no email, rezzes, teleports and wears nothing, and changes nothing
//     on your land (no ban list, no pass list, no music, no media on the parcel).
//   - You get one instant message from the box, a web link dialog (secondlife.com), the world map opens twice
//     (close it) and about eight menus pop up: answer none of them, or press Ignore. The box changes only its
//     own media and texture settings to what they already are.
//   - The chat test sends about 500 lines in a few seconds. While Second Life holds your objects back
//     (about 10 seconds), your other objects (collar, AO, HUDs) may also be quiet in chat. Nothing breaks.
//   - Some lines in chat are script errors from the box (refused menus, old functions): those are answers too,
//     copy them with the rest.
//   - No answer holds your name, a key or a place.
//
// How: make a box on land where you may build (Build > Create), open it, make a new script in Contents,
// delete everything in it, paste this file, Save. Open nearby chat. Touch the box and wait about 2 minutes
// until it says "LSLREF|# done". Copy the lines from nearby chat (select the chat text, Ctrl+C). Then delete
// the box.
// Not tested in Second Life by the project (it cannot run a viewer); the first run is the test.

integer MENU = -739153;   // the menus' channel; nothing listens, an answer does nothing
integer FLOOD = 250;      // lines per chat test

say(string id, string value)
{
    llOwnerSay("LSLREF|" + id + "|" + value);
}

// seconds with one decimal, as text
string tenths(float seconds)
{
    return (string)(llRound(seconds * 10.0) / 10.0);
}

float t;
mark() { t = llGetTime(); }
took(string id) { say("wait_" + id, tenths(llGetTime() - t)); }

// a text of n bytes (ASCII)
string bytes(integer n)
{
    string s = "";
    while (llStringLength(s) < n) s += "x";
    return s;
}

// Group 1: the forced delays the project has not measured yet (docs/LSL_GAP_FUNCTIONS.md, forced_delays.inc)
delays()
{
    key me = llGetOwner();
    mark(); llAdjustSoundVolume(1.0); took("adjust_sound_volume");
    mark(); llGetPrimitiveParams([PRIM_SIZE]); took("get_primitive_params");
    mark(); llOffsetTexture(0.0, 0.0, ALL_SIDES); took("offset_texture");
    mark(); llRotateTexture(0.0, ALL_SIDES); took("rotate_texture");
    mark(); llScaleTexture(1.0, 1.0, ALL_SIDES); took("scale_texture");
    mark(); llXorBase64Strings("QUJD", "QUJD"); took("xor_base64_strings");
    mark(); llSetRemoteScriptAccessPin(0); took("set_remote_script_access_pin");
    mark(); llGetPrimMediaParams(0, [PRIM_MEDIA_AUTO_PLAY]); took("get_prim_media_params");
    mark(); llSetPrimMediaParams(0, [PRIM_MEDIA_AUTO_PLAY, FALSE]); took("set_prim_media_params");
    mark(); llClearPrimMedia(0); took("clear_prim_media");
    mark(); llGetParcelPrimOwners(llGetPos()); took("get_parcel_prim_owners");
    mark(); llParcelMediaQuery([]); took("parcel_media_query");
    mark(); llParcelMediaCommandList([]); took("parcel_media_command_list");
    mark(); llRequestSimulatorData(llGetRegionName(), DATA_SIM_STATUS); took("request_simulator_data");
    mark(); llInstantMessage(me, "PinglyMotion limits test: one instant message, nothing to do."); took("instant_message");
    mark(); llLoadURL(me, "PinglyMotion limits test: close this.", "https://secondlife.com"); took("load_url");
    mark(); llMapDestination(llGetRegionName(), llGetPos(), ZERO_VECTOR); took("map_destination");
    mark(); llMapBeacon(llGetRegionName(), llGetPos(), []); took("map_beacon");
    mark(); llOpenFloater("PinglyMotion limits test", "https://secondlife.com", []); took("open_floater");
    mark(); llGetSimulatorHostname(); took("get_simulator_hostname");
    // old functions (XML-RPC, prim URL): Second Life may only answer with a script error
    mark(); llOpenRemoteDataChannel(); took("open_remote_data_channel");
    mark(); llCloseRemoteDataChannel(NULL_KEY); took("close_remote_data_channel");
    mark(); llRemoteDataReply(NULL_KEY, NULL_KEY, "", 0); took("remote_data_reply");
    mark(); llRefreshPrimURL(); took("refresh_prim_url");
}

// one menu: the time it took (a shown menu makes the script wait 1 second)
menu(string id, string message, list buttons)
{
    mark();
    llDialog(llGetOwner(), message, buttons, MENU);
    took("dialog_" + id);
}

// Group 2: llDialog limits
dialogs()
{
    menu("ok", "PinglyMotion limits test: ignore this menu.", ["A", "B", "C"]);
    menu("empty_message", "", ["A"]);
    menu("message_511_bytes", bytes(511), ["A"]);
    menu("message_512_bytes", bytes(512), ["A"]);
    menu("12_buttons", "12 buttons", ["1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"]);
    menu("13_buttons", "13 buttons", ["1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13"]);
    menu("label_24_bytes", "label 24", [bytes(24)]);
    menu("label_25_bytes", "label 25", [bytes(25)]);
    menu("label_12_two_byte_letters", "label of 12 two-byte letters (24 bytes)", ["øøøøøøøøøøøø"]);
    menu("label_13_two_byte_letters", "label of 13 two-byte letters (26 bytes)", ["øøøøøøøøøøøøø"]);
    menu("empty_label", "empty label", [""]);
    menu("space_label", "label of one space", [" "]);
    menu("integer_button", "a number as a button", [1]);
    menu("no_buttons", "no buttons", []);
}

// Group 3: chat throttles (the answer is how many lines arrive; compare_lsl_chat.py counts them)
floods()
{
    integer i;
    for (i = 1; i <= FLOOD; ++i) say("count_owner_say_" + (string)i, "1");
    llSleep(12.0);
    for (i = 1; i <= FLOOD; ++i) llSay(0, "LSLREF|count_say_" + (string)i + "|1");
    llSleep(12.0);
}

default
{
    state_entry()
    {
        llOwnerSay("Limits questions ready: touch to start (about 2 minutes)");
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        delays();
        dialogs();
        say("phase", "chat test starts");
        floods();
        say("#", "done");
    }
}
