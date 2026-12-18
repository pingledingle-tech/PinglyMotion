// Example for the relog input (18 Dec 2026, docs/SCRIPT_LAB.md "Log out and in again"): a locked cuff with two faults
// that Second Life showed after a relog. It tells the key holder "removed while locked" from attach(NULL_KEY) without
// asking whether the wearer is still in the region (a logout looks the same), and it reads the key holder's name with
// llKey2Name right after the login, when names are not known yet ("Focusing on " with no name).
// relog_cuff_safe.lsl is the same cuff done right. Licensed under the GNU General Public License version 2 or later.

key HOLDER = "b0b00000-0000-4000-8000-0000000000c1";   // the key holder (an avatar of the test)
integer gLocked = TRUE;

default
{
    attach(key id)
    {
        if (id == NULL_KEY)
        {
            if (gLocked) llInstantMessage(HOLDER, "Your sub removed the cuff while locked.");
        }
        else llOwnerSay("Focusing on " + llKey2Name(HOLDER));
    }
}
