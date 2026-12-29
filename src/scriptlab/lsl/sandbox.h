/*
 * PinglyMotion Script Lab - LSL interpreter: several objects in one world (step 5)
 *
 * A Sandbox holds up to MAX_OBJECTS objects, each with its own script,
 * interpreter, key, name, owner, position or attachment point, listens and
 * timer, on one simulated clock. Objects hear each other's chat on channels
 * within the Second Life ranges (whisper 10 m, say 20 m, shout 100 m,
 * llRegionSay the whole region, llRegionSayTo one object at any distance);
 * an object never hears itself. Each object's llOwnerSay("@...") goes to the
 * shared RLV core under its own key, so @clear from one object leaves the
 * others' restrictions alone.
 *
 * Events from outside (chat or a dialog button from an avatar, a touch,
 * attach and detach) are inputs at simulated times. When several things are
 * due at the same time they run in a fixed order: objects in the order they
 * were added, timers before inputs, inputs in the order given. So every run
 * of the same request gives the same log.
 *
 * All entries go to one log (log()). With tagEntries each entry has
 * "object" (the object's name); a single script (lsl_run with "source")
 * runs untagged, so its log is the same as before step 5.
 *
 * Step 9a: an object can hold several scripts, each with its own
 * interpreter (its own memory, event queue, listens and timer), in one or
 * more prims (link numbers). Scripts of one object talk with link messages
 * (llMessageLinked to LINK_SET, LINK_ROOT, LINK_ALL_OTHERS,
 * LINK_ALL_CHILDREN, LINK_THIS or a link number) and share the object's
 * Linkset Data; every script hears linkset_data. A prim does not hear its own
 * chat; other prims of the same object do (Second Life wiki, llListen).
 * Scripts run in a fixed order (objects in list order, scripts in list order
 * within an object), where Second Life runs them in parallel in no set order.
 *
 * Run order (Anafin HUD test, gap 3): setRunOrder() changes that order for
 * the whole world: Fixed (list order, the default), Reverse, or Shuffle with
 * a seed (the same seed and the same scripts give the same order on every
 * computer). The order decides which script enters its default state first
 * and, in every round, which script's waiting events run first. It does not
 * simulate parallelism: a script still runs an event to its end before the
 * next script runs.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_SANDBOX_H
#define LSL_SANDBOX_H

#include <limits>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include "interp.h"
#include "relay.h"
#include "world.h"

class RlvState;

namespace lsl
{

class ObjectWorld;
class SandboxAvatar;

// one object: what lsl_run's "objects" entries give
struct ObjectSpec
{
  QString name = "Object";
  QString called;                 // 29 Dec 2026: llGetObjectName when another object has the same name (name is then "<called> 2"); empty: name
  QString key;                    // empty: made from the object's place in the list
  QString ownerKey;               // empty: the owner
  QString ownerName;              // empty: the owner's name
  QString creatorKey;             // 6 Dec list, item 6: who made the object (llGetCreator, OBJECT_CREATOR); empty: its owner
  float position[3] = {128.0f, 128.0f, 20.0f};   // region metres; ignored while attached
  int attached = 0;               // attachment point (1 to 55), 0 = rezzed at position
  int prims = 1;                  // step 9a: prims in the object (link numbers 1 to prims; a single prim is link 0)
  QString description;            // step 9b-1: what llGetObjectDesc answers at the start (at most 127 characters)
  float scale[3] = {0.5f, 0.5f, 0.5f};   // llGetScale, metres
  int startParameter = 0;         // llGetStartParameter
  std::vector<InventoryItem> inventory;   // step 9b-4: what the object holds besides its scripts (the scripts are in it too)
  // WP-10 B2: the prims that are meshes (link 1 to prims) and how many faces (materials, 1 to 8) each has
  struct Mesh { int link = 1; int faces = 1; };
  std::vector<Mesh> meshes;
  // Linkset Data the object has from the start (name, value, in the order given): written before any script runs, so no
  // linkset_data event is raised, as for an object that already held the data when it was rezzed in Second Life
  QList<QPair<QString, QString>> linksetData;
  Perms perms;                    // WP-09 parts 3 and 4: "copy", "modify", "transfer" and "next_owner" of the object
  // OpenCollar test round 3 (19 Dec 2026): a rezzed object that stays in its region when the owner crosses or teleports
  // away (a trap, a cage, furniture); false: it goes along, as the sandbox did before
  bool stays = false;
};

// step 9b-7: an avatar the sensors can find, standing where the input says (the owner is always there, at the
// avatar's place, unless an avatar with the owner's key is given)
struct AvatarSpec
{
  QString name;
  QString key;                    // empty: made from the avatar's place in the list
  float position[3] = {128.0f, 128.0f, 20.0f};
  float velocity[3] = {0.0f, 0.0f, 0.0f};
  float rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};
  bool inGroup = false;           // llDetectedGroup
  bool isFriend = false;          // job 23: llIsFriend (a friend of the owner)
  float height = RegionSettings::DEFAULT_AVATAR_HEIGHT;   // gap list 2, step 3: llGetAgentSize z, metres
  QString born;                   // 29 Dec 2026: "YYYY-MM-DD", the account's first day (llRequestAgentData DATA_BORN); empty: not given
  // Anafin HUD test, gap 4: online at the start, and the simulated times it logs in or out (negative: never). An offline
  // avatar is not in the region: llGetAgentList, the sensors, llGetAgentInfo, llGetAgentSize, llKey2Name and
  // llGetObjectDetails do not find it, llRequestAgentData answers DATA_ONLINE "0", and llRequestPermissions gets no answer.
  bool online = true;
  double login = -1.0;
  double logout = -1.0;
  // Several avatars with RLV: true when this avatar wears its own RLV viewer (its own restrictions, its own #RLV state). The
  // objects it owns send their "@" lines to it; its chat, touches, sitting and wearing are checked against its restrictions.
  // rlvMode "" is the owner's dialect, else "rlv" or "rlva". Without this an avatar of the list has no viewer.
  bool rlv = false;
  QString rlvMode;
  qint64 balance = -1;            // Pingle-Works report after WP-14: L$ this avatar has ("balance"); -1: not counted
  // WP-09 part 4: false when this avatar refuses objects offered by llTransferOwnership ("accepts_objects"); the owner does not
  // change then, and no changed event comes (the only sign Second Life gives a script)
  bool acceptsObjects = true;
  static constexpr double MAX_PRESENCE_TIME = 3600.0;
  // online at simulated time t
  bool onlineAt(double t) const;
};

// step 9a: one script of an object
// Anafin HUD test, gap 3: the order in which the scripts of the world get to run
enum class RunOrder { Fixed, Reverse, Shuffle };

struct ScriptEntry
{
  QString name = "Script";        // llGetScriptName; each script of an object has its own name
  int link = 1;                   // the prim it is in: 1 (the root) to the object's prims
  std::shared_ptr<const Script> script;
  bool running = true;            // false: the script sits in the object without running (llSetScriptState FALSE), until another script sets it running
  // 8 Dec 2026 (sandbox gap item 3): the script's own permissions (llGetInventoryPermMask on it); without them the script has
  // the permissions of its object, so a test that makes the object full permission makes its scripts full permission too
  bool hasPerms = false;
  Perms perms;
};

// WP-09 parts 1 and 2: what an object item in an inventory holds (the inventory entry of a test file with "scripts").
// Rezzed, it becomes a live object with these scripts and this Linkset Data.
struct ObjectContents
{
  std::vector<ScriptEntry> scripts;
  QList<QPair<QString, QString>> linksetData;   // name, value, in the order given
  int prims = 1;
  QString description;
  bool stateEntry = false;        // true: the scripts start fresh when rezzed (state_entry, then on_rez), as if made at that moment
};

// an event from outside at a simulated time
struct SandboxInput
{
  double at = 0.0;
  QString type = "chat";          // chat, touch, dialog, attach, detach, changed, sit, stand, control, money, http_request, email, remote_data,
                                   // collision, land_collision, moving, at_target, not_at_target, step, drop, experience, take, rez,
                                   // copy, give
  QString object;                 // the object touched, attached, detached or whose dialog is answered (empty: the first)
  QString kind = "say";           // chat: say, whisper or shout (the range from the avatar)
  int channel = 0;
  QString name;                   // avatar name (empty: the owner)
  QString id;                     // avatar key (empty: the owner)
  QString text;                   // chat text, or the dialog button
  int point = 0;                  // attach: the point (0: keep the object's point, or 1 when it has none)
  int link = 0;                   // touch (step 9a): the prim touched; sit (step 9b-5): the prim sat on (0: the root)
  int change = 0;                 // changed (step 9b-2): the CHANGED_* flags, added together
  int levels = 0;                 // control (step 9b-6): the CONTROL_* flags held now
  int edges = 0;                  // control: the CONTROL_* flags that changed
  double skip = 0.0;              // time_jump: the seconds the simulated clock moves forward at once
  // cross (15 Dec 2026, sltiming.h): the region the owner crosses into with everything of the test, and how long the
  // scripts wait (1.1 to 1.8 seconds measured in Second Life)
  QString region;
  double pause = DEFAULT_CROSS_PAUSE;
  bool teleport = false;          // cross: a teleport, so changed gets CHANGED_TELEPORT too (OpenCollar test round 3)
  static constexpr double DEFAULT_CROSS_PAUSE = 1.5;
  static constexpr double MAX_CROSS_PAUSE = 30.0;
  // relog (18 Dec 2026, the owner's third chat log): the owner logs out and in again. "offline": the seconds away;
  // "detach_event": whether the worn scripts get attach(NULL_KEY) at the logout (Second Life no longer sends it, the wiki
  // says, but scripts should be ready for it); "name_wait": the seconds after the login when avatar names are still "".
  double offline = DEFAULT_RELOG_OFFLINE;
  bool detachEvent = false;
  double nameWait = DEFAULT_NAME_WAIT;
  static constexpr double DEFAULT_RELOG_OFFLINE = 30.0;
  static constexpr double MAX_RELOG_OFFLINE = 3600.0;
  static constexpr double DEFAULT_NAME_WAIT = 2.0;
  static constexpr double MAX_NAME_WAIT = 30.0;
  double hold = 0.0;              // touch (gap list 2, step 1): seconds the touch is held (0: a click)
  TouchHit touchHit;              // touch (7 Dec 2026): where it hit: face, st, uv, normal, binormal, touch_pos
  bool hasTouchHit = false;       // the input gave at least one of those (logged then)
  // touch: more avatars touching in the same event (name, key); with the first one (name/id) num_detected is their count
  std::vector<std::pair<QString, QString>> alsoTouching;
  // gap list 2, step 4: money (the L$ paid; link: the prim paid), http_request (a request from outside to a URL a script
  // got: the full URL with any path and query, empty: the newest URL of the object; method, body, headers with
  // lower-case names) and email (sender address, subject, body as the message)
  int amount = 0;
  int slot = -1;                  // script_start (the Sandbox's own input): the script that starts now (start_delay)
  QString url;
  QString method = "GET";
  QString body;
  QMap<QString, QString> headers;
  QString address;
  QString subject;
  // steps 16 and 17: remote_data (kind "request" or "reply", stored in kind; id: the message; address: the sender; text: sdata)
  int idata = 0;
  QString channelKey;
  // touch: the phases after touch_start are scheduled by the Sandbox itself as inputs: 0 the touch from outside,
  // 1 a touch event while held (at start + step * TOUCH_REPEAT), 2 touch_end (at start + hold)
  int phase = 0;
  double start = 0.0;
  int step = 0;
  // second gap list, step 6, part 2: a synthetic collision-family event for testing (there is no motion model, so
  // llDetected* data and the vector arguments are exactly as given here, nothing is simulated). "stage" is "start"
  // or "end" for moving, or "start", "end" or empty (the continuous collision or land_collision) for collision and land_collision.
  QString stage;
  float pos[3] = {0.0f, 0.0f, 0.0f};        // land_collision*: the event's own vector argument
  // at_target: the event's own arguments (a manual input; llTarget's own targets raise it after a step)
  int tnum = 0;
  float targetpos[3] = {0.0f, 0.0f, 0.0f};
  float ourpos[3] = {0.0f, 0.0f, 0.0f};
  // second gap list, step 6, part 3: "step" advances the simple motion model (gravity scaled by llSetBuoyancy;
  // llApplyImpulse already changed the velocity at once) by "dt" simulated seconds for one object, and fires
  // moving_start/moving_end itself when the object's speed crosses MOVING_SPEED_THRESHOLD. No motion model yet
  // for llMoveToTarget; at_target/not_at_target come from the manual inputs above and from the scripts' llTarget targets, checked after each step.
  double dt = 0.0;
  // several-objects job: "drop" puts an item into the object, as an avatar does by dragging it from their inventory
  // (name and id: the avatar, empty: the owner). The owner may always; anyone else only after llAllowInventoryDrop(TRUE).
  QString item;
  int itemType = 7;
  // WP-09 part 2: "take" (the owner takes the object into the owner's inventory) and "rez" (the owner rezzes the item named
  // "item" from that inventory again, at "position" when given, else where it was taken)
  bool hasPosition = false;
  float position[3] = {0.0f, 0.0f, 0.0f};
  // WP-09 parts 3 and 4: "copy" (the owner copies a rezzed object, as shift-drag in Second Life) and "give" (an avatar gives
  // the object item "item" from their inventory to the avatar "to", a name or a key); rez can name the avatar who rezzes
  QString to;
  // step 19: experience. "kind" (stored in kind) is allow or deny (the avatar in id answers the experience's question and is
  // remembered, as the wiki says), set or delete (the store is changed from outside: storeKey, and storeValue for set)
  QString storeKey;
  QString storeValue;
  // group 4: damage (the amount, DAMAGE_TYPE_*; name/id: who hit) and game_control (mode, button mask, six axes)
  double damage = 0.0;
  int damageType = 0;
  int mode = 0;
  int buttons = 0;
  QList<double> axes = {0, 0, 0, 0, 0, 0};
};

class Sandbox
{
  public:
    // WP-08 task 25: the object and script limits are the sandbox's own guard for its memory, not Second Life's (Second Life
    // has no fixed number of scripts in an object, and a region holds as many objects as its land allows). Each script may
    // take up to Limits::maxMemoryBytes (256 KiB) for its values, so MAX_SCRIPTS scripts take at most 128 MiB; the source
    // of all scripts is capped by Control::MAX_TOTAL_SOURCE_CHARS. Every message that names one says it is not an SL limit.
    static constexpr int MAX_OBJECTS = 256;
    // WP-09: objects rezzed while the world runs come on top of the given ones, up to these limits for the whole world (the
    // deleted and the taken objects count too); a sandbox limit, not Second Life's
    static constexpr int MAX_WORLD_OBJECTS = 512;
    static constexpr int MAX_WORLD_SCRIPTS = 1024;
    static constexpr int MAX_SCRIPTS_PER_OBJECT = 256;
    static constexpr int MAX_SCRIPTS = 512;         // all objects together
    // the words every message about these limits ends with, so no one takes them for Second Life's
    static const char* const GUARD_NOTE;
    static constexpr int MAX_PRIMS = 256;           // as a Second Life linkset
    static constexpr double MAX_LINK_DISTANCE = 64.0;   // metres between objects to link (the wiki: 54 m, 64 m since 27 June 2023)
    static constexpr int MAX_PENDING_INPUTS = 1000;
    static constexpr int MAX_SITTERS = 16;
    static constexpr int MAX_AVATARS = 64;          // avatars given for sensors
    static constexpr int MAX_HTTP_REPLIES = 64;     // canned replies to llHTTPRequest (step 9b-9)
    static constexpr int MAX_DETECTED = 32;         // what one sensor scan returns: 32 in Second Life since 19 March 2024 (wiki llSensor)
    static constexpr double MAX_SENSOR_RANGE = 96.0;          // avatars sitting on one object
    static constexpr double WHISPER_RANGE = 10.0;
    static constexpr double SAY_RANGE = 20.0;
    static constexpr double SHOUT_RANGE = 100.0;
    static constexpr int MAX_ATTACH_POINT = 55;
    // gap list 2, step 4: an incoming request body is cut to 2048 bytes and a header value to 255 bytes (Second Life wiki,
    // http_request); x-remote-ip is a documentation address (RFC 5737), never a real one
    static constexpr int MAX_HTTP_IN_BODY_BYTES = 2048;
    static constexpr int MAX_HTTP_HEADER_BYTES = 255;
    static const char* const REMOTE_IP;
    static const char* const DEFAULT_EMAIL_SENDER;
    // gap list 2, step 1: a held touch raises touch every TOUCH_REPEAT simulated seconds (Second Life raises it about
    // once per minimum event delay while the mouse button is held); a touch is held at most MAX_TOUCH_HOLD seconds
    static constexpr double TOUCH_REPEAT = 0.1;
    static constexpr double MAX_TOUCH_HOLD = 60.0;
    // avatars that touch in one event (num_detected; Second Life's own event queue is short too)
    static constexpr int MAX_TOUCHERS = 8;
    static const char* const OWNER_KEY;
    static const char* const OWNER_NAME;
    static const char* const NULL_KEY;
    // second gap list, step 6, part 3: the simple motion model's own choices, not from Second Life
    static constexpr float GRAVITY_Z = -9.8f;              // metres/s^2 along z, scaled by (1 - buoyancy)
    static constexpr float MOVING_SPEED_THRESHOLD = 0.1f;  // moving_start/moving_end fire when speed (m/s) crosses this
    static constexpr double MAX_STEP_SECONDS = 60.0;       // one "step" input advances the model by at most this many seconds

    Sandbox(RlvState& rlv, bool tagEntries);
    ~Sandbox();
    Sandbox(const Sandbox&) = delete;
    Sandbox& operator=(const Sandbox&) = delete;

    // WP-08 task 39, the crawl's world snapshot: makes this sandbox (built from the same request with the same compiled
    // scripts, not started) the same as other, a sandbox that ran its start. False with why when it cannot: other rezzed
    // or loaded something, a script is SLua, or the two were not built alike. The caller compares a run from the
    // snapshot with a fresh run once (Crawl), because a state the copy misses would only show as a different answer.
    bool restoreFrom(const Sandbox& other, QString& why);
    // whether a started sandbox can be a snapshot now (nothing waiting to be rezzed or loaded, no SLua script)
    bool canBeSnapshot(QString& why) const;

    // Adds an object with its compiled script (kept alive by the Sandbox). Before start() only.
    // Returns an empty string, or why the object was refused.
    QString addObject(const ObjectSpec& spec, std::shared_ptr<const Script> script, const Limits& limits = Limits());
    // Step 9a: an object with several scripts (1 to MAX_SCRIPTS_PER_OBJECT); log entries of its scripts
    // have "script" (the script's name)
    QString addObject(const ObjectSpec& spec, const std::vector<ScriptEntry>& scripts, const Limits& limits = Limits());
    // Step 9b-7: an avatar for the sensors to find. Before start() only; returns why it was refused, or an empty string.
    QString addAvatar(const AvatarSpec& avatar);
    // the velocity of an avatar of the avatars list (Anafin HUD test: llDetectedVel of a collision, llGetVel of an
    // attachment); false, out set to zero, for a key that is not listed (the owner stands still unless listed)
    bool avatarVelocity(const QString& key, float out[3]) const;
    // Step 9b-9: the canned replies to llHTTPRequest for every object (at most MAX_HTTP_REPLIES). Before start() only.
    QString setHttpReplies(const std::vector<HttpReply>& replies);
    // Anafin HUD test: how the llTransferLindenDollars calls of the whole world are answered, in call order (at most
    // TransferPlan::MAX_PLANS). Before start() only.
    QString setTransfers(const std::vector<TransferPlan>& plans);
    // Anafin HUD test, gaps 4 and 6: how the owner answers llRequestPermissions, and how RLV viewer replies and dataserver
    // replies come, for the whole world, in call order (at most AnswerPlan::MAX_PLANS each). Before start() only.
    QString setAnswers(AnswerKind kind, const AnswerPlans& plans);
    // Anafin HUD test, gap 4: whether an avatar is online now (only an avatar of the avatars list can be offline), and the
    // name of a listed avatar that is offline now
    // Gap list 2, step 3: the region's settings (name, corner, ground, water, day, start time). Before start() only.
    QString setRegion(const RegionSettings& region);
    const RegionSettings& region() const { return m_region; }
    // Step 19: the experience of the world (with its key-value store) and the estate. Before start() only.
    QString setExperience(const ExperienceState& experience);
    QString setEstate(const EstateState& estate);
    // job 23: the built-in RLV relay worn by the owner (none unless set; before start)
    QString setRelay(const RlvRelay::Settings& settings);
    const RlvRelay* relay() const { return m_relay.get(); }
    const ExperienceState& experience() const { return m_experience; }
    // Anafin HUD test, gap 3: the order the scripts run in (default Fixed); seed is used by Shuffle only. Before start() only.
    void setRunOrder(RunOrder mode, quint32 seed = 0);
    RunOrder runOrder() const { return m_orderMode; }
    quint32 runSeed() const { return m_orderSeed; }
    // the scripts in the order they run now, each "object/script"
    QStringList runOrderNames();
    const EstateState& estate() const { return m_estate; }
    // state_entry of every object (in order), then attach for the attached ones
    void start();
    // an input; refused (false) when MAX_PENDING_INPUTS are waiting
    bool addInput(const SandboxInput& input);
    // runs everything due until the simulated clock reaches end (seconds since the start)
    // syncClocks false (WP-08 task 39, the crawl snapshot): the scripts' clocks stay where their last event left them,
    // so a run that goes on from a copy is the same as one that never stopped
    void runUntil(double end, bool syncClocks = true);
    // Pingle-Works wish 5: moves the clock forward by seconds in one jump, without running the time in between. Every clock
    // (llGetUnixTime, llGetTimestamp, llGetWallclock, llGetTimeOfDay, llGetTime) moves; a timer or sensor that fell due fires once
    // and then counts its interval from the new time; replies and requests waiting for their time are delivered or time out.
    // Returns the seconds really skipped (the clock never passes the sandbox's ceiling of 10 million seconds).
    double skipTime(double seconds);
    // a fresh real-time, step and event budget for every script and an empty log (before lsl_event)
    void newCommand();

    double now() const { return m_now; }
    // 8 Dec 2026 (sandbox gap item 3): the end of the run before start() (runUntil sets it too). An event that would start
    // after it waits; one that started before it runs to its end. The log and "time" then end at the asked seconds, or
    // at most one event's own time (a sleep or a forced delay in it) later.
    void setEnd(double seconds);
    // the events that wait in the scripts' queues at the end of the run (they run if the test asks for more seconds)
    int waitingEvents() const;
    int objectCount() const { return int(m_objects.size()); }
    // every script of every object, objects in order, each object's scripts in order
    int scriptCount() const { return int(m_slots.size()); }
    int indexOf(const QString& name) const;
    const QJsonArray& log() const { return m_log.entries(); }
    bool truncated() const { return m_log.truncated(); }
    // how many log entries the run keeps (World::MAX_LOG_ENTRIES unless "log_limit" asked for more)
    void setLogLimit(int limit) { m_log.setLogLimit(limit); }
    // Pingle-Works report after WP-14: the script in this slot starts this many simulated seconds after the run starts,
    // not at once (before start(); 0 to MAX_START_DELAY). Until then it gets no events, as a script not yet running.
    static constexpr double MAX_START_DELAY = 60.0;
    void setStartDelay(int slot, double seconds);
    // the L$ balances (Pingle-Works report after WP-14): the owner's and the avatars' given in lsl_run; off when none is given
    // (the avatars' "balance" are added here; on when any balance is counted)
    void setMoney(const MoneyBook& book);
    const MoneyBook& money() const { return m_money; }
    // the balances that are counted, as [{name, key, balance}] (empty when off)
    QJsonArray balancesJson() const;
    int logLimit() const { return m_log.logLimit(); }
    bool allStopped() const;
    // the objects as plain data: name, key, owner, where, state, stopped, listens, timer, restrictions
    QJsonArray objectsJson() const;
    // The memory report: one entry per script that ran (object, script, limit, code, values_peak, peak, percent, warning), where
    // peak is the estimated code plus the most the values used at any time, held against the script's limit. "warning" is
    // there when it reaches Limits::MEMORY_WARN_PERCENT of the limit. Script Lab's page and pinglyscript print these.
    QJsonArray memoryReport() const;
    // the scripts whose open listeners only grew in the run (Interpreter::listensOnlyGrew): {object, script, open_listens}
    QJsonArray listenGrowth() const;
    // item 5 of the sandbox gap list: the chat throttles of the run, by owner key (lower case)
    const std::map<QString, ChatThrottle>& chatThrottles() const { return m_chatThrottles; }
    // the newest dialog shown by any object (empty when none)
    QJsonObject lastDialog() const { return m_lastDialog; }
    // F7: true holds the chat said while the scripts enter their default state and delivers it once every
    // state_entry has run (default false: heard only by the listens open at that moment)
    void setSettleStartup(bool on) { m_settleStartup = on; }
    // the start of the llFrand sequence of the script in this place of the world (F5)
    static quint32 randomSeed(int slot);
    int rlvLines() const;
    int refusedLines() const;
    // the first script of an object
    Interpreter& interpreter(int index);
    const Interpreter& interpreter(int index) const;
    // a script by its place in scriptCount()
    Interpreter& scriptInterpreter(int slot) { return *m_slots[size_t(slot)].interp; }
    const Interpreter& scriptInterpreter(int slot) const { return *m_slots[size_t(slot)].interp; }
    // how many prims an object has
    int prims(int index) const { return m_objects[size_t(index)].spec.prims; }
    // the Linkset Data of an object
    const LinksetData& linksetData(int index) const { return m_objects[size_t(index)].data; }
    // step 9b-4: the simulated inventory of an object now (its items and scripts; the Script Lab panel shows it)
    const Inventory& inventory(int index) const { return m_objects[size_t(index)].inventory; }
    // WP-09 part 2: the owner's inventory: the objects the owner took (each item holds its object with its state)
    const Inventory& ownerInventory() const { return m_ownerInventory; }
    // the avatars whose inventory holds something: [{name, key, items: [{name, type}]}] (the owner first)
    QJsonArray inventoriesJson() const;
    RlvState& rlv() { return m_rlv; }
    // Several avatars with RLV: the RLV state that avatar's viewer holds (the owner: rlv()); null when it wears none
    RlvState* rlvFor(const QString& avatarKey) const;
    // the avatars of the list that wear their own viewer, as the answer shows them: [{name, key, mode, lines, state}]
    QJsonArray avatarRlvJson() const;
    bool hasAvatarViewers() const { return !m_viewers.empty(); }

  private:
    friend class ObjectWorld;
    friend class SandboxAvatar;
    // step 9b-5: an avatar sitting on an object: on a prim's sit target, or just on the prim
    struct Sitter
    {
      QString key;
      QString name;
      int link = 1;
      bool onTarget = false;
    };
    struct Object
    {
      ObjectSpec spec;
      QJsonObject dialog;          // the object's newest dialog
      QJsonObject textBox;         // the object's newest llTextBox (the textbox input answers it; F4 of the Script Lab test report)
      // the newest dialog and text box shown to each avatar (by key, lower case): a press answers the one shown to the
      // avatar who presses (OpenCollar stress test, 6 Dec 2026, item 3)
      QHash<QString, QJsonObject> dialogTo;
      QHash<QString, QJsonObject> textBoxTo;
      LinksetData data;            // step 9a: belongs to the object, not to a script
      PrimStore prims;             // step 9b-3: the simulated prims and the status flags of the object
      Inventory inventory;         // step 9b-4: the items and the object's scripts
      std::vector<Sitter> sitters; // step 9b-5
      std::deque<double> httpTimes;  // step 9b-9: when its recent llHTTPRequest calls were made (the throttle)
      QString name;                // step 9b-1: the name now (llSetObjectName); spec.name stays the object's handle in logs and inputs
      QString description;         // the description now (llSetObjectDesc)
      bool tagScripts = false;     // given with "scripts": log entries name the script
      bool dead = false;           // gap list 2, step 2: deleted with llDie (its scripts stopped; nothing finds it any more)
      // WP-09: in an inventory (taken by the owner or derezzed into an object): its scripts keep their state but run nothing,
      // and nothing in the world finds it until it is rezzed again
      bool taken = false;
      bool gone() const { return dead || taken; }
      // WP-08 task 34: when it was put on by an attach input (0: worn from the start); llGetAttachedList and
      // llGetAttachedListFiltered list "in the order they were attached" (the wiki)
      quint64 attachOrder = 0;
      // OpenCollar test round 3: the region a "stays" object was left in (empty: the owner's region). It hears nothing from
      // the owner's region and is not heard there, until the owner comes back
      QString leftIn;
      QString rezzer;              // WP-09: the key of the object that rezzed it last (empty: given in the request or rezzed by the owner)
      QString startString;         // WP-09: llGetStartString (REZ_PARAM_STRING of llRezObjectWithParams)
      std::deque<Email> mail;      // gap list 2, step 4: the object's mailbox (email inputs; llGetNextEmail)
      // second gap list, step 6, part 3: llGetVel and the simple motion model; llApplyImpulse changes velocity
      // at once, "step" inputs advance it by gravity/buoyancy. llSetBuoyancy clamped to 0 (full gravity) .. 1
      // (floats); "moving" is the last known speed-vs-threshold state, for moving_start/moving_end.
      float velocity[3] = {0.0f, 0.0f, 0.0f};
      float buoyancy = 0.0f;
      float force[3] = {0.0f, 0.0f, 0.0f};   // third gap list run, step 6: llSetForce record
      float damage = 0.0f;                   // step 7: llSetDamage
      KeyframedMotion keyframes;             // step 8: llSetKeyframedMotion
      CharacterState character;              // WP-08: llCreateCharacter and the pathfinding functions (pathfinding.h)
      PhysicsState physics;                  // step 18: llGetAccel and the other physics reads
      GapState gap;                          // WP-08 task 29: what every script of the object shares (rezzed, notecard cache)
      // step 9: llCreateLink. A linked object stays in the list; linkedTo is its root's place (-1: not a child) and the
      // root's linkChildren lists the objects linked to it, the newest first (each joins at link 2). ownPrims is what the
      // object had before; spec.prims is the whole linkset's count while linked, so every script reads the same count.
      int ownPrims = 1;
      int linkedTo = -1;
      std::vector<int> linkChildren;
      bool moving = false;
      // several-objects job: llSetRemoteScriptAccessPin (0: remote loading off), llAllowInventoryDrop, and the limits
      // its scripts were added with (a script loaded with llRemoteLoadScriptPin gets them too)
      int remotePin = 0;
      bool allowDrop = false;
      Limits limits;
      int firstSlot = 0;
      int slotCount = 0;
    };
    struct Slot
    {
      int object = 0;
      QString name;
      int link = 1;
      std::shared_ptr<const Script> script;
      std::unique_ptr<ObjectWorld> world;
      std::unique_ptr<Interpreter> interp;
      // several-objects job: the start parameter llRemoteLoadScriptPin gave (until the script resets)
      bool ownStartParameter = false;
      int startParameter = 0;
      bool startRunning = true;   // false: starts as a script that is not running (ScriptEntry::running)
      double startDelay = 0.0;    // simulated seconds before it starts ("start_delay")
    };
    // several-objects job: a script llRemoteLoadScriptPin puts into another object. It is added after the scripts have run
    // (runQueues), because adding a script moves the others in m_slots.
    struct PendingLoad
    {
      int object = 0;
      QString name;
      std::shared_ptr<const Script> script;
      bool running = true;
      int param = 0;
      double time = 0.0;
    };

    QString add(const ObjectSpec& spec, const std::vector<ScriptEntry>& scripts, const Limits& limits, bool tagScripts);
    // makes the object and its scripts (checked already); answers its place in m_objects
    int createObject(const ObjectSpec& spec, const std::vector<ScriptEntry>& scripts, const Limits& limits, bool tagScripts);

    // WP-09 parts 1 and 2: an object a script rezzes from an item of its object's inventory (llRezObject and friends). It is
    // made after the scripts of the round have run (applyRezzes), because a new object adds scripts to m_slots.
    struct PendingRez
    {
      int from = 0;                // the rezzing object's place in m_objects
      int slot = 0;                // the rezzing script (object_rez goes to it); rezzes are made before llRemoteLoadScriptPin moves slots
      double time = 0.0;
      InventoryItem item;
      QString key;
      float position[3] = {0.0f, 0.0f, 0.0f};
      int param = 0;
      QString startString;
    };
    bool rezObject(int from, double time, const InventoryItem& item, const float pos[3], int param, const QString& startString,
                   QString& key, QString& problem);
    bool applyRezzes();
    bool derezObject(int from, double time, const QString& key, int flag);
    // a key no object has (rezzed objects get a new one every time)
    QString newObjectKey();
    // a handle (spec.name, the name in logs and inputs) no other object has, made from the item's name
    QString newHandle(const QString& itemName) const;
    // the object goes into an inventory: into an avatar's (into < 0; the owner's unless avatarKey names an avatar of the list)
    // or into the object at that place; logs a take entry and answers the item's name (empty: the inventory was full)
    QString takeObject(int index, double time, int into, const QString& by, const QString& avatarKey = QString(OWNER_KEY));
    // WP-09: a new object made from an item with contents (owned by ownerKey; logs rezzed, starts its scripts)
    int makeObject(const InventoryItem& item, double time, const QString& key, const float pos[3], int param, const QString& startString,
                   const QString& rezzerKey, const QString& by, const QString& ownerKey, Limits limits);
    // WP-09 parts 2 to 4: the object a stored item of that inventory holds comes back into the world (owned by ownerKey); a
    // copyable item stays behind with a copy of the object (part 3). Answers the object's place, or -1.
    // keepOrRemove(place) is called with the copy's place (the item keeps it) or -1 (the item leaves its inventory).
    int rezStored(const InventoryItem& item, const std::function<void(int)>& keepOrRemove, double time, const QString& key,
                  const float pos[3], int param, const QString& startString, const QString& rezzerKey, const QString& by,
                  const QString& ownerKey);
    // a taken object comes back into the world with a new key (on_rez in every script)
    void reviveObject(int index, double time, const QString& key, const float pos[3], int param, const QString& startString,
                      const QString& rezzer, const QString& by);
    // the inputs that go to one object (touch, sit, money, dialog, ...), one step per input
    // (sandbox_input.cpp): what they share is checked first, in deliverToObject
    struct ObjectInput
    {
      const SandboxInput& input;
      Object& o;
      int target;
      QJsonObject& entry;
      double t;
      const QString& name;
      const QString& key;
    };
    void deliverToObject(const SandboxInput& input, int target, const QString& name, const QString& key, bool single);
    void inputTouch(ObjectInput& in);
    void inputControl(ObjectInput& in);
    void inputDamage(ObjectInput& in);
    void inputGameControl(ObjectInput& in);
    void inputDrop(ObjectInput& in);
    void inputSit(ObjectInput& in);
    void inputStand(ObjectInput& in);
    void inputMoney(ObjectInput& in);
    void inputCollision(ObjectInput& in);
    void inputLandCollision(ObjectInput& in);
    void inputMoving(ObjectInput& in);
    void inputAtTarget(ObjectInput& in);
    void inputNotAtTarget(ObjectInput& in);
    void inputStep(ObjectInput& in);
    void inputEmail(ObjectInput& in);
    void inputRemoteData(ObjectInput& in);
    void inputChanged(ObjectInput& in);
    void inputAttach(ObjectInput& in);
    void inputDetach(ObjectInput& in);
    void inputDialogAnswer(ObjectInput& in);
    // the take and rez inputs
    void deliverCross(const SandboxInput& input);   // 15 Dec 2026: a region crossing (sltiming.h)
    void deliverRelog(const SandboxInput& input);   // 18 Dec 2026: the owner logs out ...
    void deliverLogin(const SandboxInput& input);   // ... and in again ("relog_login", the Sandbox's own input)
    void deliverTake(const SandboxInput& input);
    void deliverRez(const SandboxInput& input);
    // WP-09 part 3: a copy of the object at that place, with a new key and a new handle: the same name, description, Linkset
    // Data, prims, inventory and permissions, and its scripts in the same state (globals, state, listens, timer). taken: the
    // copy is in an inventory (an object item that stays behind), else in the world at the same place. -1 with problem when
    // a limit of the sandbox stops it.
    int cloneObject(int index, double time, bool taken, QString& problem);
    // WP-09 part 3: the copy input
    void deliverCopy(const SandboxInput& input);
    // WP-09 part 4: the give input; an avatar's inventory to write (the owner's, or one of the avatars list), null if unknown
    void deliverGive(const SandboxInput& input);
    Inventory* avatarInventoryFor(const QString& key);
    // the owner of the object at that place changes to the avatar key: the owner gets the next owner's permissions, the
    // scripts get changed(CHANGED_OWNER) (not while it is in an inventory: then on the next rez); logs owner_changed
    void changeOwner(int index, double time, const QString& key, const QString& how);
    // WP-09 part 4: llTransferOwnership (the change waits until the scripts of the round have run, applyTransfers)
    int transferOwnership(int from, double time, const QString& agent, int flags);
    bool applyTransfers();
    // an item put into an avatar's inventory: a name that is there already gets a number, as takeObject does; false when full
    bool addToAvatar(Inventory& target, InventoryItem item, const QString& key);
    // a rezzed object whose item came to a new owner: after on_rez its scripts get changed(CHANGED_OWNER)
    void ownerChangedEvent(int index, double time);

    // called by the scripts' worlds; from is a slot
    void chat(int from, double time, const QString& kind, int channel, const QString& text);
    void chatTo(int from, double time, const QString& target, int channel, const QString& text);
    void dialog(int from, double time, const QString& avatar, const QString& message, const QStringList& buttons, int channel);
    // queues link_message in every script the link reaches; answers how many
    int messageLinked(int from, double time, int link, int num, const QString& str, const QString& id);
    void linksetDataChanged(int from, double time, int action, const QString& name, const QString& value);
    // step 9: llCreateLink (joins the object of script slot from with the object whose key is target; false when it did not
    // link) and llBreakAllLinks (answers how many objects were separated from the root)
    bool createLink(int from, double time, const QString& target, bool parent);
    int breakAllLinks(int from, double time);
    // step 18: llBreakLink separates the object that holds the prim with this link number (true when one was separated)
    bool breakLink(int from, double time, int link);
    int rootObject(int object) const { const int r = m_objects[size_t(object)].linkedTo; return r >= 0 ? r : object; }
    // the link number of the first prim of an object inside its linkset (1 for a root or an object that is not linked)
    int linkOffset(int object) const;
    // step 9b-4: the object's inventory changed (changed with CHANGED_INVENTORY to its scripts); llGiveInventory to a key
    void inventoryChanged(int from, double time);
    QString giveInventory(int from, double time, const QString& to, const InventoryItem& item);
    // several-objects job: llGiveInventoryList, llRemoteLoadScriptPin (and the loads waiting to be done), llAllowInventoryDrop
    QString giveInventoryList(int from, double time, const QString& to, const std::vector<InventoryItem>& items, QStringList& refused);
    QString remoteLoadScript(int from, double time, const QString& target, const QString& name, int pin, bool running, int param);
    bool applyLoads();
    void dropInventory(const SandboxInput& input, int target, QJsonObject& entry, double t);
    // step 9b-5: llUnSit on an avatar sitting on the script's own object; an avatar sitting anywhere in the world
    bool unSit(int from, double time, const QString& key);
    // step 9b-9: http_response to every script in the prim of the requesting script
    void httpResponse(int from, double time, const QString& id, int status, int truncatedAt, const QString& body, double at = -1.0);
    std::vector<Detected> sense(int from, const QString& name, const QString& id, int type, double range, double arc);
    // gap list 2, step 2: llDie (the object is gone and its other scripts stop), another script of the same prim by
    // name (a slot, or -1), and what llGetObjectDetails knows about a key
    void die(int from, double time);
    // deletes the object at that place: its scripts stop (all but the slot except, which stops by itself)
    void killObject(int index, double time, int except, const QString& message);
    int scriptInPrim(int from, const QString& name) const;
    bool details(int from, const QString& key, ObjectDetails& out) const;
    // gap list 2, step 3: the avatars in the region (llGetAgentList): the owner unless listed, the listed avatars in
    // their order, then avatars sitting on an object that are not listed
    QStringList agents(int from = -1) const;
    QStringList objectKeys() const;   // steps 13 to 15: the live objects (llCastRay)
    // gap list 2, step 4: the URLs of the fake web server, each held by one script (a slot)
    struct UrlEntry
    {
      QString url;
      int slot = 0;
    };
    // frees every URL held by a script of the object; answers how many
    int releaseObjectUrls(int object);
    void deliverHttp(const SandboxInput& input);
    // step 19: an experience input
    void deliverExperience(const SandboxInput& input);
    bool isSitting(const QString& key) const;
    bool hasAttachments() const;
    QStringList attachedKeys(const QString& avatar) const;
    std::vector<std::pair<QString, int>> attachmentsOf(const QString& avatar) const;
    std::vector<const Object*> wornBy(const QString& avatar) const;   // WP-08 task 34: in attach order
    // the owner of an object: the one in its spec, or the owner of the world when it names none (code review 8 Dec 2026: the
    // same expression was written out 27 times)
    static QString ownerOf(const Object& o) { return o.spec.ownerKey.isEmpty() ? QString(OWNER_KEY) : o.spec.ownerKey; }
    // sandbox_damage.cpp (WP-08 task 29): one hit is shared by every script of the objects it reaches. Each script with
    // on_damage gets it; when the last of them is done (or dropped it) the damage is applied once (damageDone, settleHit).
    struct DamageHit
    {
      QString sourceKey, sourceName, sourceOwner;
      double amount = 0.0;
      int type = 0;
      std::vector<int> objects;     // the objects whose scripts get the events
      QString avatar;               // the avatar hit (lower case), empty for an object
      int waiting = 0;              // scripts whose on_damage has not finished
      bool adjusted = false;        // a script changed the damage with llAdjustDamage (the last one to finish wins: a guess)
      float damage = 0.0f;
    };
    // from: the calling script's slot (-1: a test input); sourceWornByTarget: the source is worn by, or seats, the avatar it
    // hits, so on_damage does not fire (the wiki). false: nothing in the world has that key.
    bool startHit(int from, double time, const QString& sourceKey, const QString& sourceName, const QString& sourceOwner, bool sourceObject,
                  const QString& target, double amount, int type);
    bool damageOther(int from, double time, const QString& target, double amount, int type);
    bool damageDone(int from, double time, const Detected& d);
    void settleHit(int from, double time, int hit);
    bool healthOf(int from, const QString& key, double& health);
    // the health of an object of the world: its root prim's PRIM_HEALTH (OBJECT_HEALTH)
    float objectHealth(int object);
    // A8 of the 8 Dec code review: a key written with capital letters is the same avatar or object; the key as the sandbox
    // keeps it (the given key when nothing matches)
    QString knownKey(const QString& key) const;
    int linkNumber(int slot) const;
    // parked item 5 (7 Dec 2026): the key of the prim a script is in. The root prim has the object's key, a child prim
    // a key made from the object's key and its own link number (as llGetLinkKey); it stays when objects are linked.
    QString primKey(int slot) const;
    // true when key is the object's key or the key of one of its child prims (llKey2Name, llGetObjectDetails)
    bool hasPrimKey(const Object& o, const QString& key) const;
    // WP-08: raises path_update in the scripts of the object's root prim
    void pathUpdateToRoot(int object, int type);
    void where(int index, float out[3]) const;
    QString nameOf(const QString& key, int from = -1) const;
    // Anafin HUD test, gap 4: the simulated time now for a script (its own clock runs ahead of the world's while it runs)
    double timeFor(int slot) const;
    bool avatarOnlineAt(const QString& key, double t) const;
    // 18 Dec 2026 (relog): the owner is logged out at t; avatar names are not known yet at t (just after a login)
    bool ownerAwayAt(double t) const { return t >= m_ownerAwayFrom && t < m_ownerAwayUntil; }
    bool namesLoadingAt(double t) const { return t >= m_namesFrom && t < m_namesUntil; }
    QString ownerOf(const QString& key) const;

    void deliver(const SandboxInput& input);
    // gap list 2, step 1: one phase of a touch to the scripts that get it, and the next phase scheduled as an input
    QString toucherName(const std::pair<QString, QString>& other) const;
    void touchPhase(const SandboxInput& input, double t);
    void schedule(const SandboxInput& input);
    void runQueues();
    // the slots in run order (recomputed when the number of scripts changes, for example after llRemoteLoadScriptPin)
    std::vector<int> orderedSlots();
    // the avatar that sends an input: name and key
    void avatar(const SandboxInput& input, QString& name, QString& key) const;
    // job 23: the relay hears a line on its channel (targeted: llRegionSayTo to the owner); its answers go to the speaker
    // llRegionSayTo to an avatar on a channel other than 0: every prim of what the avatar wears hears it
    void chatToWorn(int from, double time, const QString& avatar, int channel, const QString& text);
    void relayHears(int from, double time, const QString& kind, const QString& text, bool targeted);
    // job 23: lines of the relay (or of the viewer, as the owner) to the controller objects
    void relaySend(double time, const QVector<RlvRelay::Message>& messages);
    // the RLV state of the avatar wearing the object, or null (not worn, or worn by an avatar without a viewer)
    RlvState* wearerRlv(const Object& o) const;
    // why the RLV restrictions of the toucher stop it touching the object, or empty (an avatar without a viewer: empty)
    QString rlvBlocksTouch(const QString& toucher, int target) const;
    // where an avatar stands: the owner at AVATAR_POSITION, a listed avatar at its position
    void avatarPlace(const QString& key, float out[3]) const;
    // job 23: the relay_release and relay_ping inputs
    void relayInput(const SandboxInput& input, double time);
    static double distance(const float a[3], const float b[3]);

    RlvState& m_rlv;
    // Several avatars with RLV: one viewer (own RlvState) for each avatar of the list that asked for one. The state is
    // declared last, so it goes first when the viewer is removed (it points at the avatar view).
    struct Viewer
    {
      QString key;
      std::unique_ptr<SandboxAvatar> view;
      std::unique_ptr<RlvState> rlv;
    };
    std::vector<Viewer> m_viewers;
    // WP-07: what the owner's avatar sits on and wears, for the RLV questions (@getsitid, @getattach); given to
    // m_rlv only while scripts run (start, runUntil), so an rlv_command between runs keeps the fixed answers
    std::unique_ptr<SandboxAvatar> m_avatarView;
    bool m_tag;
    std::unique_ptr<RlvRelay> m_relay;   // job 23: the built-in relay, or none
    bool m_started = false;
    World m_log;                   // the shared log
    std::vector<Object> m_objects;
    std::vector<Slot> m_slots;
    std::vector<AvatarSpec> m_avatars;
    // relog (18 Dec 2026): when the owner is away, the objects worn then, and when names are "" after the login
    double m_ownerAwayFrom = -1.0, m_ownerAwayUntil = -1.0;
    double m_namesFrom = -1.0, m_namesUntil = -1.0;
    std::vector<int> m_relogObjects;
    std::vector<HttpReply> m_http;
    MoneyBook m_money;                        // the L$ balances (off unless the run gives "balance")
    std::vector<TransferPlan> m_transfers;   // Anafin HUD test: "transfers" of lsl_run, used in call order by every object
    size_t m_transferNext = 0;
    AnswerPlans m_answers[3];               // Anafin HUD test: "permissions" and "replies" of lsl_run, by AnswerKind
    RegionSettings m_region;
    ExperienceState m_experience;
    EstateState m_estate;
    std::vector<UrlEntry> m_urls;
    int m_requestCounter = 0;
    std::vector<SandboxInput> m_inputs;   // sorted by time, stable
    double m_now = 0.0;
    double m_end = std::numeric_limits<double>::infinity();   // setEnd
    QJsonObject m_lastDialog;
    int m_lastTextBoxObject = -1;
    bool m_settleStartup = false;
    bool m_settling = false;      // during start() with m_settleStartup: chat is held
    struct HeldChat { int from; double time; QString kind; QString target; int channel; QString text; bool to; };
    std::vector<HeldChat> m_heldChat;
    SharedState m_shared;                // WP-08 task 29: sky, parcel, avatar health, game controller, damage throttle
    std::map<int, DamageHit> m_damageHits;
    int m_hitCounter = 0;
    quint64 m_attachCounter = 0;   // WP-08 task 34: the order of attach inputs
    std::map<QString, ChatThrottle> m_chatThrottles;   // item 5 of the sandbox gap list: Second Life's chat throttles, by owner key   // the object whose text box came last: the textbox input's default
    std::vector<PendingLoad> m_loads;
    std::vector<PendingRez> m_rezzes;   // WP-09
    Inventory m_ownerInventory;         // WP-09 part 2
    std::map<QString, Inventory> m_avatarInventories;   // WP-09 part 4: the avatars of the list, by key
    struct PendingTransfer { int object = 0; double time = 0.0; QString agent; int flags = 0; };
    std::vector<PendingTransfer> m_ownerTransfers;      // WP-09 part 4: llTransferOwnership
    int m_rezCounter = 0;
    RunOrder m_orderMode = RunOrder::Fixed;
    quint32 m_orderSeed = 0;
    std::vector<int> m_order;
    size_t m_orderFor = 0;   // m_order is valid while m_slots.size() equals this (and m_order is not empty)
};

} // namespace lsl

#endif
