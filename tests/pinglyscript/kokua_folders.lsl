// Kokua tests 5 and 6 (3 Dec 2026) as a sandbox fixture: the #RLV folder answers and force commands.
// Worn on the right hand; the folder is #RLV > PinglyTest > Sub > "ting" (kokua_folders.json).
// Licensed under the GNU General Public License version 2 or later.

integer CHANNEL = 5555;
list gSteps = ["getinv", "getinv:PinglyTest", "getinvworn", "getinvworn:PinglyTest",
               "findfolder:PinglyTest", "findfolder:Sub", "getpath",
               "!attach:PinglyTest", "getinvworn:PinglyTest",
               "!attach:PinglyTest/Sub", "getinvworn", "getinvworn:PinglyTest",
               "!detach:PinglyTest/Sub", "getinvworn:PinglyTest"];
integer gIndex;
string gAsked;

next()
{
    while (gIndex < llGetListLength(gSteps))
    {
        string step = llList2String(gSteps, gIndex);
        gIndex++;
        if (llGetSubString(step, 0, 0) == "!")
        {
            llOwnerSay("@" + llGetSubString(step, 1, -1) + "=force");
        }
        else
        {
            gAsked = step;
            llOwnerSay("@" + step + "=" + (string)CHANNEL);
            return;
        }
    }
    llOwnerSay("done");
}

default
{
    state_entry()
    {
        llListen(CHANNEL, "", NULL_KEY, "");
        gIndex = 0;
        next();
    }

    listen(integer channel, string name, key id, string message)
    {
        llOwnerSay((string)gIndex + " " + gAsked + " -> [" + message + "]");
        next();
    }
}
