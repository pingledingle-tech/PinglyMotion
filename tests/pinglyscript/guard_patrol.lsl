// A guard that walks between two posts and, when touched, walks up to the person who touched it.
vector gHome;

default
{
    state_entry()
    {
        gHome = llGetPos();
        llCreateCharacter([CHARACTER_DESIRED_SPEED, 3.0, CHARACTER_RADIUS, 0.4]);
        llPatrolPoints([gHome + <6.0, 0.0, 0.0>, gHome + <6.0, 6.0, 0.0>], []);
        llOwnerSay("Guard on patrol");
    }

    touch_start(integer n)
    {
        llPursue(llDetectedKey(0), [PURSUIT_GOAL_TOLERANCE, 2.0]);
        llOwnerSay("Guard coming");
    }

    path_update(integer type, list info)
    {
        if (type == PU_GOAL_REACHED)
        {
            llOwnerSay("Halt!");
            llExecCharacterCmd(CHARACTER_CMD_STOP, []);
        }
        else if (type == PU_FAILURE_TARGET_GONE)
        {
            llOwnerSay("Target gone");
        }
    }
}
