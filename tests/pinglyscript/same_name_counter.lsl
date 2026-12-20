// same_name_counter.lsl: asks every object named "Worker Bucket" to answer, then counts the answers and the sensor hits.
// Shows how two objects with the same name behave in one region: a name filter hears both, a sensor by name
// finds both, and only the keys tell them apart. It counts when same_name_rezzer.lsl says "count" and on a touch.
// Licensed under the GNU General Public License version 2 or later.

integer CHANNEL = -7701;
string NAME = "Worker Bucket";
list gKeys;

count()
{
    gKeys = [];
    llRegionSay(CHANNEL, "ping");
    llSetTimerEvent(2.0);
}

default
{
    state_entry()
    {
        // the name filter: only objects called NAME are heard
        llListen(CHANNEL, NAME, NULL_KEY, "");
    }

    touch_start(integer total)
    {
        count();
    }

    link_message(integer sender, integer num, string str, key id)
    {
        if (str == "count") count();
    }

    listen(integer channel, string name, key id, string message)
    {
        if (llSubStringIndex(message, "pong ") != 0) return;
        key said = (key)llGetSubString(message, 5, -1);
        // the key the bucket said is the key of the object that spoke
        if (said != id) llOwnerSay("Key mismatch: " + (string)said + " said by " + (string)id);
        if (llListFindList(gKeys, [id]) == -1) gKeys += [id];
    }

    timer()
    {
        llSetTimerEvent(0.0);
        integer n = llGetListLength(gKeys);
        string same = "no";
        if (n == 2 && llList2Key(gKeys, 0) != llList2Key(gKeys, 1)) same = "yes";
        llOwnerSay("Heard " + (string)n + " objects named " + NAME + "; different keys: " + same);
        llSensor(NAME, NULL_KEY, PASSIVE | ACTIVE | SCRIPTED, 20.0, PI);
    }

    sensor(integer found)
    {
        integer i;
        integer named = 0;
        for (i = 0; i < found; ++i)
        {
            if (llDetectedName(i) == NAME) ++named;
        }
        llOwnerSay("Sensor found " + (string)found + ", named " + NAME + ": " + (string)named);
    }

    no_sensor()
    {
        llOwnerSay("Sensor found 0");
    }
}
