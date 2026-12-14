// A stand-in for a moving, temporary object: physics on and temporary on rez.
default
{
    state_entry()
    {
        llSetStatus(STATUS_PHYSICS, TRUE);
        llSetPrimitiveParams([PRIM_TEMP_ON_REZ, TRUE]);
    }
}
