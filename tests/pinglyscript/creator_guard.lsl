// Copy guard (6 Dec script checker list, item 6): the object only works when its maker is the expected avatar.
key MAKER = "11111111-2222-3333-4444-555555555555";

default
{
    state_entry()
    {
        key made = llGetCreator();
        key detail = llList2Key(llGetObjectDetails(llGetKey(), [OBJECT_CREATOR]), 0);
        if (made == MAKER && detail == MAKER) llOwnerSay("Genuine, serial ready");
        else llOwnerSay("Not genuine: made by " + (string)made);
    }
}
