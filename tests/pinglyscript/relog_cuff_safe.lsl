// Example for the relog input (18 Dec 2026, docs/SCRIPT_LAB.md "Log out and in again"): the cuff of relog_cuff.lsl
// done right. A detach only counts while the wearer is still in the region (llGetAgentSize is ZERO_VECTOR for an avatar
// that is leaving), and the key holder's name comes from llRequestDisplayName, which answers also right after a login.
// Licensed under the GNU General Public License version 2 or later.

key HOLDER = "b0b00000-0000-4000-8000-0000000000c1";   // the key holder (an avatar of the test)
integer gLocked = TRUE;
key gQuery;

default
{
    attach(key id)
    {
        if (id == NULL_KEY)
        {
            if (gLocked && llGetAgentSize(llGetOwner()) != ZERO_VECTOR)
                llInstantMessage(HOLDER, "Your sub removed the cuff while locked.");
        }
        else gQuery = llRequestDisplayName(HOLDER);
    }

    dataserver(key query, string data)
    {
        if (query == gQuery) llOwnerSay("Focusing on " + data);
    }
}
