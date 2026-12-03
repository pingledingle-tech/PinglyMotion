// WP-09 example: a carrot that keeps its serial number in Linkset Data and counts how often it was rezzed.
// The count is a global variable, so it only survives a take when the script state is kept.
integer rezzes = 0;

default
{
    on_rez(integer param)
    {
        rezzes += 1;
        if (llGetStartString() != "")
        {
            llLinksetDataWrite("serial", llGetStartString());
        }
        llOwnerSay("carrot " + llLinksetDataRead("serial") + " kind " + llLinksetDataRead("kind")
            + " rez " + (string)rezzes + " param " + (string)param + " key " + (string)llGetKey());
        if (rezzes == 1)
        {
            llListen(8, "", NULL_KEY, "");   // the listen stays when the carrot is taken and rezzed again
        }
    }

    listen(integer channel, string name, key id, string message)
    {
        if (message == "home")
        {
            llRegionSay(7, "back");
        }
        else if (message == "die")
        {
            llDie();
        }
    }
}
