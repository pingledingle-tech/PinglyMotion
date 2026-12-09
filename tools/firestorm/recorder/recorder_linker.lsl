// test helper for pingly_recorder.lsl: a script in the same object that sends a link message when it hears /6
default
{
    state_entry() { llListen(6, "", llGetOwner(), ""); }
    listen(integer channel, string name, key id, string message) { llMessageLinked(LINK_SET, 42, message, NULL_KEY); }
}
