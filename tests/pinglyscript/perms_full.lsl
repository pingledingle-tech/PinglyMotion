// Sandbox gap item 3 (8 Dec 2026): the start check of a full-permission product, as OpenCollar's scripts do it.
integer FULL_PERMS = 0xE000; // PERM_COPY | PERM_MODIFY | PERM_TRANSFER

default
{
    state_entry()
    {
        string name = llGetScriptName();
        if (!(llGetObjectPermMask(MASK_OWNER) & PERM_MODIFY)) llOwnerSay("object not modify");
        if (!(llGetObjectPermMask(MASK_NEXT) & PERM_MODIFY)) llOwnerSay("next owner cannot modify the object");
        if ((llGetInventoryPermMask(name, MASK_OWNER) & FULL_PERMS) != FULL_PERMS) llOwnerSay("script not mod/copy/trans");
        if ((llGetInventoryPermMask(name, MASK_NEXT) & FULL_PERMS) != FULL_PERMS) llOwnerSay("next owner script not mod/copy/trans");
        llOwnerSay("check done");
    }
}
