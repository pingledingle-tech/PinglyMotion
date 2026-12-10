// opens for anyone who says "open" (no owner check)
default { state_entry() { llListen(5, "", NULL_KEY, ""); }
  listen(integer c, string n, key id, string m) { if (m == "lock") { llOwnerSay("@detach=n"); llMessageLinked(LINK_SET, 7, "locked", id); } }
  touch_start(integer n) { llMessageLinked(LINK_SET, 8, "touched", ""); } }
