// Pingly recorder (WP-08 task 38): writes down what happens to an object in Second Life, so the same can run
// as a test in the PinglyMotion sandbox. Put this script into the object you want to test, next to its own
// scripts, use the object as usual, then copy the local chat into tools/firestorm/chatlog_to_test.py.
//
// It says one line per thing it notices, only to you (llOwnerSay):
//   PINGLYREC|<seconds since start>|touch|<owner or other>|<link number>
//   PINGLYREC|<seconds>|chat|<channel>|<owner, other or object>|<text>   (only the channels in CHANNELS)
//   PINGLYREC|<seconds>|link|<number>|<text>                           (every link message in the object)
//   PINGLYREC|<seconds>|changed|<flags>   PINGLYREC|<seconds>|attach   PINGLYREC|<seconds>|detach
// Names and keys of people are never written: a person is "owner" or "other". It sends no message to
// anyone else, changes nothing in the object and stops when you say "/<COMMAND_CHANNEL> stop".
// Licensed under the GNU General Public License version 2 or later.

list CHANNELS = [5];            // the chat channels to hear besides the command channel: put yours here, for example [5, -8888]
integer COMMAND_CHANNEL = 4747; // "/4747 stop" stops the recording, "/4747 start" starts it again
integer MAX_TEXT = 200;         // longer texts are cut, so a line always fits in the chat

integer recording;

// the seconds since the start, with one decimal
string now()
{
    integer tenths = llRound(llGetTime() * 10.0);
    return (string)(tenths / 10) + "." + (string)(tenths % 10);
}

// who did it, without a name or a key
string who(key id)
{
    if (id == llGetOwner()) return "owner";
    if (llGetAgentSize(id) == ZERO_VECTOR) return "object";
    return "other";
}

// a text without the separator, cut to MAX_TEXT
string clean(string text)
{
    text = llDumpList2String(llParseStringKeepNulls(text, ["|"], []), "/");
    if (llStringLength(text) > MAX_TEXT) text = llGetSubString(text, 0, MAX_TEXT - 1) + "...";
    return text;
}

note(string what)
{
    if (recording) llOwnerSay("PINGLYREC|" + now() + "|" + what);
}

start()
{
    llResetTime();
    recording = TRUE;
    llOwnerSay("PINGLYREC|0.0|start|" + clean(llGetObjectName()));
}

default
{
    state_entry()
    {
        llListen(COMMAND_CHANNEL, "", llGetOwner(), "");
        integer i;
        for (i = 0; i < llGetListLength(CHANNELS); ++i) llListen(llList2Integer(CHANNELS, i), "", NULL_KEY, "");
        start();
    }

    on_rez(integer param)
    {
        start();
    }

    touch_start(integer count)
    {
        integer i;
        for (i = 0; i < count; ++i) note("touch|" + who(llDetectedKey(i)) + "|" + (string)llDetectedLinkNumber(i));
    }

    listen(integer channel, string name, key id, string message)
    {
        if (channel == COMMAND_CHANNEL)
        {
            if (message == "stop" && recording)
            {
                note("stop");
                recording = FALSE;
            }
            else if (message == "start" && !recording) start();
            return;
        }
        note("chat|" + (string)channel + "|" + who(id) + "|" + clean(message));
    }

    link_message(integer sender, integer num, string text, key id)
    {
        note("link|" + (string)num + "|" + clean(text));
    }

    changed(integer change)
    {
        note("changed|" + (string)change);
        if (change & CHANGED_OWNER) llResetScript();
    }

    attach(key id)
    {
        if (id) note("attach");
        else note("detach");
    }
}
