// SL measure logger (tools/slmeasure/README.md): measures by itself what a script can see while you travel,
// and keeps one row per measurement in the object's Linkset Data, so you can read the log out later.
// Put it in an object you wear (a HUD or any attachment) or in a cart, next to slm_pong.lsl.
//
// Every row: the time, the region, where the object is and how fast it moves, the region's frame rate and
// time dilation, the avatars in the region, this script's memory, the script time of the whole object, how
// long a fixed job took, how late the timer came, lost link messages, and on a cart who sits on it.
// A region crossing or teleport writes its own row and then measures every second for a while.
//
// Chat commands, only from you, on channel 9 (change CHANNEL below):
//   /9 dump        the whole log as CSV lines (copy them from the chat or the chat log file)
//   /9 dump 50     only the newest 50 rows
//   /9 status      how full the log is, memory, crossings
//   /9 rate 30     measure every 30 seconds (5 to 3600)
//   /9 mark text   a row with your own note (no names, please)
//   /9 tag cart1   the name this object gets in the log
//   /9 pause       stop measuring (the log stays)   /9 resume   measure again
//   /9 clear       ask to delete the log            /9 clear yes   delete it
//   /9 memclear    delete the memory test results (then reset the memory test scripts)
//
// It never sends anything out of Second Life (no HTTP, no e-mail) and never writes an avatar's name or key.
// Licensed under the GNU General Public License version 2 or later.

integer CHANNEL = 9;        // the chat channel for the commands
float RATE = 60.0;          // seconds between two measurements (changed with /9 rate)
integer MAX_ROWS = 500;     // the ring buffer: the oldest row is written over when it is full
integer SAY_BYTES = 1023;   // Second Life cuts one llOwnerSay after 1024 bytes (seen 16 Dec 2026); 1023 is the
                            // highest multiple of 3 under it, which bytes() can reach
integer KEEP_FREE = 8192;   // bytes of Linkset Data always left free; older rows are deleted for it
integer BURST = 15;         // measurements one second apart after a region crossing
integer JOB_LOOPS = 100;    // the fixed job that is timed every measurement
integer PING = -73930;      // link message to slm_pong.lsl
integer PONG = -73931;      // its answer
integer HUD_CMD = -73932;   // a command from slm_hud.lsl in the same object
integer HUD_REPLY = -73933; // the answer to it
string VERSION = "1";
string FIELDS = "seq,unix,kind,region,x,y,z,speed,jump,fps,dil,agents,used,free,spmax,obj_ms,job_ms,gap_ms,ping_lost,sit,phys,riders,flags,extra";

integer gSeq;               // number of the next row
integer gFirst;             // number of the oldest row kept
float gRate;
integer gPaused;
string gSolo;
float gUntil;
integer gRows;
float gInterval;
integer gBurst;             // measurements left in the burst after a crossing
float gWant;                // the timer interval asked for
float gLastTick;            // llGetTime of the last timer event
float gLastEvent;           // llGetTime of the last event of any kind
vector gLastGlobal;         // where the last row was, in grid metres
vector gLastVel;
float gLastT = -1.0;
float gSpeed;
integer gGuard;             // counts rows; kept here and in Linkset Data to see lost state
integer gLife;              // a random number for this run of the script
integer gCross;             // region crossings since the script started
float gCrossAt;
float gSpeedBefore;
integer gRecovered = TRUE;
integer gPingSeq;
integer gPingAnswered;
integer gHavePong;
integer gSpMax;
float gLastStop = -100.0;
string gRegion;
string gTag;
key gAsk = NULL_KEY;        // the HUD that asked, in another object
integer gAskLink;           // TRUE when the HUD in this object asked

// a float with d decimals, rounded
string fmt(float f, integer d)
{
    float m = llPow(10.0, d);
    string s = (string)((float)llRound(f * m) / m);
    integer p = llSubStringIndex(s, ".");
    if (d == 0) return llGetSubString(s, 0, p - 1);
    return llGetSubString(s, 0, p + d);
}

// a text without the separators, cut to max characters
string clean(string s, integer max)
{
    s = llDumpList2String(llParseStringKeepNulls(s, [",", "|", "\n", ";"], []), " ");
    return llGetSubString(s, 0, max - 1);
}

integer readInt(string k)
{
    return (integer)llLinksetDataRead(k);
}

// what the region says about itself, for the rows that start something
string env()
{
    return "ver=" + clean(llGetEnv("sim_version"), 30) + ";chan=" + clean(llGetEnv("sim_channel"), 30)
        + ";prod=" + clean(llGetEnv("region_product_name"), 30) + ";host=" + clean(llGetEnv("simulator_hostname"), 40)
        + ";start=" + llGetEnv("region_start_time") + ";limit=" + llGetEnv("agent_limit") + ";idle=" + llGetEnv("region_idle");
}

// the fixed job: its real time shows how much script time the region gives
float job()
{
    llScriptProfiler(PROFILE_SCRIPT_MEMORY);
    float t0 = llGetTime();
    integer i;
    string s;
    list l;
    float f;
    for (i = 0; i < JOB_LOOPS; ++i)
    {
        s = (string)i + s;
        l += i;
        f += llSqrt(i);
    }
    float ms = (llGetTime() - t0) * 1000.0;
    llScriptProfiler(PROFILE_NONE);
    gSpMax = llGetSPMaxMemory();
    return ms;
}

// measure, and keep one row
save(string kind, string extra, string gap)
{
    float now = llGetTime();
    string flags;
    string region = llGetRegionName();
    if (region != gRegion)
    {
        if (kind == "S") flags += "M";    // the region changed without a changed event
        gRegion = region;
    }
    if (gBurst > 0) flags += "B";
    if (readInt("slm:guard") != gGuard) flags += "L";    // the script's memory and the Linkset Data disagree
    gGuard++;

    vector pos = llGetPos();
    vector glob = llGetRegionCorner() + pos;
    key owner = llGetOwner();
    integer sit;
    vector vel = llGetVel();
    integer phys = llGetStatus(STATUS_PHYSICS);
    integer riders = llGetNumberOfPrims() - llGetObjectPrimCount(llGetKey());
    if (llGetAttached())
    {
        phys = 0;
        riders = 0;
        if (llGetAgentInfo(owner) & AGENT_ON_OBJECT)
        {
            // worn while sitting: measure what the owner sits on
            sit = 1;
            key root = llList2Key(llGetObjectDetails(owner, [OBJECT_ROOT]), 0);
            list d = llGetObjectDetails(root, [OBJECT_VELOCITY, OBJECT_PHYSICS, OBJECT_SIT_COUNT]);
            if (d != [])
            {
                vel = llList2Vector(d, 0);
                phys = llList2Integer(d, 1);
                riders = llList2Integer(d, 2);
            }
        }
    }
    if (riders > 0) sit = 1;
    gSpeed = llVecMag(vel);
    string jumped;
    if (gLastT >= 0.0) jumped = fmt(llVecDist(gLastGlobal + gLastVel * (now - gLastT), glob), 1);
    gLastGlobal = glob;
    gLastVel = vel;
    gLastT = now;

    string lost;
    if (gHavePong)
    {
        lost = (string)(gPingSeq - gPingAnswered);
        gPingAnswered = gPingSeq;
    }
    gPingSeq++;
    llMessageLinked(LINK_SET, PING, (string)gPingSeq, "");

    float jobMs = job();
    float objMs = llList2Float(llGetObjectDetails(llGetKey(), [OBJECT_SCRIPT_TIME]), 0) * 1000.0;

    if (!gRecovered && gSpeed >= gSpeedBefore * 0.5 && kind == "S")
    {
        gRecovered = TRUE;
        extra = "after_s=" + fmt(now - gCrossAt, 1);
        kind = "U";
    }

    string row = (string)gSeq + "," + (string)llGetUnixTime() + "," + kind + "," + clean(gRegion, 40)
        + "," + fmt(pos.x, 1) + "," + fmt(pos.y, 1) + "," + fmt(pos.z, 1) + "," + fmt(gSpeed, 2) + "," + jumped
        + "," + fmt(llGetRegionFPS(), 1) + "," + fmt(llGetRegionTimeDilation(), 3) + "," + (string)llGetRegionAgentCount()
        + "," + (string)llGetUsedMemory() + "," + (string)llGetFreeMemory() + "," + (string)gSpMax
        + "," + fmt(objMs, 3) + "," + fmt(jobMs, 1) + "," + gap + "," + lost
        + "," + (string)sit + "," + (string)phys + "," + (string)riders + "," + flags + "," + extra;

    if (gSolo != "")
    {
        llOwnerSay(gSolo + "ROW|" + row);
        gRows++;
    }
    llLinksetDataWrite("slm:r" + (string)(gSeq % MAX_ROWS), row);
    gSeq++;
    if (gSeq - gFirst > MAX_ROWS) gFirst = gSeq - MAX_ROWS;
    while (llLinksetDataAvailable() < KEEP_FREE && gFirst < gSeq - 1)
    {
        llLinksetDataDelete("slm:r" + (string)(gFirst % MAX_ROWS));
        gFirst++;
    }
    llLinksetDataWrite("slm:seq", (string)gSeq);
    llLinksetDataWrite("slm:first", (string)gFirst);
    llLinksetDataWrite("slm:guard", (string)gGuard);
    llLinksetDataWrite("slm:last", (string)llGetUnixTime());
    gLastEvent = now;
}

timing(float seconds)
{
    gWant = seconds;
    gLastTick = llGetTime();
    llSetTimerEvent(seconds);
}

// the length of a text in UTF-8 bytes, rounded up to a multiple of 3 (never too low, at most 2 too high): a region
// name can have letters of more than one byte, so letters are not enough
integer bytes(string s)
{
    return llStringLength(llStringToBase64(s)) / 4 * 3;
}

// the dump's chat: Second Life cuts one message after 1024 bytes (seen in a real log on 16 Dec 2026), so a line
// that would not fit sends what is waiting first
string gOut;
integer gOutBytes;

say(string line)
{
    integer b = bytes(line);
    if (gOutBytes + b > SAY_BYTES)
    {
        sayNow();
        llSleep(0.1);
    }
    gOut += line;
    gOutBytes += b;
}

sayNow()
{
    if (gOut != "") llOwnerSay(gOut);
    gOut = "";
    gOutBytes = 0;
}

dump(integer newest)
{
    integer from = gFirst;
    if (newest > 0 && gSeq - newest > from) from = gSeq - newest;
    llOwnerSay("SLM|H|" + VERSION + "|" + gTag + "|" + FIELDS);
    integer rows;
    integer i;
    for (i = from; i < gSeq; ++i)
    {
        string r = llLinksetDataRead("slm:r" + (string)(i % MAX_ROWS));
        if (r != "")
        {
            say("\nSLM|R|" + gTag + "|" + r);
            rows++;
        }
    }
    list found = llLinksetDataFindKeys("^slm[mx]:", 0, 0);
    integer n = llGetListLength(found);
    for (i = 0; i < n; ++i)
    {
        string k = llList2String(found, i);
        say("\nSLM|" + llToUpper(llGetSubString(k, 3, 3)) + "|" + gTag + "|" + llLinksetDataRead(k));
    }
    sayNow();
    llOwnerSay("SLM|E|" + gTag + "|" + (string)rows + "|" + (string)n);
    if (gAskLink || gAsk != NULL_KEY) reply("SLM: " + gTag + " wrote " + (string)rows + " rows to your chat");
}

// an answer to a command: to the HUD that sent it, or to the owner
reply(string text)
{
    if (gAskLink) llMessageLinked(LINK_SET, HUD_REPLY, text, "");
    else if (gAsk != NULL_KEY) llRegionSayTo(gAsk, CHANNEL, text);
    else llOwnerSay(text);
}

status()
{
    reply("SLM " + gTag + ": " + (string)(gSeq - gFirst) + " rows (" + (string)gFirst + " to " + (string)(gSeq - 1)
        + "), every " + fmt(gRate, 0) + " s, " + (string)gCross + " crossings, paused " + (string)gPaused + ", "
        + (string)llLinksetDataAvailable() + " bytes free, memory " + (string)llGetUsedMemory() + " used "
        + (string)llGetFreeMemory() + " free");
}

command(string msg)
{
    list w = llParseString2List(llStringTrim(msg, STRING_TRIM), [" "], []);
    string cmd = llToLower(llList2String(w, 0));
    string arg = llList2String(w, 1);
    if (cmd == "dump") dump((integer)arg);
    else if (cmd == "status") status();
    else if (cmd == "rate")
    {
        float r = (float)arg;
        if (r < 5.0 || r > 3600.0)
        {
            reply("SLM: the rate is 5 to 3600 seconds, for example /" + (string)CHANNEL + " rate 60");
            return;
        }
        gRate = r;
        llLinksetDataWrite("slm:rate", (string)r);
        if (gBurst == 0 && gSolo == "") timing(r);
        reply("SLM: measuring every " + fmt(r, 0) + " seconds");
    }
    else if (cmd == "mark") save("N", "text=" + clean(llDumpList2String(llList2List(w, 1, -1), " "), 60), "");
    else if (cmd == "tag" && arg != "")
    {
        gTag = clean(arg, 24);
        llLinksetDataWrite("slm:tag", gTag);
        reply("SLM: tag " + gTag);
    }
    else if (cmd == "pause" || cmd == "resume")
    {
        gPaused = (cmd == "pause");
        llLinksetDataWrite("slm:paused", (string)gPaused);
        save("N", "text=" + cmd, "");
        reply("SLM: " + cmd + "d");
    }
    else if (cmd == "clear")
    {
        if (llToLower(arg) != "yes")
        {
            reply("SLM: say /" + (string)CHANNEL + " clear yes to delete the whole log");
            return;
        }
        llLinksetDataDeleteFound("^slm:r[0-9]", "");
        gSeq = 0;
        gFirst = 0;
        save("C", "", "");
        reply("SLM: the log is empty");
    }
    else if (cmd == "memclear")
    {
        llLinksetDataDeleteFound("^slm[mx]:", "");
        reply("SLM: memory test results deleted; reset the memory test scripts now");
    }
    else reply("SLM commands on /" + (string)CHANNEL + ": dump, dump 50, status, rate 60, mark text, tag name, pause, resume, clear, memclear");
}

// Only a direct command from the wearer starts a bounded capture.
// Ordinary rate and pause settings are never overwritten.
finishSolo()
{
    list found = llLinksetDataFindKeys("^slm[mx]:", 0, 0);
    integer n = llGetListLength(found);
    integer i;
    for (i = 0; i < n; ++i)
    {
        string k = llList2String(found, i);
        llOwnerSay(gSolo + llToUpper(llGetSubString(k, 3, 3)) + "|" + llLinksetDataRead(k));
        llSleep(0.1);
    }
    llOwnerSay(gSolo + "END|" + (string)gRows + "|" + (string)n);
    gSolo = "";
    if (!gBurst) timing(gRate);
}

default
{
    state_entry()
    {
        gSeq = readInt("slm:seq");
        gFirst = readInt("slm:first");
        gGuard = readInt("slm:guard");
        gRate = RATE;
        if (llLinksetDataRead("slm:rate") != "") gRate = (float)llLinksetDataRead("slm:rate");
        gPaused = readInt("slm:paused");
        gTag = llLinksetDataRead("slm:tag");
        if (gTag == "") gTag = clean(llGetObjectName(), 24);
        integer prev = readInt("slm:life");
        integer last = readInt("slm:last");
        gLife = 1 + (integer)llFrand(999999.0);
        llLinksetDataWrite("slm:life", (string)gLife);
        llListen(CHANNEL, "", NULL_KEY, "");
        string gap;
        if (last > 0) gap = (string)(llGetUnixTime() - last);
        save("B", "life=" + (string)gLife + ";prev_life=" + (string)prev + ";since_last_s=" + gap + ";" + env(), "");
        timing(gRate);
    }

    on_rez(integer start)
    {
        if (!llGetAttached()) save("R", env(), "");
    }

    attach(key id)
    {
        if (id == NULL_KEY)
        {
            if (gSolo != "")
            {
                gSolo = "";
                timing(gRate);
            }
            save("D", "", "");
        }
        else save("A", "point=" + (string)llGetAttached() + ";" + env(), "");
    }

    changed(integer change)
    {
        if (change & CHANGED_OWNER) llResetScript();
        if (change & (CHANGED_REGION | CHANGED_TELEPORT))
        {
            float now = llGetTime();
            string from = gRegion;    // save() sets gRegion to the new region
            gCross++;
            gCrossAt = now;
            gSpeedBefore = gSpeed;
            gRecovered = (gSpeed < 0.3);
            string kind = "X";
            if (change & CHANGED_TELEPORT) kind = "T";
            gBurst = BURST;
            save(kind, "from=" + clean(from, 40) + ";n=" + (string)gCross + ";event_gap_ms=" + fmt((now - gLastEvent) * 1000.0, 0)
                + ";speed_before=" + fmt(gSpeedBefore, 2) + ";" + env(), "");
            timing(1.0);
        }
        if (change & CHANGED_REGION_START) save("Z", env(), "");
        if (change & CHANGED_LINK) save("P", "", "");
    }

    moving_end()
    {
        if (llGetAttached() == 0 && llGetTime() - gLastStop > 5.0)
        {
            gLastStop = llGetTime();
            save("V", "", "");
        }
    }

    timer()
    {
        float now = llGetTime();
        string gap = fmt((now - gLastTick - gWant) * 1000.0, 0);
        gLastTick = now;
        if (gBurst > 0)
        {
            gBurst--;
            if (gBurst == 0)
            {
                if (gSolo != "") timing(gInterval);
                else timing(gRate);
            }
        }
        if (!gPaused || gSolo != "") save("S", "", gap);
        if (gSolo != "" && now >= gUntil) finishSolo();
    }

    link_message(integer sender, integer num, string str, key id)
    {
        if (num == HUD_CMD)
        {
            gAsk = NULL_KEY;
            gAskLink = TRUE;
            command(str);
        }
        else if (num == PONG)
        {
            gHavePong = TRUE;
            if ((integer)str > gPingAnswered) gPingAnswered = (integer)str;
            gLastEvent = llGetTime();
        }
    }

    listen(integer channel, string name, key id, string msg)
    {
        if (llGetSubString(msg, 0, 4) == "solo ")
        {
            if (id != llGetOwner() || (llGetAttached() < 31 || llGetAttached() > 38) || gSolo != "") return;
            list words = llParseString2List(msg, [" "], []);
            string token = llList2String(words, 1);
            integer minutes = (integer)llList2String(words, 2);
            if (llStringLength(token) != 8 || llSubStringIndex(token, "|") >= 0) return;
            if (minutes != 5 && minutes != 15 && minutes != 60) return;
            gSolo = "SOLO|" + token + "|";
            gRows = 0;
            gUntil = llGetTime() + minutes * 60;
            gInterval = 10.0;
            if (minutes == 60) gInterval = 30.0;
            llOwnerSay(gSolo + "BEGIN|" + (string)minutes);
            save("N", "text=solo", "");
            if (!gBurst) timing(gInterval);
            return;
        }
        // you, or a HUD or another object of yours
        if (id == llGetOwner()) gAsk = NULL_KEY;
        else if (llGetOwnerKey(id) == llGetOwner() && llGetSubString(msg, 0, 2) != "SLM") gAsk = id;
        else return;
        gAskLink = FALSE;
        command(msg);
    }
}
