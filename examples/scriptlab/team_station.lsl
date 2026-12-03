// A work station for a team: several avatars touch it, each gets a menu, and every avatar that presses "Work"
// earns points. While two or more avatars are active, each "Work" press earns a team bonus.
// Test: team_station.pinglytest.json (three avatars touching, picking buttons and earning in one run).
integer gChan = -4711;
list gActive;   // keys of the avatars that are working now
list gScore;    // [key, points, ...]

addPoints(key who, integer amount)
{
    integer i = llListFindList(gScore, [who]);
    if (i < 0) { gScore += [who, amount]; return; }
    gScore = llListReplaceList(gScore, [llList2Integer(gScore, i + 1) + amount], i + 1, i + 1);
}

default
{
    state_entry()
    {
        llListen(gChan, "", NULL_KEY, "");
    }
    touch_start(integer n)
    {
        integer i;
        for (i = 0; i < n; ++i)
            llDialog(llDetectedKey(i), "Station: work or rest?", ["Work", "Rest"], gChan);
    }
    listen(integer c, string name, key id, string msg)
    {
        if (msg == "Work")
        {
            if (llListFindList(gActive, [id]) < 0) gActive += [id];
            integer bonus = 0;
            if (llGetListLength(gActive) >= 2) bonus = 1;
            addPoints(id, 1 + bonus);
            llSay(0, name + " works: " + (string)(1 + bonus) + " points (" + (string)llGetListLength(gActive) + " active)");
        }
        else if (msg == "Rest")
        {
            integer at = llListFindList(gActive, [id]);
            if (at >= 0) gActive = llDeleteSubList(gActive, at, at);
            llSay(0, name + " rests (" + (string)llGetListLength(gActive) + " active)");
        }
    }
}
