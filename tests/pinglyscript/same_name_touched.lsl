// Two objects of one test file with the same name (same_name_listed.json): each is touched by its own name in the inputs,
// and their generated keys differ although the scripts are the same (29 Dec 2026).
integer CH = -7702;
string made;

default
{
    state_entry()
    {
        made = (string)llGenerateKey();
        llListen(CH, llGetObjectName(), NULL_KEY, "");
        llRegionSay(CH, made);
    }

    listen(integer channel, string name, key id, string message)
    {
        llOwnerSay("different generated key: " + (string)(message != made));
    }

    touch_start(integer count)
    {
        vector here = llGetPos();
        if (here.x < 131.0) llOwnerSay("first touched");
        else llOwnerSay("second touched");
    }
}
