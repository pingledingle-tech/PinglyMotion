// Example for the relog input (18 Dec 2026, docs/SCRIPT_LAB.md "Log out and in again"): a rezzed watcher sees the owner
// leave and come back, and how the owner's name and size read meanwhile. Licensed under the GNU General Public License
// version 2 or later.

default
{
    state_entry()
    {
        llSetTimerEvent(5.0);
    }

    timer()
    {
        key owner = llGetOwner();
        llOwnerSay("t=" + (string)llRound(llGetTime()) + " size=" + (string)llGetAgentSize(owner)
            + " name=[" + llKey2Name(owner) + "] display=[" + llGetDisplayName(owner) + "] user=[" + llGetUsername(owner) + "]"
            + " agents=" + (string)llGetListLength(llGetAgentList(AGENT_LIST_REGION, [])) + " info=" + (string)llGetAgentInfo(owner));
    }
}
