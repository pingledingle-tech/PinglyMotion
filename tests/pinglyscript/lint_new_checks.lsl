list gData;
default
{
    state_entry()
    {
        llListInsertList(gData, [1], -1);
        llSetLinkPrimitiveParams(LINK_THIS, []);
        llSetObjectPermMask(MASK_OWNER, 0);
        if (llGetListLength(gData) == 0) { }
    }
}
