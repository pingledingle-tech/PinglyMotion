// counts the hits it gets
integer hits;
default
{
    final_damage(integer n)
    {
        ++hits;
        llOwnerSay("hit " + (string)hits);
    }
}
