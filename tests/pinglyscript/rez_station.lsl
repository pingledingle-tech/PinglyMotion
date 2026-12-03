// WP-09 example: a station that rezzes a carrot with a serial number (REZ_PARAM_STRING) when touched,
// takes it back into its own inventory when the carrot asks on channel 7, and rezzes that same carrot
// again when the owner says "again" on channel 7.
integer serial = 100;

default
{
    state_entry()
    {
        llListen(7, "", NULL_KEY, "");
    }

    touch_start(integer n)
    {
        serial += 1;
        llRezObjectWithParams("Carrot", [REZ_POS, <1.0, 0.0, 0.0>, TRUE, FALSE,
            REZ_PARAM, serial, REZ_PARAM_STRING, "SN-" + (string)serial]);
    }

    object_rez(key id)
    {
        llOwnerSay("rezzed " + (string)id);
    }

    listen(integer channel, string name, key id, string message)
    {
        if (message == "back" && llGetOwnerKey(id) == llGetOwner())
        {
            llOwnerSay("derez " + (string)llDerezObject(id, DEREZ_TO_INVENTORY));
        }
        else if (message == "again" && id == llGetOwner())
        {
            llRezObjectWithParams("Carrot 1", [REZ_POS, <1.0, 0.0, 0.0>, TRUE, FALSE, REZ_PARAM, 5]);
        }
    }

    changed(integer change)
    {
        if (change & CHANGED_INVENTORY)
        {
            llOwnerSay("items " + (string)llGetInventoryNumber(INVENTORY_OBJECT));
        }
    }
}
