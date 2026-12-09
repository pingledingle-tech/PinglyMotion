lock() { llOwnerSay("@detach=n"); }
default { state_entry() { llListen(5, "", NULL_KEY, ""); llListen(6, "", llGetOwner(), ""); }
  listen(integer c, string n, key who, string m) { if (m == "lock") lock(); } }
