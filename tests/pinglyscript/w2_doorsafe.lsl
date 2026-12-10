// checks the speaker's owner key (test fixture)
default { state_entry() { llListen(5, "", NULL_KEY, ""); }
  listen(integer c, string n, key id, string m) { if (llGetOwnerKey(id) == llGetOwner() && m == "lock") llOwnerSay("@detach=n"); } }
