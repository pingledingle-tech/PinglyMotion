/*
 * PinglyMotion Script Lab - LSL interpreter: running a script
 *
 * Runs a checked Script (parser.h) in a sandbox with a simulated clock: the
 * default state's state_entry first, then the events in order (timer, listen
 * for chat given as input, touch_start, touch, touch_end, run_time_permissions). Nothing waits
 * for real time; llSleep and timers move the simulated clock.
 *
 * Hard limits keep a bad or hostile script from hanging the program or using
 * up memory: steps, call depth, nesting while running, memory of the
 * variables, string and list sizes, events, and real time. When a limit is
 * hit the script stops and the log says why.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_INTERP_H
#define LSL_INTERP_H

#include <deque>
#include <limits>
#include <memory>
#include <vector>

#include <QMap>
#include <QString>
#include <QStringList>

#include "ast.h"
#include "world.h"

namespace lsl
{

namespace builtin_detail { enum class Fn; }   // the built-in functions that run (builtins_internal.h)
class SluaHost;      // WP-20: runs an SLua script in this interpreter (src/scriptlab/lua/sluahost.h)
struct SluaBridge;

// The clock behind the real-time limit (Limits::maxWallMs), in milliseconds; only differences count.
// The program always uses the machine's steady clock. A test may put its own clock in, so a busy
// machine cannot reach the real-time limit before the step, memory or recursion limit the test is
// about, and the real-time limit itself is tested without waiting (tests/tst_lslinterp.cpp).
class WallClock
{
public:
  using Source = qint64 (*)();
  static qint64 now();
  // nullptr puts the steady clock back; returns the clock that was in use (nullptr: the steady clock)
  static Source setSource(Source source);
};

struct Limits
{
  // OpenCollar stress test, 6 Dec 2026, item 5: the step and real-time limits count per event, so a script that does a
  // little work every second runs as long as the test asks; Second Life has no such limits, they catch endless loops
  qint64 maxSteps = 500000;        // statements and expressions run in one event
  int maxCallDepth = 64;           // nested user function calls
  // nesting while running (statements, expressions and calls). The interpreter recurses on the native
  // stack, about 0.7 KB per level in release and unoptimised builds, so 600 levels stay well inside the
  // 1 MiB main-thread stack of Windows; 64 nested calls of a small function need under 400.
  int maxEvalDepth = 600;
  qint64 maxMemoryBytes = 262144;  // all variables together, rough count (Second Life gives a script 64 KB)
  int maxStringChars = 65536;
  int maxListLength = 4096;
  qint64 maxWallMs = 2000;         // real time for one event
  qint64 maxRunWallMs = 60000;     // real time for the whole run, from the interpreter's creation (or newBudget)
  qint64 slMemory = 0;             // > 0: run with Second Life's limit for a script (code and values together, 65536 for Mono); 0 is off
  int maxEvents = 100000;          // events handled, whole run
  int maxQueue = 64;               // events waiting (Second Life also keeps 64)
  int maxListens = 65;             // open listens (as in Second Life)
  static constexpr int MEMORY_WARN_PERCENT = 80;    // the memory report warns when code and peak values reach this share of the limit
  static constexpr int SCRIPT_MEMORY_MAX = 65536;   // llSetMemoryLimit: the most a Mono script may ask for
};

// chat or a touch from outside, at a simulated time
struct Input
{
  double at = 0.0;
  QString type = "chat";           // "chat" or "touch"
  int channel = 0;
  QString name;                    // speaker or toucher name (empty: the owner)
  QString id;                      // speaker or toucher key (empty: the owner)
  QString text;
  bool viewer = false;             // an answer of the RLV viewer (hear), logged with "from": "viewer"
};

class Interpreter
{
  public:
    Interpreter(const Script& script, World& world, const Limits& limits = Limits());
    ~Interpreter();
    // WP-20: the script is SLua (Script::slua), run by Linden Lab's engine through SluaHost instead of the LSL tree
    // where llFrand's sequence starts (the sandbox gives every script its own, F5)
    void setRandomSeed(quint32 seed) { m_random = seed; m_seedGiven = seed; }

    // enters the default state and runs state_entry (and what it queues at time 0); with run false
    // state_entry only waits in the queue (the Sandbox starts every object first, then runs them)
    void start(bool run = true);
    // Several-objects job: a script put into the object by llRemoteLoadScriptPin. Enters the default state with state_entry
    // waiting (no on_rez: the object was not rezzed); not running, the script waits with state_entry until it is set running.
    void startLoaded(bool running);
    // WP-09 part 1: a script of an object rezzed from an object item. It counts as a script that ran before the item was
    // taken: it enters the default state without state_entry and gets on_rez(start parameter). The sandbox does not know
    // what such a script did before, so its globals have their starting values and it has no listens or timer.
    void startRezzed();
    // WP-09 part 2: the object is in an inventory (taken, or derezzed into an object): the script keeps its variables,
    // state, listens, timer and waiting events but runs nothing, and new events are dropped. Back in the world (rezzed
    // again at time t) it gets on_rez(start parameter); a timer that fell due while away fires once.
    void setAway(bool away, double t = 0.0);
    // WP-09 part 3: this script (of a copy of an object, not started) takes the state of the same script in the original:
    // globals, state, listens, timer, sensor, targets, permissions and memory. Events waiting in the original are not copied
    // (the copy starts with an empty queue), nor its URLs, remote data channel or pending requests.
    void copyStateFrom(const Interpreter& other);
    // WP-08 task 39 (crawl snapshot): every part of the state of other, a script made from the same Script; LSL only
    void restoreFrom(const Interpreter& other);
    bool isSlua() const { return m_slua; }
    bool away() const { return m_away; }
    // runs events until the simulated clock reaches the given time, or nothing is left to do
    void runUntil(double seconds);
    // chat or touch at a simulated time (sorted in; an input in the past is taken at once)
    void addInput(const Input& input);
    // a message heard on a channel now, as if said nearby (step 4: RLV replies)
    void hear(int channel, const QString& name, const QString& id, const QString& text);
    // Anafin HUD test, gap 6: the same, heard at simulated time at (an RLV viewer that answers slowly, the replies option);
    // the listens are checked when it comes, so a listen closed by then does not hear it
    void hearLater(double at, int channel, const QString& text);

    // Step 5: what the Sandbox (several objects on one simulated clock) drives each script with.
    // The time of the script's next own event (its timer), or infinity.
    double nextWake() const;
    // moves the script's clock to at least t and queues the timer when it is due
    void advanceTo(double t);
    // a time jump to t: moves the clock, delivers what waited for a time before t, fires a due timer and sensor once and
    // lets them count their interval from t (advanceTo would fire a timer again and again for the skipped time)
    void skipTo(double t);
    // moves the script's clock to at least t, nothing else (a message from another object said at t)
    void syncTo(double t);
    // runs the waiting events
    void runQueue() { processQueue(); }
    void dropQueue() { clearQueue(); }   // relog (18 Dec 2026): what was waiting is lost with a logout
    // events are waiting and may start now (the script's clock has not passed the end of the run)
    bool hasQueued() const { return !m_stopped && m_running && !m_away && !m_queue.empty() && !pastEnd() && !held(); }
    // 15 Dec 2026 (the cross input): the object crosses into another region and its scripts run nothing until resumeAt
    // (their events wait); then changed(CHANGED_REGION) comes, and OBJECT_SCRIPT_TIME starts high again
    void crossRegion(double resumeAt);
    bool held() const { return m_now < m_holdUntil; }
    // 15 Dec 2026: this script's part of OBJECT_SCRIPT_TIME at simulated time t, seconds (sltiming.h; 0 when it does not run)
    double scriptTimeAt(double t) const;
    // 8 Dec 2026 (sandbox gap item 3, OpenCollar stress test round 2): the end of the run ("seconds"). An event that would
    // start after it waits in the queue: one that started before it still runs to its end (a sleep in it can end later).
    // Without this a test that asked for 80 seconds ran its waiting events on, each llDialog a second, to t=98.6.
    void setEnd(double t) { m_end = t; }
    // how many events wait in the queue of a running script (they would run if the test asked for more seconds)
    int waitingEvents() const { return (m_stopped || !m_running) ? 0 : int(m_queue.size()); }
    // stops the script when the real time limit is over; true when stopped
    bool checkRealTime();
    // a fresh real-time, step and event budget for the next command (lsl_event)
    void newBudget();
    // chat heard now on a channel from name/id: queues a listen event for every matching listen, logs nothing
    // from: the id() of the script that said it (0: an avatar or an input), for the weight view's counts
    void receive(int channel, const QString& name, const QString& id, const QString& text, quint64 from = 0);
    // queues a phase of a touch (detected key and name): touch_start, touch (while held) or touch_end;
    // link: llDetectedLinkNumber (0 in a single prim)
    enum class TouchPhase { Start, Held, End };
    void touch(const QString& id, const QString& name, int link = 0, TouchPhase phase = TouchPhase::Start);
    // several avatars in one event: (key, name) pairs, the first one is llDetected*(0); num_detected is their count
    void touch(const std::vector<std::pair<QString, QString>>& touchers, int link, TouchPhase phase, const TouchHit& hit = TouchHit());
    // queues attach (with the key, NULL_KEY on detach)
    void attachEvent(const QString& id);
    // WP-09: queues object_rez(id) once the object this script rezzed exists in the sandbox
    void objectRezEvent(const QString& id);
    // Step 9a: queues link_message (sender's link number, num, str, id) and linkset_data (action, name, value)
    void linkMessage(int sender, int num, const QString& str, const QString& id, quint64 from = 0);
    void linksetDataEvent(int action, const QString& name, const QString& value);
    // Step 9b-2: queues changed (the CHANGED_* flags, added together)
    void changedEvent(int flags);
    // Step 9b-6: queues control(avatar, levels, edges) when this script took controls with permission from that avatar and
    // the input touches a control it took (the values are cut to the controls taken)
    void controlEvent(const QString& id, int levels, int edges);
    // Group 4: damage from outside (a damage input) or from this object's own llDamage: queues on_damage(1) with the damage
    // detected (llDetectedDamage, llAdjustDamage); a script without on_damage has it applied at once. After on_damage the
    // damage is applied to the health, final_damage(1) is queued and, for an attachment whose wearer reaches 0, on_death.
    // owner: the owner of the source (empty: the source itself); onDamage false: the source is worn by the avatar it hits,
    // so on_damage does not fire (the wiki) and the damage is applied at once. Only for a plain World (one script alone):
    // the Sandbox numbers each hit and uses queueDamage, finalDamage and deathEvent, so every script of the hit shares it.
    void damageEvent(const QString& source, const QString& name, double amount, int type, const QString& owner = QString(), bool onDamage = true);
    // WP-08 task 29: queues on_damage with d (its damageHit set by the Sandbox); false when the script does not take it (no
    // on_damage in its state, not running, the queue full), so the Sandbox does not wait for it
    // several hits waiting for this script share one on_damage, up to this many (WP-08 task 34)
    static constexpr size_t MAX_DAMAGE_DETECTED = 16;
    bool queueDamage(const Detected& d);
    // WP-08 task 29: the Sandbox applied a hit: final_damage with the damage as applied, and on_death when the wearer died
    void finalDamage(const std::vector<Detected>& damage);
    void deathEvent();
    // Group 4: a game controller input from an avatar: keeps the state llGetGameControlMode* answers and queues
    // game_control(id, button_levels, axes)
    void gameControlEvent(const QString& id, int mode, int buttons, const QList<double>& axes, bool deliver = true);
    // Step 9b-9: queues http_response(request, status, metadata, body); metadata is [HTTP_BODY_TRUNCATED, truncatedAt]
    // when the body was cut (truncatedAt >= 0), else empty
    // at: the simulated time it comes (job 23; below or at now: at once)
    void httpResponseEvent(const QString& id, int status, int truncatedAt, const QString& body, double at = -1.0);
    // Gap list 2, step 4: an HTTP request from outside to a URL of this script. Queues http_request and keeps the request
    // for llHTTPResponse (HTTP_RESPONSE_TIMEOUT seconds) and llGetHTTPHeader (HTTP_HEADER_TIMEOUT seconds); false, with
    // nothing queued, when MAX_PENDING_HTTP requests wait for an answer (Second Life then answers 503)
    static constexpr int MAX_PENDING_HTTP = 64;
    static constexpr double HTTP_RESPONSE_TIMEOUT = 25.0;
    static constexpr double HTTP_HEADER_TIMEOUT = 30.0;
    bool httpRequestEvent(const IncomingRequest& request);
    // Step 17: the channel this script opened with llOpenRemoteDataChannel (empty: none) and the newest llSendRemoteData message
    static constexpr int MAX_REMOTE_MESSAGES = 64;
    QString remoteChannel() const { return m_remoteChannel; }
    QString newestRemoteSent() const { return m_remoteSent.isEmpty() ? QString() : m_remoteSent.last(); }
    bool hasRemoteSent(const QString& id) const { return m_remoteSent.contains(id); }
    // queues remote_data(REMOTE_DATA_REQUEST, channel, message, sender, idata, sdata); false, with nothing queued, when the
    // script has no open channel or the channel key is given and is another
    bool remoteDataRequest(const QString& channel, const QString& message, const QString& sender, int idata, const QString& sdata);
    // queues remote_data(REMOTE_DATA_REPLY, channel, message, sender, idata, sdata) for a message llSendRemoteData sent;
    // false, with nothing queued, for an unknown message
    bool remoteDataReply(const QString& message, const QString& sender, int idata, const QString& sdata);
    // Step 19: an avatar answered a llRequestExperiencePermissions that waits for it: queues experience_permissions(agent) for
    // reason 0 (XP_ERROR_NONE) or experience_permissions_denied(agent, reason); false, with nothing queued, when no request
    // of this script waits for that avatar
    bool experienceAnswer(const QString& agent, int reason);
    // queues money(payer, amount)
    void moneyEvent(const QString& id, int amount);
    // Second gap list, step 6, part 2: synthetic collision-family events for testing. There is no motion model, so
    // num_detected is 1 and the llDetected* data (collisionEvent) and the vector arguments (landCollisionEvent,
    // atTargetEvent) are exactly what was given; nothing moves and nothing is simulated.
    // queues collision_start, collision_end or the continuous collision (num_detected), with the other object/avatar as the one detected;
    // velocity (may be null: zero) is what llDetectedVel answers, an avatar's "velocity" from the avatars list
    void collisionEvent(const QString& id, const QString& name, int link, const QString& eventName, const float* velocity = nullptr);
    // queues land_collision_start(pos), land_collision_end(pos) or land_collision(pos)
    void landCollisionEvent(const QString& eventName, const float pos[3]);
    // queues moving_start() or moving_end()
    void movingEvent(bool end);
    // queues at_target(tnum, targetpos, ourpos)
    void atTargetEvent(int tnum, const float targetpos[3], const float ourpos[3]);
    // queues not_at_target()
    void notAtTargetEvent();
    // WP-08: queues path_update(type, []) for a pathfinding character (the Sandbox calls it after its "step" moved the character)
    void pathUpdateEvent(int type);
    // third gap list run, step 2: the object is at ourpos now (the Sandbox calls this after its motion model moved it). For
    // every target of llTarget within its range at_target(handle, targetpos, ourpos) is queued; with targets but none reached
    // not_at_target() is queued once. A target stays until llTargetRemove (Second Life too); no target: nothing happens.
    void checkTargets(const float ourpos[3]);
    int targetCount() const { return int(m_targets.size()); }
    // step 18: the same for llRotTarget. The object's rotation is ourrot now: for every rotation target within its error (the
    // angle between the two rotations, in radians) at_rot_target(handle, targetrot, ourrot) is queued; with targets but none
    // reached not_at_rot_target() is queued once. A target stays until llRotTargetRemove.
    void checkRotTargets(const float ourrot[4]);
    int rotTargetCount() const { return int(m_rotTargets.size()); }
    // the current state has a handler for this event
    bool handles(const QString& event) const;
    // Gap list 2, step 2. llSetScriptState from another script: a script that is not running keeps its variables, state,
    // listens and timer, but gets no events (they are dropped, the waiting ones too) and its timer and sensor wait
    // until it runs again. No effect on a script that stopped (an error or a limit), as in Second Life.
    bool running() const { return m_running; }
    void setRunning(bool running);
    // llResetOtherScript from another script: no effect on a script that is not running or stopped, as in Second Life
    void resetFromOtherScript();
    // WP-08 task 36: the owner resets the script in the viewer (Reset Scripts; the "reset" input and chaos): a stopped script
    // starts again too, as in Second Life; a script that never started is left alone
    void resetFromViewer();
    // stops the script from outside (llDie from another script of the object); logs an entry of that type
    void halt(const QString& kind, const QString& message);

    bool stopped() const { return m_stopped; }
    QString stopReason() const { return m_stopReason; }
    double now() const { return m_now; }
    QString currentState() const;
    qint64 steps() const { return m_steps; }
    // most steps one event took so far (the step limit counts per event)
    qint64 mostEventSteps() const { return qMax(m_mostEventSteps, m_eventSteps); }
    qint64 memoryBytes() const { return m_memory; }
    // estimate of the code's size, from the parts of the script (memmodel.h)
    qint64 codeBytes() const { return m_codeBytes; }
    // code and the memory the values took since the last reset, the number to hold against Second Life's 64 KB: memory a
    // script took for its texts and lists is not given back while it runs (only a reset, or a change of state, frees it;
    // emptying a text or a list does not). This follows the Second Life wiki and forums and is not measured yet.
    qint64 memoryEstimate() const { return codeBytes() + m_heapTop; }
    // llGetUsedMemory: the code and the values now (documented as the memory in use now)
    qint64 usedMemory() const { return codeBytes() + m_memory; }
    // llGetFreeMemory: the lowest free memory the script has had since the last reset (or change of state)
    qint64 freeMemory() const { return qMax<qint64>(0, qint64(m_memoryLimit) - memoryEstimate()); }
    // the most the values used at any time of the run (kept over resets), and with the code the number to hold against the limit
    qint64 memoryPeak() const { return m_memoryPeak; }
    qint64 memoryPeakEstimate() const { return codeBytes() + m_memoryPeak; }
    int openListens() const;
    // OpenCollar stress test, 6 Dec 2026 (new warning 2): the open listeners only grew in this run, none was closed,
    // and there are at least LISTEN_GROWTH_WARN of them
    bool listensOnlyGrew() const { return !m_listensClosed && int(m_listens.size()) >= LISTEN_GROWTH_WARN; }
    static constexpr int LISTEN_GROWTH_WARN = 10;
    double timerInterval() const { return m_timerInterval; }
    // llGetMemoryLimit: 65536 unless llSetMemoryLimit set less (the memory Second Life keeps for the script)
    int memoryLimit() const { return m_memoryLimit; }
    // true when the run holds Second Life's memory limit ("script_memory"): above it the script stops
    bool memoryLimitEnforced() const { return m_limits.slMemory > 0; }

    // Queue 1 item 5, part b (the weight view). What this script sent: llMessageLinked and chat (llSay, llWhisper,
    // llShout, llRegionSay, llRegionSayTo); what it got: the link_message and listen events it handled; unused: those it
    // did nothing with (its handler wrote no global variable, changed no state and made no log entry, that is called
    // nothing that acts); ignored: how many of the messages it sent were not used by the script that got them. Counted
    // over the whole run, also across resets, and independent of the log's size.
    struct MessageCounts { qint64 sent = 0, received = 0, unused = 0, ignored = 0; };
    const MessageCounts& messageCounts() const { return m_messages; }
    void countIgnored() { ++m_messages.ignored; }
    // a number no other interpreter of the program has (never 0), so a message can name the script that sent it
    quint64 id() const { return m_id; }

  private:
    // the most the values may use: the limit above, or with Limits::slMemory what is left after the code
    // WP-20: an SLua script has SLua's own limit (Slua::MEMORY_LIMIT, the code counted in it) when Second Life's limit is on
    qint64 memoryCap() const
    {
      if (m_limits.slMemory > 0 && m_slua) return SLUA_MEMORY_LIMIT;
      return m_limits.slMemory > 0 ? m_limits.slMemory - codeBytes() : m_limits.maxMemoryBytes;
    }
    static constexpr qint64 SLUA_MEMORY_LIMIT = 131072;   // the same as Slua::MEMORY_LIMIT (src/scriptlab/lua/sluascript.h)
    friend class SluaHost;
    friend struct SluaBridge;
    bool m_slua = false;
    std::unique_ptr<SluaHost> m_lua;
    // stops the script with the memory message (Second Life's wording when Limits::slMemory is on)
    [[noreturn]] void failMemory(const QString& plain) const;

    struct Var
    {
      QString name;
      Type type;
      Value value;
    };
    typedef std::vector<Var> Scope;
    struct Frame
    {
      std::vector<Scope> scopes;
    };
    struct Event
    {
      QString name;
      std::vector<Value> args;
      QString detectedKey;
      QString detectedName;
      std::vector<Detected> detected{}; // step 9b-7: what a sensor found
      quint64 from = 0;                 // part b: the id() of the script that sent a link_message or listen (0: none)
    };
    struct Listen
    {
      int handle;
      int channel;
      QString name;
      QString id;
      QString message;
      bool active;
    };
    enum class Flow { Normal, Return, Jump, State };
    // thrown to stop the script: limit hit, runtime error or unsupported function
    struct Stop
    {
      QString kind;      // "error", "limit", "unsupported" or "removed" (llRemoveInventory of itself)
      QString message;
      int line;
      int column;
    };
    struct Reset {};     // llResetScript

    const Script& m_script;
    World& m_world;
    Limits m_limits;

    std::vector<Var> m_globals;
    std::vector<Frame> m_frames;
    int m_state = 0;                 // index into m_script.states
    std::deque<Event> m_queue;
    // Anafin HUD test: events that come later from outside (a delayed transaction_result), sorted by time; each is queued
    // when the clock reaches it and the script runs (dropped then when the script does not handle it or has stopped); a reset
    // or a state change does not cancel it
    // Anafin HUD test, gaps 4 and 6: an entry can also be a reply heard later (Hear: channel and text) or the owner's late
    // answer to llRequestPermissions (Permission: mask granted, 0 when denied, and the avatar's key; a reset forgets it)
    enum class Later { Event, Hear, Permission };
    struct LaterEvent
    {
      double at;
      Event event;
      Later what = Later::Event;
      int channel = 0;              // Hear: the channel; Permission: the mask granted
      QString text{};               // Hear: the text; Permission: the avatar's key
    };
    std::vector<LaterEvent> m_later;
    static constexpr int MAX_LATER_EVENTS = 64;
    void queueLater(double at, const Event& event);
    void insertLater(const LaterEvent& later);
    // Anafin HUD test, gap 6: a dataserver reply as the replies option says: at once, later or never (with a log entry)
    void queueDataserver(const QString& id, const QString& data);
    void queueDueLater();
    std::vector<Input> m_inputs;     // sorted by time
    std::vector<Listen> m_listens;
    int m_listensOpened = 0;        // llListen calls of the run
    bool m_listensClosed = false;   // a listener was closed (llListenRemove, a reset or a state change)
    int m_nextListen = 1;
    double m_now = 0.0;
    double m_end = std::numeric_limits<double>::infinity();   // setEnd
    bool pastEnd() const { return m_now > m_end; }
    double m_timeBase = 0.0;         // llGetTime counts from here
    double m_timerInterval = 0.0;
    double m_nextTimer = 0.0;
    // 15 Dec 2026 (sltiming.h): the timer's beat stays m_nextTimer; the event comes m_timerLate seconds after it
    double m_timerLate = 0.0;
    double timerDue() const { return m_nextTimer + m_timerLate; }
    double drawTimerLate();
    SlRandom m_lateRandom{0};
    bool m_lateSeeded = false;
    quint32 m_seedGiven = 12345u;
    double m_holdUntil = 0.0;        // crossRegion: no events run before this time
    double m_scriptKick = 0.0;       // the last start, attach, rez or crossing (OBJECT_SCRIPT_TIME is high after it)
    double m_arrivedAt = -1.0;       // the last region crossing or teleport (changed with CHANGED_REGION or CHANGED_TELEPORT), -1 none
    qint64 m_frameSlice = 0;         // steps per server frame of the event that runs (0: the frames model is off)
    int m_permissions = 0;
    QString m_permissionKey;
    struct TargetEntry { int handle; float pos[3]; float range; };
    std::vector<TargetEntry> m_targets;   // llTarget: this script's position targets
    int m_nextTarget = 1;                 // the handle the next llTarget gives (the first is 1)
    int m_memoryLimit = Limits::SCRIPT_MEMORY_MAX;   // llGetMemoryLimit / llSetMemoryLimit
    MessageCounts m_messages;        // part b: kept across resets
    quint64 m_id = 0;
    bool m_globalWritten = false;    // part b: a global variable was written while an event ran
    // step 19: avatars whose answer to llRequestExperiencePermissions is awaited, and llScriptProfiler: whether memory is being
    // profiled and the most memory the script used since (checked at every statement and at llGetSPMaxMemory)
    static constexpr int MAX_EXPERIENCE_REQUESTS = 64;
    QStringList m_experienceAsked;
    bool m_profiling = false;
    static constexpr double ARRIVAL_PEAK_SECONDS = 15.0;   // llGetSPMaxMemory: the peak after an arrival (measured 17 Dec 2026)
    qint64 m_spPeak = 0;
    int addTarget(const float pos[3], float range);
    struct RotTargetEntry { int handle; float rot[4]; float error; };
    std::vector<RotTargetEntry> m_rotTargets;   // llRotTarget: this script's rotation targets
    int m_nextRotTarget = 1;                    // the handle the next llRotTarget gives (the first is 1)
    int addRotTarget(const float rot[4], float error);
    void removeRotTarget(int handle);
    void removeTarget(int handle);
    int m_controls = 0;              // step 9b-6: the controls llTakeControls took (0 = none)
    bool m_controlsAccept = false;
    bool m_controlsPassOn = false;
    QMap<QString, QString> m_overrides;   // step 9b-8: llSetAnimationOverride, by animation state
    QStringList m_objectAnims;       // steps 13 to 15: llStartObjectAnimation (names, in the order started; llGetObjectAnimationNames)
    QStringList m_playing;           // step 9b-5: animations this script started and has not stopped (llGetAnimationList)
    QString m_detectedKey;
    QString m_detectedName;
    std::vector<Detected> m_detected;   // the detected list of the event being handled (a touch has one)
    // step 9b-7: llSensorRepeat
    bool m_sensorActive = false;
    QString m_sensorName;
    QString m_sensorId;
    int m_sensorType = 0;
    double m_sensorRange = 0.0;
    double m_sensorArc = 0.0;
    double m_sensorRate = 0.0;
    double m_sensorNext = 0.0;
    void sense(const QString& name, const QString& id, int type, double range, double arc);
    bool m_inEvent = false;
    bool m_damageAdjustable = false;   // inside on_damage: llAdjustDamage works
    std::vector<Detected> m_damageInFlight;   // the damage of the on_damage now running, as llAdjustDamage left it
    std::vector<Detected> m_droppedDamage;    // on_damage events taken out of the queue without running (state change, reset, stop)
    QString damageTarget() const;      // whose health a damage to this object hits: the wearer of an attachment, else the object
    // WP-08 task 29: an on_damage is over (it ran, or was dropped): the Sandbox settles the hit, a plain World applies it here
    void finishDamage(const std::vector<Detected>& damage);
    void applyDamage(const std::vector<Detected>& damage);
    void endInterruptedDamage();
    // empties the queue; its on_damage events go to m_droppedDamage, and releaseDroppedDamage settles them (the simulator
    // applies the damage whatever the script does: the wiki, llDamage, on_damage runs "before the damage is applied")
    void clearQueue();
    void releaseDroppedDamage();
    void timerDuringSleep();   // a timer event that fell due during llSleep or a forced delay
    bool m_started = false;
    std::vector<IncomingRequest> m_incoming;   // gap list 2, step 4: requests waiting for llHTTPResponse
    void dropExpiredRequests();
    // steps 17: remote data (XML-RPC). One channel per script, the message IDs of requests that wait for llRemoteDataReply
    // and of the llSendRemoteData messages that wait for an answer
    QString m_remoteChannel;
    QStringList m_remoteReceived;
    QStringList m_remoteSent;
    QMap<QString, QString> m_remoteSentChannel;   // message ID -> the channel llSendRemoteData was given

    qint64 m_steps = 0;
    int m_callDepth = 0;
    int m_evalDepth = 0;
    qint64 m_memory = 0;
    qint64 m_memoryPeak = 0;   // the highest m_memory (and the largest message that arrived on top of it) of the run
    qint64 m_heapTop = 0;      // the highest m_memory since the last reset (or change of state): memory is not given back
    qint64 m_codeBytes = 0;    // estimateCodeSize(m_script), counted once
    void notePeak()
    {
      if (m_memory > m_memoryPeak) m_memoryPeak = m_memory;
      if (m_memory > m_heapTop) m_heapTop = m_memory;
    }
    int m_events = 0;
    quint32 m_random = 12345u;
    int m_keyCounter = 0;
    qint64 m_clockStart = 0;          // WallClock::now() when the real-time budget of the run began
    qint64 m_eventStart = 0;          // WallClock::now() when the event that runs now began
    qint64 m_eventSteps = 0;          // steps of the event that runs now (m_steps counts the whole run)
    qint64 elapsedMs() const { return WallClock::now() - m_eventStart; }
    qint64 runElapsedMs() const { return WallClock::now() - m_clockStart; }
    qint64 m_mostEventSteps = 0;      // most steps one event took (fuzz and tests check the limit with it)
    // work a built-in function did in one go: counts against the run and the event's step limit
    void addSteps(qint64 n) { m_steps += n; m_eventSteps += n; }
    void beginEvent() { m_eventStart = WallClock::now(); m_mostEventSteps = qMax(m_mostEventSteps, m_eventSteps); m_eventSteps = 0; }
    // the limit messages (a limit of the sandbox, not of Second Life)
    QString stepLimitText() const;
    QString eventTimeText() const;
    QString runTimeText() const;

    bool m_stopped = false;
    QString m_stopReason;
    QString m_stopKind;   // WP-08 task 36: the kind of the stop (error, limit, removed, die, ...)
    bool m_running = true;           // llSetScriptState (gap list 2, step 2)
    bool m_away = false;             // WP-09: the object is in an inventory (setAway)
    bool m_dieRequested = false;     // llDie: once the script has stopped, the world deletes the object

    Value m_returnValue;
    QString m_jumpLabel;
    QString m_nextState;
    int m_line = 0;
    int m_column = 0;
    bool m_discardResult = false;

    // running
    void initGlobals();
    void enterState(int index);
    void processQueue();
    void dispatch(const Event& event);
    void changeState(const QString& name);
    bool queueEvent(const Event& event);
    void deliverInput(const Input& input);
    void stopWith(const Stop& stop);
    void resetScript();

    void step(int line, int column);
    [[noreturn]] void fail(const QString& message) const;
    [[noreturn]] void failAt(const QString& kind, const QString& message) const;
    void checkSize(const Value& v) const;

    Flow exec(const Stmt& s);
    Flow execBlock(const Stmt& block);
    Value eval(const Expr& e);
    Value evalInner(const Expr& e);
    Value binary(const QString& op, const Value& l, const Value& r);
    // float sums in double precision until stored, as Second Life's Mono keeps them (see interp.cpp)
    bool wideOperands(const Expr& e) const;
    double wideBinary(const Expr& e);
    double evalWide(const Expr& e);
    Value call(const Expr& e);
    Value callUser(const Function& f, std::vector<Value>& args);
    Value callBuiltin(const QString& name, std::vector<Value>& args);
    Value callBuiltinFamily(const QString& name, std::vector<Value>& args);   // callBuiltin without the forced delay
    // the built-in functions by family, one file each (builtins_<family>.cpp); handled is false when
    // the function is not one of that family's
    Value callBuiltinComm(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    // item 5 of the sandbox gap list: logs a message that Second Life's chat throttle dropped (chatthrottle.h)
    Value chatThrottled(const QString& function, ChatThrottle::Kind kind, QJsonObject entry);
    Value callBuiltinRegion(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinPhysics(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinMedia(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinObject(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinLists(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinStrings(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinMath(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinPrims(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinGap(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);
    Value callBuiltinPathfinding(builtin_detail::Fn fn, const QString& name, std::vector<Value>& a, bool& handled);   // builtins_pathfinding.cpp

    // variables
    Var* find(const QString& name);
    void declare(const QString& name, Type type, const Value& value);
    void assign(Var& var, const Value& value);
    void popScope();
    static Value coerce(const Value& v, Type to);

    // random numbers and keys, the same in every run
    float nextRandom();
    QString nextKey();
};

} // namespace lsl

#endif
