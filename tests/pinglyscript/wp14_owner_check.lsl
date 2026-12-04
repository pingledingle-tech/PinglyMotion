// Reads what the object was given: no help script needed.
default
{
    state_entry()
    {
        llOwnerSay("primary " + llLinksetDataRead("Primary Owner"));
        llOwnerSay("boxes " + llLinksetDataRead("approved"));
    }

    linkset_data(integer action, string name, string value)
    {
        llOwnerSay("event " + name);
    }
}
