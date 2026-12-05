// WP-09 parts 3 and 4 example: a carrot that keeps its serial number in Linkset Data, counts how often it was
// rezzed (a global, kept when the object is taken or given; a shift-copy starts the copy's script again, as in
// Second Life, so the copy counts from 0) and hands its serial in to the buyer's station on channel 4 when it gets a new owner, or when its owner says "hand in" on channel 9.
integer rezzes = 0;

handIn()
{
    llRegionSay(4, llLinksetDataRead("serial"));
}

default
{
    on_rez(integer param)
    {
        rezzes += 1;
        if (llGetStartString() != "")
        {
            llLinksetDataWrite("serial", llGetStartString());
        }
        llOwnerSay("carrot " + llLinksetDataRead("serial") + " rez " + (string)rezzes
            + " owner " + llKey2Name(llGetOwner()));
        if (rezzes == 1)
        {
            llListen(9, "", NULL_KEY, "");
        }
    }

    changed(integer change)
    {
        if (change & CHANGED_OWNER)
        {
            llOwnerSay("new owner " + llKey2Name(llGetOwner()) + " copy "
                + (string)((llGetObjectPermMask(MASK_OWNER) & PERM_COPY) != 0));
            handIn();
        }
    }

    listen(integer channel, string name, key id, string message)
    {
        if (message == "hand in" && id == llGetOwner())
        {
            handIn();
        }
    }
}
