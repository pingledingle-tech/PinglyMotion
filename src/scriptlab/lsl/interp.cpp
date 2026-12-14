/*
 * PinglyMotion Script Lab - LSL interpreter: running a script
 *
 * Behaviour follows Second Life's LSL (Mono) as described on the Second Life
 * wiki and by OpenSimulator (BSD); written from that description, no code
 * copied. Kept on purpose: the right operand of a binary operator is
 * evaluated first, && and || do not short-circuit, integers wrap around, and
 * division by zero stops the script with a math error.
 *
 * Statements, expressions and calls are in interp_eval.cpp.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>

#include <QElapsedTimer>

#include "builtins.h"
#include "interp.h"
#include "memmodel.h"
#include "../lua/sluahost.h"

namespace lsl
{

namespace
{
  const double MIN_TIMER = 0.01;
  // the shortest time between two timer events: Second Life gave 20 timer events a second for llSetTimerEvent(0.01)
  // (tools/firestorm/lsl_questions_events.lsl, recorded twice by the project owner on 10 Dec 2026)
  const double MIN_TIMER_EVENT = 0.05;
  const double MAX_TIME = 1.0e7;
}

namespace
{
  std::atomic<WallClock::Source> wallClockSource{nullptr};

  qint64 steadyClock()
  {
    static const QElapsedTimer started = []() { QElapsedTimer t; t.start(); return t; }();
    return started.elapsed();
  }
}

qint64 WallClock::now()
{
  const Source source = wallClockSource.load();
  return source ? source() : steadyClock();
}

WallClock::Source WallClock::setSource(Source source)
{
  return wallClockSource.exchange(source);
}

Interpreter::Interpreter(const Script& script, World& world, const Limits& limits)
  : m_script(script), m_world(world), m_limits(limits)
{
  static std::atomic<quint64> lastId{0};
  m_id = ++lastId;
  m_clockStart = WallClock::now();
  m_eventStart = m_clockStart;
  m_codeBytes = estimateCodeSize(script).total();
  if (script.slua)
  {
    m_slua = true;
    m_lua.reset(new SluaHost(*this, script.slua));
    m_memoryLimit = SLUA_MEMORY_LIMIT;
  }
}

Interpreter::~Interpreter() = default;

QString Interpreter::currentState() const
{
  if (m_state < 0 || m_state >= int(m_script.states.size())) return QString();
  return m_script.states[size_t(m_state)].name;
}

int Interpreter::openListens() const
{
  return int(m_listens.size());
}

// ---------------------------------------------------------------- limits and errors

void Interpreter::fail(const QString& message) const
{
  failAt("error", message);
}

void Interpreter::failAt(const QString& kind, const QString& message) const
{
  throw Stop{kind, message, m_line, m_column};
}

void Interpreter::step(int line, int column)
{
  m_line = line;
  m_column = column;
  notePeak();
  if (m_profiling && m_memory > m_spPeak) m_spPeak = m_memory;
  ++m_steps;
  if (++m_eventSteps > m_limits.maxSteps) failAt("limit", stepLimitText());
  if ((m_eventSteps & 1023) == 0)
  {
    if (elapsedMs() > m_limits.maxWallMs) failAt("limit", eventTimeText());
    if (runElapsedMs() > m_limits.maxRunWallMs) failAt("limit", runTimeText());
  }
  if (m_evalDepth > m_limits.maxEvalDepth)
    failAt("limit", "The script nests too deeply while running (deep recursion?) and was stopped.");
}

void Interpreter::checkSize(const Value& v) const
{
  if ((v.type == Type::String || v.type == Type::Key) && v.s.size() > m_limits.maxStringChars)
    failAt("limit", QString("A string grew longer than %1 characters; the script was stopped.").arg(m_limits.maxStringChars));
  if (v.type == Type::List)
  {
    if (int(v.list.size()) > m_limits.maxListLength)
      failAt("limit", QString("A list grew longer than %1 entries; the script was stopped.").arg(m_limits.maxListLength));
    if (v.bytes() > memoryCap())
      failMemory("A list grew larger than the script memory; the script was stopped (Stack-Heap Collision in Second Life).");
  }
}

void Interpreter::failMemory(const QString& plain) const
{
  if (m_limits.slMemory <= 0) failAt("limit", plain);
  failAt("limit", QString("Stack-Heap Collision: with Second Life's memory limit on, the script needs about %1 bytes (an estimated %2 for the code and %3 for the values) and Second Life keeps %4 for a script, so it was stopped as in Second Life. The code size is a rough estimate.")
                    .arg(memoryEstimate()).arg(codeBytes()).arg(m_memory).arg(m_limits.slMemory));
}

void Interpreter::stopWith(const Stop& stop)
{
  m_stopped = true;
  m_stopReason = stop.message;
  m_stopKind = stop.kind;
  QJsonObject entry{{"type", stop.kind}, {"message", stop.message}};
  if (stop.line > 0) { entry["line"] = stop.line; entry["column"] = stop.column; }
  m_world.log(m_now, entry, true);
  clearQueue();
  m_frames.clear();
  releaseDroppedDamage();
  // llDie: the script's own stop entry comes first, then the object goes (and its other scripts stop)
  if (m_dieRequested)
  {
    m_dieRequested = false;
    m_world.die(m_now);
  }
}

void Interpreter::halt(const QString& kind, const QString& message)
{
  if (!m_stopped) stopWith(Stop{kind, message, 0, 0});
}

void Interpreter::setRunning(bool running)
{
  if (m_stopped || running == m_running) return;
  m_running = running;
  if (!running)
  {
    clearQueue();
    releaseDroppedDamage();
    return;
  }
  // running again: the timer and a repeating sensor count their interval from now
  if (m_timerInterval > 0.0) m_nextTimer = m_now + m_timerInterval;
  if (m_sensorActive) m_sensorNext = m_now + m_sensorRate;
}

void Interpreter::resetFromOtherScript()
{
  if (m_stopped || !m_running) return;
  resetScript();
}

void Interpreter::resetFromViewer()
{
  // a script that removed itself or whose object died is gone; the viewer cannot reset it
  if (!m_started || m_stopKind == QLatin1String("removed") || m_stopKind == QLatin1String("die")) return;
  m_stopped = false;
  m_stopReason.clear();
  m_stopKind.clear();
  resetScript();
}

// ---------------------------------------------------------------- variables

Value Interpreter::coerce(const Value& v, Type to)
{
  if (v.type == to || to == Type::Void) return v;
  if (v.type == Type::Integer && to == Type::Float) return Value::number(float(v.i));
  if (v.type == Type::String && to == Type::Key) return Value::key(v.s);
  if (v.type == Type::Key && to == Type::String) return Value::string(v.s);
  return v;
}

Interpreter::Var* Interpreter::find(const QString& name)
{
  if (!m_frames.empty())
  {
    std::vector<Scope>& scopes = m_frames.back().scopes;
    for (auto scope = scopes.rbegin(); scope != scopes.rend(); ++scope)
      for (auto var = scope->rbegin(); var != scope->rend(); ++var)
        if (var->name == name) return &*var;
  }
  for (Var& var : m_globals)
    if (var.name == name) return &var;
  return nullptr;
}

void Interpreter::declare(const QString& name, Type type, const Value& value)
{
  m_memory += value.bytes();
  notePeak();
  if (m_memory > memoryCap())
    failMemory("The script used more memory than allowed and was stopped (Stack-Heap Collision in Second Life).");
  Var var{name, type, value};
  if (m_frames.empty()) m_globals.push_back(var);
  else m_frames.back().scopes.back().push_back(var);
}

void Interpreter::assign(Var& var, const Value& value)
{
  if (!m_globals.empty() && &var >= m_globals.data() && &var < m_globals.data() + m_globals.size()) m_globalWritten = true;
  m_memory += value.bytes() - var.value.bytes();
  notePeak();
  var.value = value;
  if (m_memory > memoryCap())
    failMemory("The script used more memory than allowed and was stopped (Stack-Heap Collision in Second Life).");
}

void Interpreter::popScope()
{
  std::vector<Scope>& scopes = m_frames.back().scopes;
  for (const Var& var : scopes.back()) m_memory -= var.value.bytes();
  scopes.pop_back();
}

// ---------------------------------------------------------------- random and keys

float Interpreter::nextRandom()
{
  m_random = m_random * 1664525u + 1013904223u;
  return float(m_random >> 8) / 16777216.0f;
}

QString Interpreter::nextKey()
{
  ++m_keyCounter;
  return QString("5c11ab00-0000-4000-8000-%1").arg(m_keyCounter, 12, 10, QChar('0'));
}

// ---------------------------------------------------------------- the run

void Interpreter::initGlobals()
{
  m_globals.clear();
  m_frames.clear();
  m_memory = 0;
  m_heapTop = 0;   // a reset gives back all memory the script took
  // WP-20: an SLua script gets a fresh Lua state with its code loaded; its main chunk runs as state_entry
  if (m_lua)
  {
    m_lua->reset();
    return;
  }
  for (const Global& g : m_script.globals)
  {
    Value v = Value::defaultFor(g.type);
    if (g.init) v = coerce(eval(*g.init), g.type);
    declare(g.name, g.type, v);
  }
}

void Interpreter::enterState(int index)
{
  m_state = index;
  if (!m_listens.empty()) m_listensClosed = true;
  m_listens.clear();
  clearQueue();
  m_sensorActive = false;   // a state change removes the sensor
  queueEvent(Event{"state_entry", {}, QString(), QString()});
  releaseDroppedDamage();
}

void Interpreter::start(bool run)
{
  if (m_started) return;
  m_started = true;
  if (m_script.states.empty()) { m_stopped = true; m_stopReason = "The script has no states."; return; }
  try
  {
    initGlobals();
    if (m_limits.slMemory > 0 && memoryEstimate() > m_limits.slMemory) failMemory(QString());
  }
  catch (const Stop& stop)
  {
    stopWith(stop);
    return;
  }
  m_world.log(m_now, QJsonObject{{"type", "state"}, {"name", currentState()}});
  enterState(0);
  // the object was rezzed (or worn): on_rez follows state_entry with the start parameter (step 9b-2)
  queueEvent(Event{"on_rez", {Value::integer(m_world.startParameter())}, QString(), QString()});
  if (run) processQueue();
}

void Interpreter::startLoaded(bool running)
{
  if (m_started) return;
  m_started = true;
  if (m_script.states.empty()) { m_stopped = true; m_stopReason = "The script has no states."; return; }
  try
  {
    initGlobals();
  }
  catch (const Stop& stop)
  {
    stopWith(stop);
    return;
  }
  m_world.log(m_now, QJsonObject{{"type", "state"}, {"name", currentState()}});
  enterState(0);
  // not running: state_entry stays in the queue (nothing runs and new events are dropped) until llSetScriptState
  if (!running) m_running = false;
}

void Interpreter::startRezzed()
{
  if (m_started) return;
  m_started = true;
  if (m_script.states.empty()) { m_stopped = true; m_stopReason = "The script has no states."; return; }
  try
  {
    initGlobals();
    if (m_limits.slMemory > 0 && memoryEstimate() > m_limits.slMemory) failMemory(QString());
  }
  catch (const Stop& stop)
  {
    stopWith(stop);
    return;
  }
  m_world.log(m_now, QJsonObject{{"type", "state"}, {"name", currentState()}});
  m_state = 0;   // the default state, entered long ago: no state_entry
  queueEvent(Event{"on_rez", {Value::integer(m_world.startParameter())}, QString(), QString()});
}

void Interpreter::setAway(bool away, double t)
{
  if (m_away == away) return;
  m_away = away;
  if (away || m_stopped) return;
  // rezzed again: the clock moves to the rez time, a timer or sensor that fell due while away fires once and counts its
  // interval from now (as after a time jump), then on_rez
  skipTo(t);
  queueEvent(Event{"on_rez", {Value::integer(m_world.startParameter())}, QString(), QString()});
}

void Interpreter::copyStateFrom(const Interpreter& o)
{
  m_started = o.m_started;
  m_stopped = o.m_stopped;
  m_stopReason = o.m_stopReason;
  m_stopKind = o.m_stopKind;
  m_running = o.m_running;
  m_away = o.m_away;
  m_globals = o.m_globals;
  m_state = o.m_state;
  m_listens = o.m_listens;
  m_listensOpened = o.m_listensOpened;
  m_listensClosed = o.m_listensClosed;
  m_nextListen = o.m_nextListen;
  m_now = o.m_now;
  m_timeBase = o.m_timeBase;
  m_timerInterval = o.m_timerInterval;
  m_nextTimer = o.m_nextTimer;
  m_permissions = o.m_permissions;
  m_permissionKey = o.m_permissionKey;
  m_targets = o.m_targets;
  m_nextTarget = o.m_nextTarget;
  m_rotTargets = o.m_rotTargets;
  m_nextRotTarget = o.m_nextRotTarget;
  m_memoryLimit = o.m_memoryLimit;
  m_controls = o.m_controls;
  m_controlsAccept = o.m_controlsAccept;
  m_controlsPassOn = o.m_controlsPassOn;
  m_overrides = o.m_overrides;
  m_objectAnims = o.m_objectAnims;
  m_playing = o.m_playing;
  m_sensorActive = o.m_sensorActive;
  m_sensorName = o.m_sensorName;
  m_sensorId = o.m_sensorId;
  m_sensorType = o.m_sensorType;
  m_sensorRange = o.m_sensorRange;
  m_sensorArc = o.m_sensorArc;
  m_sensorRate = o.m_sensorRate;
  m_sensorNext = o.m_sensorNext;
  m_memory = o.m_memory;
  m_memoryPeak = o.m_memoryPeak;
  m_heapTop = o.m_heapTop;
  m_codeBytes = o.m_codeBytes;
  m_keyCounter = o.m_keyCounter;
}

// WP-08 task 39: the whole state of a script that started the same way, for the crawl's world snapshot. Every data member of
// the class is copied except the ones named on the "kept" line (tests/test_snapshot_members.py checks the list, so a new
// member cannot be forgotten). The real-time budget starts again: a run from a snapshot gets the time a fresh run gets.
void Interpreter::restoreFrom(const Interpreter& o)
{
  // kept: m_slua m_lua m_script m_world m_clockStart m_eventStart
  m_limits = o.m_limits;
  m_globals = o.m_globals;
  m_frames = o.m_frames;
  m_state = o.m_state;
  m_queue = o.m_queue;
  m_later = o.m_later;
  m_inputs = o.m_inputs;
  m_listens = o.m_listens;
  m_listensOpened = o.m_listensOpened;
  m_listensClosed = o.m_listensClosed;
  m_nextListen = o.m_nextListen;
  m_now = o.m_now;
  m_end = o.m_end;
  m_timeBase = o.m_timeBase;
  m_timerInterval = o.m_timerInterval;
  m_nextTimer = o.m_nextTimer;
  m_permissions = o.m_permissions;
  m_permissionKey = o.m_permissionKey;
  m_targets = o.m_targets;
  m_nextTarget = o.m_nextTarget;
  m_memoryLimit = o.m_memoryLimit;
  m_messages = o.m_messages;
  m_id = o.m_id;
  m_globalWritten = o.m_globalWritten;
  m_experienceAsked = o.m_experienceAsked;
  m_profiling = o.m_profiling;
  m_spPeak = o.m_spPeak;
  m_rotTargets = o.m_rotTargets;
  m_nextRotTarget = o.m_nextRotTarget;
  m_controls = o.m_controls;
  m_controlsAccept = o.m_controlsAccept;
  m_controlsPassOn = o.m_controlsPassOn;
  m_overrides = o.m_overrides;
  m_objectAnims = o.m_objectAnims;
  m_playing = o.m_playing;
  m_detectedKey = o.m_detectedKey;
  m_detectedName = o.m_detectedName;
  m_detected = o.m_detected;
  m_sensorActive = o.m_sensorActive;
  m_sensorName = o.m_sensorName;
  m_sensorId = o.m_sensorId;
  m_sensorType = o.m_sensorType;
  m_sensorRange = o.m_sensorRange;
  m_sensorArc = o.m_sensorArc;
  m_sensorRate = o.m_sensorRate;
  m_sensorNext = o.m_sensorNext;
  m_inEvent = o.m_inEvent;
  m_damageAdjustable = o.m_damageAdjustable;
  m_damageInFlight = o.m_damageInFlight;
  m_droppedDamage = o.m_droppedDamage;
  m_started = o.m_started;
  m_incoming = o.m_incoming;
  m_remoteChannel = o.m_remoteChannel;
  m_remoteReceived = o.m_remoteReceived;
  m_remoteSent = o.m_remoteSent;
  m_remoteSentChannel = o.m_remoteSentChannel;
  m_steps = o.m_steps;
  m_callDepth = o.m_callDepth;
  m_evalDepth = o.m_evalDepth;
  m_memory = o.m_memory;
  m_memoryPeak = o.m_memoryPeak;
  m_heapTop = o.m_heapTop;
  m_codeBytes = o.m_codeBytes;
  m_events = o.m_events;
  m_random = o.m_random;
  m_keyCounter = o.m_keyCounter;
  m_eventSteps = o.m_eventSteps;
  m_mostEventSteps = o.m_mostEventSteps;
  m_stopped = o.m_stopped;
  m_stopReason = o.m_stopReason;
  m_stopKind = o.m_stopKind;
  m_running = o.m_running;
  m_away = o.m_away;
  m_dieRequested = o.m_dieRequested;
  m_returnValue = o.m_returnValue;
  m_jumpLabel = o.m_jumpLabel;
  m_nextState = o.m_nextState;
  m_line = o.m_line;
  m_column = o.m_column;
  m_discardResult = o.m_discardResult;
  m_clockStart = WallClock::now();
  m_eventStart = m_clockStart;
}

void Interpreter::resetScript()
{
  m_world.scriptReset();
  // a reset frees the script's URLs and forgets the requests waiting for an answer (gap list 2, step 4)
  const int released = m_world.releaseAllUrls();
  m_incoming.clear();
  m_remoteChannel.clear();
  m_remoteReceived.clear();
  m_remoteSent.clear();
  m_remoteSentChannel.clear();
  QJsonObject entry{{"type", "reset"}};
  if (released > 0) entry["urls_released"] = released;
  m_world.log(m_now, entry);
  m_frames.clear();
  m_callDepth = 0;
  if (!m_listens.empty()) m_listensClosed = true;
  m_listens.clear();
  clearQueue();
  m_timerInterval = 0.0;
  m_permissions = 0;
  m_permissionKey.clear();
  // a permission dialog still waiting for its answer belongs to the script before the reset (Anafin HUD test, gap 4)
  m_later.erase(std::remove_if(m_later.begin(), m_later.end(), [](const LaterEvent& l) { return l.what == Later::Permission; }), m_later.end());
  m_playing.clear();
  m_overrides.clear();
  m_sensorActive = false;
  m_controls = 0;
  m_controlsAccept = m_controlsPassOn = false;
  m_targets.clear();
  m_rotTargets.clear();
  m_memoryLimit = m_slua ? SLUA_MEMORY_LIMIT : Limits::SCRIPT_MEMORY_MAX;
  m_experienceAsked.clear();   // the wiki: pending requests are lost on a reset, and the profiler goes back to PROFILE_NONE
  m_profiling = false;
  m_spPeak = 0;
  m_timeBase = m_now;
  m_inEvent = false;
  try
  {
    initGlobals();
  }
  catch (const Stop& stop)
  {
    stopWith(stop);
    return;
  }
  m_world.log(m_now, QJsonObject{{"type", "state"}, {"name", "default"}});
  enterState(0);
}

bool Interpreter::queueEvent(const Event& event)
{
  if (m_stopped || !m_running || m_away || m_state < 0 || m_state >= int(m_script.states.size())) return false;
  const State& state = m_script.states[size_t(m_state)];
  bool handled = false;
  if (m_lua) handled = m_lua->handles(event.name) || m_lua->waitsForStart();
  else
    for (const EventHandler& h : state.events) if (h.name == event.name) handled = true;
  if (!handled) return false;
  if (event.name == "timer")
    for (const Event& e : m_queue) if (e.name == "timer") return false;
  if (int(m_queue.size()) >= m_limits.maxQueue)
  {
    m_world.log(m_now, QJsonObject{{"type", "event_dropped"}, {"name", event.name},
                                   {"message", QString("More than %1 events were waiting; this one was dropped, as in Second Life.").arg(m_limits.maxQueue)}});
    return false;
  }
  m_queue.push_back(event);
  return true;
}

void Interpreter::clearQueue()
{
  for (const Event& e : m_queue)
    if (e.name == QLatin1String("on_damage")) m_droppedDamage.insert(m_droppedDamage.end(), e.detected.begin(), e.detected.end());
  m_queue.clear();
}

void Interpreter::releaseDroppedDamage()
{
  while (!m_droppedDamage.empty())
  {
    std::vector<Detected> dropped;
    dropped.swap(m_droppedDamage);
    for (const Detected& d : dropped) finishDamage({d});
  }
}

void Interpreter::processQueue()
{
  while (!m_queue.empty() && !m_stopped && m_running && !m_away && !pastEnd())
  {
    const Event event = m_queue.front();
    m_queue.pop_front();
    try
    {
      dispatch(event);
    }
    catch (const Stop& stop)
    {
      endInterruptedDamage();
      stopWith(stop);
    }
    catch (const Reset&)
    {
      endInterruptedDamage();
      resetScript();
    }
  }
}

void Interpreter::dispatch(const Event& event)
{
  const State& state = m_script.states[size_t(m_state)];
  const EventHandler* handler = nullptr;
  for (const EventHandler& h : state.events) if (h.name == event.name) handler = &h;
  if (!handler && !(m_lua && m_lua->handles(event.name))) return;

  if (++m_events > m_limits.maxEvents)
    failAt("limit", QString("The script handled more than %1 events and was stopped (a limit of the sandbox, not of Second Life).").arg(m_limits.maxEvents));
  if (runElapsedMs() > m_limits.maxRunWallMs) failAt("limit", runTimeText());
  beginEvent();
  // Second Life: a link message or a linkset_data value that does not fit in the receiving script's
  // free memory crashes that script with a Stack-Heap Collision (step 9a)
  if (event.name == "link_message" || event.name == "linkset_data")
  {
    qint64 incoming = 0;
    for (const Value& v : event.args) incoming += v.bytes();
    if (m_memory + incoming > m_memoryPeak) m_memoryPeak = m_memory + incoming;   // the message was in memory when it arrived
    if (m_memory + incoming > m_heapTop) m_heapTop = m_memory + incoming;
    if (m_memory + incoming > memoryCap())
    {
      m_line = handler ? handler->line : 0;
      m_column = handler ? handler->column : 0;
      failAt("error", QString("Stack-Heap Collision: the %1 event brought %2 bytes, more than the script's free memory (%3 of %4 bytes used), so the script crashed, as in Second Life.")
                        .arg(event.name).arg(incoming).arg(m_memory).arg(memoryCap()));
    }
  }

  // WP-20: an SLua script's main chunk (where an LSL script has state_entry) is not an event of its own in the log
  if (!m_world.logFull() && !(m_lua && event.name == "state_entry"))
  {
    QJsonObject entry{{"type", "event"}, {"name", event.name}};
    if (!event.args.empty())
    {
      QJsonArray args;
      for (const Value& v : event.args) args.append(World::clip(toLslString(v)));
      entry["args"] = args;
    }
    m_world.log(m_now, entry);
  }

  m_frames.push_back(Frame());
  m_frames.back().scopes.emplace_back();
  if (handler)
    for (size_t i = 0; i < handler->params.size() && i < event.args.size(); ++i)
      declare(handler->params[i].name, handler->params[i].type, coerce(event.args[i], handler->params[i].type));
  m_detectedKey = event.detectedKey;
  m_detectedName = event.detectedName;
  m_detected = event.detected;
  if (m_detected.empty() && !event.detectedKey.isEmpty())
  {
    Detected d;   // an event with only a detected key (touch() fills in the toucher's place itself)
    d.key = d.owner = event.detectedKey;
    d.name = event.detectedName;
    m_detected.push_back(d);
  }
  // part b (the weight view): a message this script got, and whether its handler did anything with it
  const bool message = event.name == "link_message" || event.name == "listen";
  if (message) ++m_messages.received;
  const qint64 actionsBefore = m_world.actions();
  m_globalWritten = false;
  m_inEvent = true;
  m_damageAdjustable = event.name == "on_damage";
  if (m_damageAdjustable) m_damageInFlight = event.detected;
  Flow flow = Flow::Normal;
  if (m_lua)
  {
    // WP-20: the SLua engine runs the main chunk or the event's handlers; a stop or reset comes out after the Lua call, so the
    // event's own bookkeeping is undone as for an LSL script that stops
    m_globalWritten = true;   // what a Lua handler changes is not counted, so a message is never called unused
    try
    {
      m_lua->dispatch(event.name, event.args);
    }
    catch (...)
    {
      m_inEvent = false;
      endInterruptedDamage();   // WP-08 task 29: a stop or reset in on_damage still applies the damage
      m_detectedKey.clear();
      m_detectedName.clear();
      m_detected.clear();
      throw;
    }
  }
  else flow = execBlock(*handler->body);
  m_inEvent = false;
  if (m_damageAdjustable)
  {
    m_damageAdjustable = false;
    std::vector<Detected> done;
    done.swap(m_damageInFlight);
    finishDamage(done);
  }
  if (message && flow != Flow::State && !m_globalWritten && m_world.actions() == actionsBefore)
  {
    ++m_messages.unused;
    if (event.from != 0) m_world.messageIgnored(event.from);
  }
  m_detectedKey.clear();
  m_detectedName.clear();
  m_detected.clear();
  while (!m_frames.back().scopes.empty()) popScope();
  m_frames.pop_back();

  if (flow == Flow::State && event.name != "state_exit") changeState(m_nextState);
}

void Interpreter::changeState(const QString& name)
{
  int target = -1;
  for (size_t i = 0; i < m_script.states.size(); ++i)
    if (m_script.states[i].name == name) target = int(i);
  if (target < 0) fail("There is no state named " + name + ".");
  if (target == m_state) return;   // "state x;" while in x does nothing
  dispatch(Event{"state_exit", {}, QString(), QString()});
  m_world.log(m_now, QJsonObject{{"type", "state"}, {"name", name}});
  if (CodeModel::STATE_CHANGE_FREES) m_heapTop = m_memory;
  enterState(target);
}

void Interpreter::addInput(const Input& input)
{
  Input in = input;
  if (!std::isfinite(in.at) || in.at < 0.0) in.at = 0.0;
  auto it = m_inputs.begin();
  while (it != m_inputs.end() && it->at <= in.at) ++it;
  m_inputs.insert(it, in);
}

void Interpreter::hear(int channel, const QString& name, const QString& id, const QString& text)
{
  Input in;
  in.at = m_now;
  in.channel = channel;
  in.name = name;
  in.id = id;
  in.text = text;
  in.viewer = true;
  deliverInput(in);
}

void Interpreter::deliverInput(const Input& input)
{
  const QString name = input.name.isEmpty() ? m_world.ownerName() : input.name;
  const QString id = input.id.isEmpty() ? m_world.ownerKey() : input.id;
  if (input.type == "touch")
  {
    m_world.log(m_now, QJsonObject{{"type", "input"}, {"input", "touch"}, {"name", name}});
    // a click: touch_start, touch and touch_end at once (holding a touch is a Sandbox input)
    touch(id, name, 0, TouchPhase::Start);
    touch(id, name, 0, TouchPhase::Held);
    touch(id, name, 0, TouchPhase::End);
    return;
  }
  const QString text = World::clip(input.text);
  QJsonObject entry{{"type", "input"}, {"input", "chat"}, {"channel", input.channel}, {"name", name}, {"text", text}};
  // OpenCollar test round 2, gap 4: a viewer answer is not a test input (compare took it as the end of the start-up)
  if (input.viewer) entry["from"] = "viewer";
  m_world.log(m_now, entry);
  receive(input.channel, name, id, text);
}

void Interpreter::receive(int channel, const QString& name, const QString& id, const QString& text, quint64 from)
{
  if (m_stopped) return;
  const QString clipped = World::clip(text);
  // a copy: queueing never changes the listens, but keep the loop independent of them
  const std::vector<Listen> listens = m_listens;
  for (const Listen& l : listens)
  {
    if (!l.active || l.channel != channel) continue;
    if (!l.name.isEmpty() && l.name != name) continue;
    if (!l.id.isEmpty() && l.id != "00000000-0000-0000-0000-000000000000" && l.id != id) continue;
    if (!l.message.isEmpty() && l.message != clipped) continue;
    queueEvent(Event{"listen", {Value::integer(channel), Value::string(name), Value::key(id), Value::string(clipped)}, QString(), QString(), {}, from});
  }
}

void Interpreter::touch(const QString& id, const QString& name, int link, TouchPhase phase)
{
  touch(std::vector<std::pair<QString, QString>>{{id, name}}, link, phase);
}

void Interpreter::touch(const std::vector<std::pair<QString, QString>>& touchers, int link, TouchPhase phase, const TouchHit& hit)
{
  if (touchers.empty()) return;
  std::vector<Detected> list;   // the touchers and the prim touched
  for (const auto& who : touchers)
  {
    Detected d;
    d.key = d.owner = who.first;
    d.name = who.second;
    d.link = link;
    d.touch = true;
    d.hit = hit;   // every avatar of one touch event hit the same place (the input names one)
    // issue 649: llDetectedPos, llDetectedRot and llDetectedVel are the touching avatar's, as in Second Life (the
    // owner stands at <128, 128, 20>; an avatar of the "avatars" list has its own values); anyone else stays at zero
    ObjectDetails details;
    if (m_world.details(who.first, details) && details.avatar)
    {
      for (int k = 0; k < 3; ++k) { d.position[k] = details.position[k]; d.velocity[k] = details.velocity[k]; }
      for (int k = 0; k < 4; ++k) d.rotation[k] = details.rotation[k];
    }
    list.push_back(d);
  }
  // num_detected is the number of avatars that touch in this event (1 unless the input names more)
  const QString& id = touchers[0].first;
  const QString& name = touchers[0].second;
  const std::vector<Value> args{Value::integer(int(touchers.size()))};
  switch (phase)
  {
    case TouchPhase::Start: queueEvent(Event{"touch_start", args, id, name, list}); break;
    case TouchPhase::Held: queueEvent(Event{"touch", args, id, name, list}); break;
    case TouchPhase::End: queueEvent(Event{"touch_end", args, id, name, list}); break;
  }
}

void Interpreter::attachEvent(const QString& id)
{
  queueEvent(Event{"attach", {Value::key(id)}, QString(), QString()});
}

void Interpreter::objectRezEvent(const QString& id)
{
  queueEvent(Event{"object_rez", {Value::key(id)}, QString(), QString()});
}

void Interpreter::linkMessage(int sender, int num, const QString& str, const QString& id, quint64 from)
{
  queueEvent(Event{"link_message", {Value::integer(sender), Value::integer(num), Value::string(str), Value::key(id)}, QString(), QString(), {}, from});
}

void Interpreter::httpResponseEvent(const QString& id, int status, int truncatedAt, const QString& body, double at)
{
  const int HTTP_BODY_TRUNCATED = 0;
  std::vector<Value> metadata;
  if (truncatedAt >= 0) metadata = {Value::integer(HTTP_BODY_TRUNCATED), Value::integer(truncatedAt)};
  const Event event{"http_response", {Value::key(id), Value::integer(status), Value::makeList(metadata), Value::string(body)}, QString(), QString()};
  if (at > m_now) queueLater(at, event);
  else queueEvent(event);
}

void Interpreter::dropExpiredRequests()
{
  m_incoming.erase(std::remove_if(m_incoming.begin(), m_incoming.end(),
                                  [this](const IncomingRequest& r) { return m_now - r.at > HTTP_HEADER_TIMEOUT; }),
                   m_incoming.end());
}

bool Interpreter::httpRequestEvent(const IncomingRequest& request)
{
  dropExpiredRequests();
  int waiting = 0;
  for (const IncomingRequest& r : m_incoming)
    if (m_now - r.at <= HTTP_RESPONSE_TIMEOUT) ++waiting;
  if (waiting >= MAX_PENDING_HTTP) return false;
  m_incoming.push_back(request);
  queueEvent(Event{"http_request", {Value::key(request.id), Value::string(request.method), Value::string(request.body)}, QString(), QString()});
  return true;
}

bool Interpreter::remoteDataRequest(const QString& channel, const QString& message, const QString& sender, int idata, const QString& sdata)
{
  if (m_remoteChannel.isEmpty() || (!channel.isEmpty() && channel != m_remoteChannel)) return false;
  m_remoteReceived.append(message);
  while (m_remoteReceived.size() > MAX_REMOTE_MESSAGES) m_remoteReceived.removeFirst();
  queueEvent(Event{"remote_data", {Value::integer(2), Value::key(m_remoteChannel), Value::key(message), Value::string(sender),
                                   Value::integer(idata), Value::string(sdata)}, QString(), QString()});
  return true;
}

bool Interpreter::remoteDataReply(const QString& message, const QString& sender, int idata, const QString& sdata)
{
  if (!m_remoteSent.contains(message)) return false;
  m_remoteSent.removeAll(message);
  const QString channel = m_remoteSentChannel.take(message);
  queueEvent(Event{"remote_data", {Value::integer(3), Value::key(channel), Value::key(message), Value::string(sender),
                                   Value::integer(idata), Value::string(sdata)}, QString(), QString()});
  return true;
}

void Interpreter::moneyEvent(const QString& id, int amount)
{
  queueEvent(Event{"money", {Value::key(id), Value::integer(amount)}, QString(), QString()});
}

void Interpreter::collisionEvent(const QString& id, const QString& name, int link, const QString& eventName, const float* velocity)
{
  Detected d;   // the other object or avatar in the collision (its position is not simulated); one at a time
  d.key = d.owner = id;
  d.name = name;
  d.link = link;
  if (velocity)
    for (int k = 0; k < 3; ++k) d.velocity[k] = velocity[k];
  queueEvent(Event{eventName, {Value::integer(1)}, id, name, {d}});
}

void Interpreter::landCollisionEvent(const QString& eventName, const float pos[3])
{
  queueEvent(Event{eventName, {Value::vector(pos[0], pos[1], pos[2])}, QString(), QString()});
}

void Interpreter::movingEvent(bool end)
{
  queueEvent(Event{end ? "moving_end" : "moving_start", {}, QString(), QString()});
}

void Interpreter::atTargetEvent(int tnum, const float targetpos[3], const float ourpos[3])
{
  queueEvent(Event{"at_target", {Value::integer(tnum), Value::vector(targetpos[0], targetpos[1], targetpos[2]),
                                  Value::vector(ourpos[0], ourpos[1], ourpos[2])}, QString(), QString()});
}

void Interpreter::notAtTargetEvent()
{
  queueEvent(Event{"not_at_target", {}, QString(), QString()});
}

void Interpreter::pathUpdateEvent(int type)
{
  queueEvent(Event{"path_update", {Value::integer(type), Value::makeList({})}, QString(), QString()});
}

int Interpreter::addTarget(const float pos[3], float range)
{
  static const size_t MAX_TARGETS = 64;
  if (m_targets.size() >= MAX_TARGETS) m_targets.erase(m_targets.begin());   // the oldest goes, so a loop cannot grow it
  TargetEntry t;
  t.handle = m_nextTarget++;
  for (int i = 0; i < 3; ++i) t.pos[i] = pos[i];
  t.range = range;
  m_targets.push_back(t);
  return t.handle;
}

void Interpreter::removeTarget(int handle)
{
  for (size_t i = 0; i < m_targets.size(); ++i)
    if (m_targets[i].handle == handle) { m_targets.erase(m_targets.begin() + long(i)); return; }
}

void Interpreter::checkTargets(const float ourpos[3])
{
  if (m_targets.empty() || stopped() || !running()) return;
  bool reached = false;
  const std::vector<TargetEntry> targets = m_targets;
  for (const TargetEntry& t : targets)
  {
    const double dx = double(ourpos[0]) - t.pos[0], dy = double(ourpos[1]) - t.pos[1], dz = double(ourpos[2]) - t.pos[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) > double(t.range)) continue;
    reached = true;
    atTargetEvent(t.handle, t.pos, ourpos);
  }
  if (!reached) notAtTargetEvent();
}

static float rotationAngle(const float a[4], const float b[4])
{
  // the angle between two rotations: 2 * acos(|a . b|) for unit quaternions (a rotation without length is made a unit first)
  const double la = std::sqrt(double(a[0]) * a[0] + double(a[1]) * a[1] + double(a[2]) * a[2] + double(a[3]) * a[3]);
  const double lb = std::sqrt(double(b[0]) * b[0] + double(b[1]) * b[1] + double(b[2]) * b[2] + double(b[3]) * b[3]);
  if (!(la > 0.0) || !(lb > 0.0)) return 0.0f;
  double dot = 0.0;
  for (int i = 0; i < 4; ++i) dot += double(a[i]) * b[i];
  dot = std::fabs(dot) / (la * lb);
  if (dot > 1.0) dot = 1.0;
  return float(2.0 * std::acos(dot));
}

int Interpreter::addRotTarget(const float rot[4], float error)
{
  static const size_t MAX_TARGETS = 64;
  if (m_rotTargets.size() >= MAX_TARGETS) m_rotTargets.erase(m_rotTargets.begin());   // the oldest goes, so a loop cannot grow it
  RotTargetEntry t;
  t.handle = m_nextRotTarget++;
  for (int i = 0; i < 4; ++i) t.rot[i] = rot[i];
  t.error = error;
  m_rotTargets.push_back(t);
  return t.handle;
}

void Interpreter::removeRotTarget(int handle)
{
  for (size_t i = 0; i < m_rotTargets.size(); ++i)
    if (m_rotTargets[i].handle == handle) { m_rotTargets.erase(m_rotTargets.begin() + long(i)); return; }
}

void Interpreter::checkRotTargets(const float ourrot[4])
{
  if (m_rotTargets.empty() || stopped() || !running()) return;
  bool reached = false;
  const std::vector<RotTargetEntry> targets = m_rotTargets;
  for (const RotTargetEntry& t : targets)
  {
    if (rotationAngle(ourrot, t.rot) > t.error) continue;
    reached = true;
    queueEvent(Event{"at_rot_target", {Value::integer(t.handle), Value::rotation(t.rot[0], t.rot[1], t.rot[2], t.rot[3]),
                                       Value::rotation(ourrot[0], ourrot[1], ourrot[2], ourrot[3])}, QString(), QString()});
  }
  if (!reached) queueEvent(Event{"not_at_rot_target", {}, QString(), QString()});
}

void Interpreter::linksetDataEvent(int action, const QString& name, const QString& value)
{
  queueEvent(Event{"linkset_data", {Value::integer(action), Value::string(name), Value::string(value)}, QString(), QString()});
}

void Interpreter::changedEvent(int flags)
{
  queueEvent(Event{"changed", {Value::integer(flags)}, QString(), QString()});
}

bool Interpreter::experienceAnswer(const QString& agent, int reason)
{
  if (!m_experienceAsked.removeOne(agent)) return false;
  if (reason == 0) queueEvent(Event{"experience_permissions", {Value::key(agent)}, QString(), QString()});
  else queueEvent(Event{"experience_permissions_denied", {Value::key(agent), Value::integer(reason)}, QString(), QString()});
  return true;
}

void Interpreter::controlEvent(const QString& id, int levels, int edges)
{
  if (m_controls == 0 || !(m_permissions & 0x4) || m_permissionKey.isEmpty() || id != m_permissionKey) return;
  const int l = levels & m_controls, e = edges & m_controls;
  if (l == 0 && e == 0) return;
  queueEvent(Event{"control", {Value::key(id), Value::integer(l), Value::integer(e)}, QString(), QString()});
}

bool Interpreter::handles(const QString& event) const
{
  if (m_stopped || !m_running || m_away || m_state < 0 || m_state >= int(m_script.states.size())) return false;
  if (m_lua) return m_lua->handles(event);
  for (const EventHandler& h : m_script.states[size_t(m_state)].events)
    if (h.name == event) return true;
  return false;
}

double Interpreter::nextWake() const
{
  if (m_stopped || !m_running || m_away) return std::numeric_limits<double>::infinity();
  double next = m_timerInterval > 0.0 ? m_nextTimer : std::numeric_limits<double>::infinity();
  if (m_sensorActive) next = qMin(next, m_sensorNext);
  if (!m_later.empty()) next = qMin(next, m_later.front().at);
  return next;
}

void Interpreter::queueLater(double at, const Event& event)
{
  LaterEvent later{at, event};
  insertLater(later);
}

void Interpreter::insertLater(const LaterEvent& later)
{
  if (int(m_later.size()) >= MAX_LATER_EVENTS)
  {
    const QString name = later.what == Later::Hear ? QString("listen") : (later.what == Later::Permission ? QString("run_time_permissions") : later.event.name);
    m_world.log(m_now, QJsonObject{{"type", "event_dropped"}, {"name", name},
                                   {"message", QString("More than %1 delayed events were waiting; this one was dropped.").arg(MAX_LATER_EVENTS)}});
    return;
  }
  auto it = m_later.begin();
  while (it != m_later.end() && it->at <= later.at) ++it;
  m_later.insert(it, later);
}

void Interpreter::hearLater(double at, int channel, const QString& text)
{
  LaterEvent later{at, Event()};
  later.what = Later::Hear;
  later.channel = channel;
  later.text = text;
  insertLater(later);
}

void Interpreter::queueDataserver(const QString& id, const QString& data)
{
  const AnswerPlan plan = m_world.nextAnswer(AnswerKind::Dataserver);
  const Event event{"dataserver", {Value::key(id), Value::string(data)}, QString(), QString()};
  if (plan.result == "none")
  {
    if (!m_world.logFull())
      m_world.log(m_now, QJsonObject{{"type", "reply_lost"}, {"kind", "dataserver"}, {"query", id},
                                     {"note", "Simulated: this dataserver reply never comes (the replies option)."}});
    return;
  }
  if (plan.delay > 0.0)
  {
    if (!m_world.logFull())
      m_world.log(m_now, QJsonObject{{"type", "reply_delayed"}, {"kind", "dataserver"}, {"query", id}, {"delay", plan.delay},
                                     {"note", "Simulated: this dataserver reply comes later (the replies option)."}});
    queueLater(m_now + plan.delay, event);
    return;
  }
  queueEvent(event);
}

void Interpreter::queueDueLater()
{
  while (!m_later.empty() && m_later.front().at <= m_now)
  {
    const LaterEvent later = m_later.front();
    m_later.erase(m_later.begin());
    if (later.what == Later::Hear) hear(later.channel, QString(), QString(), later.text);
    else if (later.what == Later::Permission)
    {
      // the owner answers now: the permissions change at this moment, and run_time_permissions comes
      m_permissions = later.channel;
      m_permissionKey = later.text;
      queueEvent(Event{"run_time_permissions", {Value::integer(later.channel)}, QString(), QString()});
    }
    else queueEvent(later.event);
  }
}

void Interpreter::syncTo(double t)
{
  if (std::isfinite(t)) m_now = qMax(m_now, qBound(0.0, t, MAX_TIME));
}

void Interpreter::advanceTo(double t)
{
  if (m_stopped || m_away) return;
  syncTo(t);
  if (!m_running) return;
  queueDueLater();
  if (m_timerInterval > 0.0 && m_nextTimer <= m_now)
  {
    m_nextTimer = qMax(m_nextTimer + m_timerInterval, m_now + MIN_TIMER_EVENT);
    queueEvent(Event{"timer", {}, QString(), QString()});
  }
  if (m_sensorActive && m_sensorNext <= m_now)
  {
    m_sensorNext = qMax(m_sensorNext + m_sensorRate, m_now + MIN_TIMER);
    sense(m_sensorName, m_sensorId, m_sensorType, m_sensorRange, m_sensorArc);
  }
}

void Interpreter::timerDuringSleep()
{
  // Second Life queues a timer event that falls due while the script sleeps (llSleep or a forced delay), so it comes
  // before the events the script raises after the sleep; recorded on 10 Dec 2026 (state_keeps_timer)
  if (!m_running || m_stopped || m_away || !(m_timerInterval > 0.0) || m_nextTimer > m_now) return;
  m_nextTimer = qMax(m_nextTimer + m_timerInterval, m_now + MIN_TIMER_EVENT);
  queueEvent(Event{"timer", {}, QString(), QString()});
}

void Interpreter::skipTo(double t)
{
  if (m_stopped || m_away) return;
  syncTo(t);
  if (!m_running) return;
  queueDueLater();
  if (m_timerInterval > 0.0 && m_nextTimer <= m_now)
  {
    m_nextTimer = m_now + m_timerInterval;
    queueEvent(Event{"timer", {}, QString(), QString()});
  }
  if (m_sensorActive && m_sensorNext <= m_now)
  {
    m_sensorNext = m_now + m_sensorRate;
    sense(m_sensorName, m_sensorId, m_sensorType, m_sensorRange, m_sensorArc);
  }
}

void Interpreter::sense(const QString& name, const QString& id, int type, double range, double arc)
{
  const std::vector<Detected> found = m_world.sense(name, id, type, range, arc);
  if (!m_world.logFull())
  {
    QJsonArray names;
    for (const Detected& d : found) names.append(World::clip(d.name));
    m_world.log(m_now, QJsonObject{{"type", "sensor"}, {"found", int(found.size())}, {"names", names}});
  }
  if (found.empty()) queueEvent(Event{"no_sensor", {}, QString(), QString()});
  else queueEvent(Event{"sensor", {Value::integer(qint32(found.size()))}, QString(), QString(), found});
}

bool Interpreter::checkRealTime()
{
  if (!m_stopped && runElapsedMs() > m_limits.maxRunWallMs) stopWith(Stop{"limit", runTimeText(), 0, 0});
  return m_stopped;
}

QString Interpreter::stepLimitText() const
{
  return QString("One event of the script ran more than %1 steps and was stopped (an endless loop? A limit of the sandbox, not of Second Life).").arg(m_limits.maxSteps);
}

QString Interpreter::eventTimeText() const
{
  return QString("One event of the script ran longer than %1 ms of real time and was stopped (a limit of the sandbox, not of Second Life).").arg(m_limits.maxWallMs);
}

QString Interpreter::runTimeText() const
{
  return QString("The run took longer than %1 ms of real time, so the sandbox stopped the script (a limit of the sandbox, not of Second Life).").arg(m_limits.maxRunWallMs);
}

void Interpreter::newBudget()
{
  m_clockStart = WallClock::now();
  beginEvent();
  m_steps = 0;
  m_events = 0;
}

void Interpreter::runUntil(double seconds)
{
  const double end = std::isfinite(seconds) ? qBound(0.0, seconds, MAX_TIME) : 0.0;
  m_end = end;
  if (!m_started) start();
  while (!m_stopped)
  {
    processQueue();
    if (m_stopped) break;
    if (runElapsedMs() > m_limits.maxRunWallMs)
    {
      stopWith(Stop{"limit", runTimeText(), 0, 0});
      break;
    }
    double next = nextWake();   // a script that is not running waits for no timer or sensor
    if (!m_inputs.empty()) next = qMin(next, m_inputs.front().at);
    if (!(next <= end))
    {
      m_now = qMax(m_now, end);
      break;
    }
    m_now = qMax(m_now, next);
    if (m_running) queueDueLater();
    if (m_running && m_timerInterval > 0.0 && m_nextTimer <= m_now)
    {
      m_nextTimer = qMax(m_nextTimer + m_timerInterval, m_now + MIN_TIMER_EVENT);
      queueEvent(Event{"timer", {}, QString(), QString()});
    }
    if (m_running && m_sensorActive && m_sensorNext <= m_now)
    {
      m_sensorNext = qMax(m_sensorNext + m_sensorRate, m_now + MIN_TIMER);
      sense(m_sensorName, m_sensorId, m_sensorType, m_sensorRange, m_sensorArc);
    }
    while (!m_inputs.empty() && m_inputs.front().at <= m_now)
    {
      const Input in = m_inputs.front();
      m_inputs.erase(m_inputs.begin());
      deliverInput(in);
    }
  }
}

} // namespace lsl
