// same_name_bucket.lsl: one of two objects with the same name ("Worker Bucket").
// It answers "ping" on channel -7701 with its own key, so a listener can tell the two apart.
// Licensed under the GNU General Public License version 2 or later.

integer CHANNEL = -7701;

default
{
    state_entry()
    {
        llListen(CHANNEL, "", NULL_KEY, "ping");
    }

    on_rez(integer param)
    {
        // a rezzed copy starts clean, with its own listener
        llResetScript();
    }

    listen(integer channel, string name, key id, string message)
    {
        llRegionSay(CHANNEL, "pong " + (string)llGetKey());
    }
}
