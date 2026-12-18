// llGetSPMaxMemory after an arrival (17 Dec 2026 measure log): above llGetUsedMemory for 15 seconds after a
// region crossing or teleport, the same as it again later
integer peakAbove()
{
    llScriptProfiler(PROFILE_SCRIPT_MEMORY);
    llScriptProfiler(PROFILE_NONE);
    return llGetSPMaxMemory() > llGetUsedMemory();
}
default
{
    state_entry() { llOwnerSay("start " + (string)peakAbove()); llSetTimerEvent(20.0); }
    changed(integer c) { if (c & (CHANGED_REGION | CHANGED_TELEPORT)) llOwnerSay("arrived " + (string)peakAbove()); }
    timer() { llSetTimerEvent(0.0); llOwnerSay("later " + (string)peakAbove()); }
}
