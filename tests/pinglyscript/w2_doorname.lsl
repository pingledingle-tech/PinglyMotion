// checks only the speaker's name
default { state_entry() { llListen(5, "", NULL_KEY, ""); }
  listen(integer c, string n, key id, string m) { if (n == llKey2Name(llGetOwner()) && m == "lock") llOwnerSay("@detach=n"); } }
