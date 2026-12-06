// job 3 of the 6 Dec script checker list: Second Life's forced delays
default
{
    touch_start(integer total)
    {
        llInstantMessage(llDetectedKey(0), "Hello");
        llSetPos(llGetPos() + <0.0, 0.0, 0.1>);
        llOwnerSay("Done after " + (string)llGetTime() + " seconds");
    }
}
