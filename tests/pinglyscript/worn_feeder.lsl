// 7 Dec 2026 (owner's script checker gap 3): a feeder speaks to an avatar with llRegionSayTo; what she wears hears it
default
{
    touch_start(integer n)
    {
        llRegionSayTo(llDetectedKey(0), -4711, "feed " + llDetectedName(0));
    }
}
