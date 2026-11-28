// Restraint and ground sit test HUD (WP-04). A separate test script: it never changes
// your real pose HUD. Wear it as a HUD attachment, touch it, and read the answers in
// local chat. Every line that starts with RESULTAT is an answer; the others are a log.
//
// It answers four questions:
//   1. Which animations play on you while restraints are active, and is a foreign one seen?
//   2. Does @sitground=force work, and does llGetAnimation say "Sitting on Ground"?
//   3. Can you leave ground sit while bound?
//   4. Does something overwrite the hover (@getheightoffset before and after)?
//
// Needs: RLV or RLVa on in the viewer. Question 4 needs RLVa (Firestorm with RLVa).
// The hover test changes your hover for a few seconds and puts it back.
// How to use (plain words, in Norwegian): README.md in the same folder.
//
// Licensed under the GNU General Public License version 2 or later.

integer gDlg;          // channel of the touch menu
integer gRepM;         // channel for RLV replies (version, status)
integer gRepH;         // channel for RLV replies about hover
string gWant = "";     // what the next reply on gRepM is for: version or status
list gBase = [];       // animation keys seen when you stand without restraints
list gCur = [];        // animation keys playing now (during a watch)
list gForeign = [];    // keys seen during the watch that were not in the baseline
string gState = "";    // last state text
string gHover = "";    // last hover answer from @getheightoffset
integer gTick = 0;     // half seconds since the script started
integer gT0 = 0;       // tick when the current job started
integer gWatch = 0;
integer gWatchEnd = 0;
integer gNewAnims = 0;
integer gStateChanges = 0;
integer gHoverChanges = 0;
string gTest = "";     // ground, unsit or hover while a test runs
integer gStep = 0;
integer gWaitTick = 0;
string gR0 = "";
string gR1 = "";
integer gVersionWait = 0;

say(string s)
{
    llOwnerSay(s);
}

string sk(key k)
{
    return llGetSubString((string)k, 0, 7);
}

string ts()
{
    return "[" + (string)((gTick - gT0) / 2) + " s] ";
}

string stateText()
{
    key me = llGetOwner();
    integer f = llGetAgentInfo(me);
    string s = llGetAnimation(me);
    if (f & AGENT_SITTING)
    {
        if (f & AGENT_ON_OBJECT) s += " (sits on an object)";
        else s += " (sits, not on an object = ground)";
    }
    if (f & AGENT_MOUSELOOK) s += " +mouselook";
    if (f & AGENT_WALKING) s += " +walking";
    return s;
}

integer onGround()
{
    integer f = llGetAgentInfo(llGetOwner());
    return (f & AGENT_SITTING) && !(f & AGENT_ON_OBJECT);
}

string animText(list a)
{
    string s = "";
    integer i;
    integer n = llGetListLength(a);
    for (i = 0; i < n; ++i)
    {
        key k = llList2Key(a, i);
        s += sk(k);
        if (llListFindList(gBase, [k]) == -1) s += "(NY)";
        if (i < n - 1) s += " ";
    }
    return s;
}

attachments()
{
    list att = llGetAttachedList(llGetOwner());
    integer n = llGetListLength(att);
    integer i;
    integer flagged = 0;
    say("Worn attachments: " + (string)n);
    for (i = 0; i < n; ++i)
    {
        key k = llList2Key(att, i);
        list d = llGetObjectDetails(k, [OBJECT_NAME, OBJECT_ATTACHED_POINT]);
        string name = llList2String(d, 0);
        string low = llToLower(name);
        string mark = "";
        if (llSubStringIndex(low, "restraint") != -1 || llSubStringIndex(low, "cuff") != -1
            || llSubStringIndex(low, "collar") != -1 || llSubStringIndex(low, "bind") != -1
            || llSubStringIndex(low, "rope") != -1 || llSubStringIndex(low, "gag") != -1
            || llSubStringIndex(low, "lock") != -1 || llSubStringIndex(low, "relay") != -1
            || llSubStringIndex(low, "shackle") != -1 || llSubStringIndex(low, "chain") != -1)
        {
            mark = "  <- looks like a restraint";
            ++flagged;
        }
        if (name == "") name = "(name not readable)";
        say("  " + name + " [point " + llList2String(d, 1) + "]" + mark);
    }
    say("RESULTAT attachments: " + (string)n + " worn, " + (string)flagged + " look like restraints (by name).");
}

showStatus()
{
    say("=== STATUS ===");
    say("State: " + stateText());
    list a = llGetAnimationList(llGetOwner());
    say("Animations on you (" + (string)llGetListLength(a) + "), NY = not in the baseline: " + animText(a));
    attachments();
    gWant = "status";
    llOwnerSay("@getstatus=" + (string)gRepM);
    gHover = "";
    llOwnerSay("@getheightoffset=" + (string)gRepH);
}

setBaseline()
{
    gBase = llGetAnimationList(llGetOwner());
    say("Baseline saved: " + (string)llGetListLength(gBase) + " animations. Take it standing, WITHOUT restraints, so NY means something.");
}

startWatch(integer seconds)
{
    if (!gWatch)
    {
        gT0 = gTick;
        gCur = llGetAnimationList(llGetOwner());
        gState = stateText();
        gHover = "";
        gForeign = [];
        gNewAnims = 0;
        gStateChanges = 0;
        gHoverChanges = 0;
        say("Watch started for " + (string)seconds + " s. Now: " + gState);
        say("Animations now: " + animText(gCur));
        llOwnerSay("@getheightoffset=" + (string)gRepH);
    }
    gWatchEnd = gTick + seconds * 2;
    gWatch = 1;
    llSetTimerEvent(0.5);
}

stopWatch()
{
    gWatch = 0;
    say("=== WATCH ENDED ===");
    say("RESULTAT watch: " + (string)gNewAnims + " new animation starts not in the baseline ("
        + (string)llGetListLength(gForeign) + " different), "
        + (string)gStateChanges + " state changes, " + (string)gHoverChanges + " hover changes.");
    if (llGetListLength(gForeign) > 0)
        say("RESULTAT foreign animations seen: " + animText(gForeign) + "  (walking and other normal animations also count if the baseline was taken standing still)");
    else
        say("RESULTAT no animations outside the baseline were seen.");
}

hoverReply(string msg)
{
    if (gTest == "hover")
    {
        gHover = msg;
        return;
    }
    if (gHover == "") say(ts() + "Hover now: " + msg);
    else if (msg != gHover)
    {
        say(ts() + "HOVER CHANGED: " + gHover + "  ->  " + msg);
        ++gHoverChanges;
    }
    gHover = msg;
}

lockHints(string msg)
{
    if (msg == "")
    {
        say("RESULTAT RLV locks: none set.");
        return;
    }
    say("RLV locks now: " + msg);
    if (llSubStringIndex(msg, "sit") != -1)
        say("RESULTAT a sit lock is set (" + msg + "): @sitground=force and standing up may be refused.");
    else
        say("RESULTAT RLV locks set, but no sit lock: " + msg);
}

endTest(string why)
{
    gTest = "";
    gStep = 0;
    if (why != "") say(why);
}

startGround()
{
    gTest = "ground";
    gStep = 0;
    gT0 = gTick;
    say("=== GROUND SIT TEST ===");
    say("Before: " + stateText());
    gWant = "status";
    llOwnerSay("@getstatus=" + (string)gRepM);
    startWatch(40);
    llOwnerSay("@sitground=force");
    gWaitTick = gTick + 4;
    llSetTimerEvent(0.5);
}

startUnsit()
{
    gTest = "unsit";
    gStep = 0;
    gT0 = gTick;
    say("=== STAND UP TEST (@unsit=force) ===");
    say("Before: " + stateText());
    if (!(llGetAgentInfo(llGetOwner()) & AGENT_SITTING))
    {
        endTest("RESULTAT @unsit=force: not tested, you are not sitting. Use Sit ground first.");
        return;
    }
    llOwnerSay("@unsit=force");
    gWaitTick = gTick + 4;
    llSetTimerEvent(0.5);
}

startHover()
{
    gTest = "hover";
    gStep = 0;
    gT0 = gTick;
    gHover = "";
    say("=== HOVER TEST ===");
    say("Your hover changes for a few seconds and is put back. Do not press your pose HUD now.");
    llOwnerSay("@getheightoffset=" + (string)gRepH);
    gWaitTick = gTick + 3;
    gStep = 1;
    llSetTimerEvent(0.5);
}

groundTick()
{
    if (gStep == 0 && gTick >= gWaitTick)
    {
        string st = llGetAnimation(llGetOwner());
        if (st == "Sitting on Ground")
            say("RESULTAT ground sit: YES. @sitground=force worked and llGetAnimation says \"Sitting on Ground\".");
        else if (onGround())
            say("RESULTAT ground sit: PARTLY. You sit, not on an object, but llGetAnimation says \"" + st + "\".");
        else
            say("RESULTAT ground sit: NO. Still \"" + st + "\". A restraint or an RLV lock may have refused it.");
        if (!onGround())
        {
            endTest("Test stopped: you are not sitting on the ground, so there is nothing to get up from.");
            return;
        }
        say("Now try to get up yourself (walk key, or Stand up). I tell you how long it takes, for 30 s.");
        gStep = 1;
        gWaitTick = gTick + 60;
        return;
    }
    if (gStep == 1)
    {
        if (!onGround() && llGetAnimation(llGetOwner()) != "Sitting on Ground")
        {
            say("RESULTAT leaving ground sit: YES, you got up after " + (string)((gTick - gT0) / 2) + " s. Now: " + stateText());
            endTest("");
        }
        else if (gTick >= gWaitTick)
            endTest("RESULTAT leaving ground sit: NO, you were still sitting after 30 s. State: " + stateText());
    }
}

unsitTick()
{
    if (gTick < gWaitTick) return;
    if (!onGround() && llGetAnimation(llGetOwner()) != "Sitting on Ground")
        endTest("RESULTAT @unsit=force: YES, you stand up now. State: " + stateText());
    else
        endTest("RESULTAT @unsit=force: NO, still \"" + stateText() + "\". Locked with @unsit=n, or nothing was sitting.");
}

hoverTick()
{
    if (gTick < gWaitTick) return;
    if (gStep == 1)
    {
        if (gHover == "")
        {
            endTest("RESULTAT hover: no answer to @getheightoffset. It only works in an RLVa viewer (Firestorm with RLVa). Test stopped.");
            return;
        }
        gR0 = gHover;
        say("Hover before: " + gR0);
        llOwnerSay("@adjustheight:3=force");
        gWaitTick = gTick + 3;
        gStep = 2;
    }
    else if (gStep == 2)
    {
        gHover = "";
        llOwnerSay("@getheightoffset=" + (string)gRepH);
        gWaitTick = gTick + 2;
        gStep = 3;
    }
    else if (gStep == 3)
    {
        gR1 = gHover;
        say("Hover after writing 3: " + gR1);
        float d = (float)gR1 - (float)gR0;
        if (d > -0.005 && d < 0.005)
        {
            endTest("RESULTAT hover write: NO. The hover did not change after @adjustheight:3=force (RLVa missing, region without hover, or something overwrote it at once). Your hover is as before: " + gR0);
            return;
        }
        if (d > 2.0 && d < 4.0) say("The reply is in centimetres (changed by about 3).");
        else if (d > 0.02 && d < 0.04) say("The reply is in metres (changed by about 0.03).");
        else say("The reply changed by " + (string)d + ", not by 3 cm or 0.03 m. Units unclear.");
        say("Waiting 4 s to see if anything overwrites it ...");
        gWaitTick = gTick + 8;
        gStep = 4;
    }
    else if (gStep == 4)
    {
        gHover = "";
        llOwnerSay("@getheightoffset=" + (string)gRepH);
        gWaitTick = gTick + 2;
        gStep = 5;
    }
    else if (gStep == 5)
    {
        if (gHover != gR1)
            say("RESULTAT hover overwritten: YES. Within 4 s something changed it from " + gR1 + " to " + gHover + " (a restraint plugin or another HUD, last writer wins).");
        else
            say("RESULTAT hover overwritten: NO. It stayed at " + gR1 + " for 4 s.");
        float fac = 1.0;
        float d2 = (float)gR1 - (float)gR0;
        if (d2 > 0.02 && d2 < 0.04) fac = 100.0;
        llOwnerSay("@adjustheight:" + (string)((float)gR0 * fac) + "=force");
        gWaitTick = gTick + 3;
        gStep = 6;
    }
    else if (gStep == 6)
    {
        gHover = "";
        llOwnerSay("@getheightoffset=" + (string)gRepH);
        gWaitTick = gTick + 2;
        gStep = 7;
    }
    else if (gStep == 7)
    {
        float back = (float)gHover - (float)gR0;
        if (back > -0.02 && back < 0.02)
            endTest("Hover put back: " + gHover + ". Done.");
        else
            endTest("WARNING: hover is " + gHover + ", it was " + gR0 + ". Press a pose button in your own HUD (or Reset) to set it again.");
    }
}

help()
{
    say("=== HELP ===");
    say("1. Stand still, take off or switch off restraints, touch the HUD: Baseline.");
    say("2. Put the restraints on, touch: Status. It lists animations, worn restraints and locks.");
    say("3. Touch: Watch. For 3 minutes it logs every animation that starts or ends, state changes and hover changes. Use the restraints as normal now.");
    say("4. Touch: Sit ground, then try to get up yourself. Touch: Stand up for @unsit=force.");
    say("5. Touch: Hover test (changes your hover for 15 s and puts it back).");
    say("Copy the lines that start with RESULTAT from local chat.");
}

menu()
{
    llDialog(llGetOwner(), "Restraint and ground sit test.\nBaseline: first, without restraints.\nStatus: what is on you now.\nWatch: logs changes for 3 min.\nSit ground / Stand up / Hover test: the three tests.",
        ["Status", "Watch", "Stop", "Sit ground", "Stand up", "Hover test", "Baseline", "Help"], gDlg);
}

button(string b)
{
    if (b == "Status") showStatus();
    else if (b == "Watch") startWatch(180);
    else if (b == "Stop")
    {
        if (gWatch) stopWatch();
        endTest("");
        say("Stopped.");
    }
    else if (b == "Sit ground") startGround();
    else if (b == "Stand up") startUnsit();
    else if (b == "Hover test") startHover();
    else if (b == "Baseline") setBaseline();
    else if (b == "Help") help();
}

watchTick()
{
    if (gTick >= gWatchEnd)
    {
        stopWatch();
        return;
    }
    list now = llGetAnimationList(llGetOwner());
    integer i;
    integer n = llGetListLength(now);
    key k;
    for (i = 0; i < n; ++i)
    {
        k = llList2Key(now, i);
        if (llListFindList(gCur, [k]) == -1)
        {
            string m = ts() + "+ animation " + sk(k);
            if (llListFindList(gBase, [k]) == -1)
            {
                m += "  NY (not in the baseline)";
                ++gNewAnims;
                if (llListFindList(gForeign, [k]) == -1) gForeign += [k];
            }
            say(m);
        }
    }
    n = llGetListLength(gCur);
    for (i = 0; i < n; ++i)
    {
        k = llList2Key(gCur, i);
        if (llListFindList(now, [k]) == -1) say(ts() + "- animation " + sk(k) + " ended");
    }
    gCur = now;
    string s = stateText();
    if (s != gState)
    {
        say(ts() + "state: " + gState + "  ->  " + s);
        gState = s;
        ++gStateChanges;
    }
    if (gTick % 4 == 0) llOwnerSay("@getheightoffset=" + (string)gRepH);
}

default
{
    state_entry()
    {
        gDlg = -55550000 - (integer)llFrand(9999.0);
        // RLV replies need a positive channel (1 or more); the menu channel may be negative
        gRepM = 55560000 + (integer)llFrand(9999.0);
        gRepH = 55570000 + (integer)llFrand(9999.0);
        llListen(gDlg, "", llGetOwner(), "");
        llListen(gRepM, "", llGetOwner(), "");
        llListen(gRepH, "", llGetOwner(), "");
        say("Restraint and ground sit test ready. Touch the HUD for the menu (Help for the steps).");
        setBaseline();
        gWant = "version";
        llOwnerSay("@version=" + (string)gRepM);
        gVersionWait = gTick + 8;
        llSetTimerEvent(0.5);
    }

    on_rez(integer p)
    {
        llResetScript();
    }

    touch_start(integer n)
    {
        if (llDetectedKey(0) != llGetOwner()) return;
        menu();
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (ch == gDlg) button(msg);
        else if (ch == gRepH) hoverReply(msg);
        else if (ch == gRepM)
        {
            if (gWant == "version")
            {
                gVersionWait = 0;
                say("RLV answers: " + msg);
            }
            else if (gWant == "status") lockHints(msg);
        }
    }

    timer()
    {
        ++gTick;
        if (gVersionWait != 0 && gTick >= gVersionWait)
        {
            gVersionWait = 0;
            say("RESULTAT no answer from RLV. Is RLV on (Preferences > Firestorm > Extras or Second Life > RLVa)? The tests need it.");
        }
        if (gWatch) watchTick();
        if (gTest == "ground") groundTick();
        else if (gTest == "unsit") unsitTick();
        else if (gTest == "hover") hoverTick();
        if (!gWatch && gTest == "" && gVersionWait == 0) llSetTimerEvent(0.0);
    }
}
