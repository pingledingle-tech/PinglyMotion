list seen;
default { state_entry() { llListen(9, "", NULL_KEY, ""); llSetTimerEvent(60); }
 listen(integer c, string n, key id, string m) { seen += [m]; llMessageLinked(LINK_SET, 500, "menu|" + m, id); }
 timer() { seen += [llGetUnixTime()]; }
 touch_start(integer n) { llRequestPermissions(llDetectedKey(0), PERMISSION_TAKE_CONTROLS); }
 run_time_permissions(integer p) { llOwnerSay("perm " + (string)p); }
 changed(integer c) { if (c & CHANGED_REGION_START) llOwnerSay("region restart"); } }
