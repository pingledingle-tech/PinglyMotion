/*
 * PinglyMotion Script Lab - SLua scripts: running one in the sandbox (WP-20)
 *
 * An SLua script runs in the same Interpreter as an LSL script, so it gets the
 * same world, clock, event queue, listens, limits and log; only the script's
 * own code is different. SluaHost holds one Lua state of Linden Lab's SLua
 * engine for the script and is what the Interpreter calls instead of its LSL
 * tree:
 *
 *   - the main chunk runs where an LSL script runs state_entry;
 *   - an event goes to the engine's own LLEvents (its _handleEvent), which
 *     builds the evts table of touch, collision and sensor events itself;
 *   - LLTimers is the engine's own; it asks for the script's timer through the
 *     engine's timer callback, and the Interpreter's timer drives it;
 *   - the ll functions the engine has itself (lists, strings, math) are its
 *     own; every other ll function runs as the sandbox runs the LSL function,
 *     with SLua's rules at the edge from Linden Lab's definition files
 *     (positions from 1, booleans, nil for "not found", keys as uuid values).
 *
 * Errors, limits and llResetScript stop the Lua call first and are passed on to
 * the Interpreter after it, so no C++ exception crosses the engine's frames.
 * Only built with the engine (PINGLYMOTION_LUA); without it no SLua Script can
 * exist (Slua::parse refuses) and the host is never made.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef SLUA_HOST_H
#define SLUA_HOST_H

#include <memory>
#include <optional>

#include <QSet>
#include <QString>

struct lua_State;

namespace lsl
{

class Interpreter;
struct SluaProgram;
struct Value;
struct SluaBridge;

class SluaHost
{
public:
  SluaHost(Interpreter& interp, std::shared_ptr<const SluaProgram> program);
  ~SluaHost();
  SluaHost(const SluaHost&) = delete;
  SluaHost& operator=(const SluaHost&) = delete;

  // a fresh Lua state with the script loaded, its main chunk not run yet (start and llResetScript)
  void reset();
  // the script has a handler for this event (state_entry: the main chunk has not run yet)
  bool handles(const QString& event) const;
  // the main chunk has not run yet, so the script cannot have registered its handlers: an event that arrives now is kept
  // until it has run and then goes to the handlers it registered (in Second Life every script of an object has started
  // before events reach it; the sandbox starts them one after another)
  bool waitsForStart() const { return !m_mainDone; }
  // runs the main chunk (for state_entry) or the event's handlers; throws the Interpreter's Stop or Reset after the call
  void dispatch(const QString& name, const std::vector<Value>& args);
  // the script's memory in the engine (its own allocations, after a garbage collection at the end of each event)
  qint64 memoryBytes() const { return m_memory; }

private:
  friend struct SluaBridge;   // the engine's callbacks and the ll functions (sluahost.cpp)
  Interpreter& m_interp;
  std::shared_ptr<const SluaProgram> m_program;
  lua_State* m_L = nullptr;      // the global state
  lua_State* m_thread = nullptr; // the script's thread
  void* m_runtime = nullptr;     // the engine's runtime state for this script (sluahost.cpp)
  QSet<QString> m_events;        // events with a handler in LLEvents
  bool m_mainDone = false;
  qint64 m_memory = 0;
  qint64 m_steps = 0;
  // a stop or reset that happened inside the engine, passed on after the call
  struct Pending;
  std::unique_ptr<Pending> m_pending;

  void close();
  void call(int nargs, const QString& what);
  void measure();
};

} // namespace lsl

#endif
