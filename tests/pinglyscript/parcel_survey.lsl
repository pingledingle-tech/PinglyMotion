// Parcel survey (19 Dec 2026): samples the region on a grid, adds up the parcels it finds and compares the sum with the
// region's capacity, as a land scanner does. A coarse grid misses small parcels; a finer one finds them. The sensor line
// shows that one scan gives at most 32 (Second Life since March 2024).
integer gStep = 32;
list gIds;
integer gCapacity;

survey(integer step)
{
    gIds = [];
    gCapacity = 0;
    integer points;
    integer x;
    integer y;
    for (x = step / 2; x < 256; x += step)
    {
        for (y = step / 2; y < 256; y += step)
        {
            ++points;
            list d = llGetParcelDetails(<x, y, 0>, [PARCEL_DETAILS_ID, PARCEL_DETAILS_PRIM_CAPACITY]);
            if (d != [] && llListFindList(gIds, [llList2Key(d, 0)]) == -1)
            {
                gIds += llList2Key(d, 0);
                gCapacity += llList2Integer(d, 1);
            }
        }
    }
    integer region = (integer)llGetEnv("region_max_prims");
    llOwnerSay("grid " + (string)step + " m, " + (string)points + " points: " + (string)llGetListLength(gIds) + " parcels, "
        + (string)gCapacity + " of " + (string)region + " land impact");
    if (gCapacity < region) llOwnerSay("not found: " + (string)(region - gCapacity) + " land impact");
}

default
{
    state_entry()
    {
        llSensor("", NULL_KEY, AGENT, 96.0, PI);
    }

    sensor(integer n)
    {
        llOwnerSay("sensor: " + (string)n);
    }

    no_sensor()
    {
        llOwnerSay("sensor: 0");
    }

    touch_start(integer n)
    {
        survey(gStep);
        gStep = gStep / 4;
    }
}
