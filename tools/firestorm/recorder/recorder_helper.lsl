// test helper for pingly_recorder.lsl: another object that talks on channel 5 when touched
default
{
    touch_start(integer count)
    {
        llSay(5, "from|object");
    }
}
