/*
 * PinglyMotion Script Lab - SLua scripts: running one in the sandbox (WP-20)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "sluahost.h"

#include <cmath>
#include <cstring>

#include <QJsonObject>

#include "sluascript.h"
#include "../lsl/builtins.h"
#include "../lsl/interp.h"
#include "../lsl/sluadata.h"

#ifdef PINGLYMOTION_HAVE_SLUA
#include "lua.h"
#include "lualib.h"
#include "llsl.h"
#endif

namespace lsl
{

// a stop of the Interpreter (its Stop), or llResetScript
struct SluaHost::Pending
{
  bool reset = false;
  QString kind;
  QString message;
  int line = 0;
  int column = 0;
};

#ifdef PINGLYMOTION_HAVE_SLUA

namespace
{

constexpr int USER_MEMCAT = LUA_FIRST_USER_MEMCAT;
constexpr const char* CHUNK_NAME = "=script";

// the engine's runtime state for one script, with the way back to its host
struct Runtime : lua_SLRuntimeState
{
  SluaHost* host = nullptr;
};

} // namespace

// the engine's callbacks and the ll functions; a friend of SluaHost and of the Interpreter
struct SluaBridge
{
  static SluaHost* hostOf(lua_State* L)
  {
    auto* runtime = static_cast<lua_SLRuntimeState*>(lua_getthreaddata(L));
    if (!runtime || (runtime->slIdentifier & LUA_SL_IDENTIFIER_MASK) != LUA_SL_IDENTIFIER || runtime->slStateKind != LUA_SLSTATE_SCRIPT) return nullptr;
    return static_cast<Runtime*>(runtime)->host;
  }

  static void userThread(lua_State* parent, lua_State* L)
  {
    if (parent) lua_setthreaddata(L, lua_getthreaddata(parent));
  }

  static double clock(lua_State* L)
  {
    SluaHost* host = hostOf(L);
    return host ? host->m_interp.m_now : 0.0;
  }

  // LLTimers asks for the script's timer: the Interpreter's timer drives the engine's _tick through the timer event
  static void setTimer(lua_State* L, double interval)
  {
    SluaHost* host = hostOf(L);
    if (!host) return;
    Interpreter& in = host->m_interp;
    const bool wasOn = in.m_timerInterval > 0.0;
    if (!(interval > 0.0) || !std::isfinite(interval)) in.m_timerInterval = 0.0;
    else
    {
      in.m_timerInterval = qMax(interval, 0.01);   // the sandbox's shortest timer, as for llSetTimerEvent
      in.m_nextTimer = in.m_now + in.m_timerInterval;
      in.m_timerLate = in.drawTimerLate();   // the timing option's timer_late (sltiming.h)
    }
    // the engine sets the timer again after every tick: only turning it on or off goes into the log
    if (wasOn != (in.m_timerInterval > 0.0))
      in.m_world.log(in.m_now, QJsonObject{{"type", "timer_set"}, {"seconds", in.m_timerInterval}, {"by", "LLTimers"}});
  }

  // LLEvents:on / off: the host is told which events have handlers; an unknown name is refused (an error in the script)
  static bool registerEvent(lua_State* L, const char* eventName, bool registered)
  {
    SluaHost* host = hostOf(L);
    const QString name = QString::fromUtf8(eventName);
    const SluaEvent* e = SluaData::event(name);
    const bool known = name == QLatin1String("timer") || (e && e->has(SluaEvent::InLlEvents));
    if (!known) return false;
    if (host)
    {
      if (registered) host->m_events.insert(name);
      else host->m_events.remove(name);
    }
    return true;
  }

  // a stop that happened inside the engine: kept, and the Lua call is ended with an error
  [[noreturn]] static void stopInside(lua_State* L, SluaHost* host, const Interpreter::Stop& stop)
  {
    host->m_pending.reset(new SluaHost::Pending);
    host->m_pending->kind = stop.kind;
    host->m_pending->message = stop.message;
    host->m_pending->line = stop.line;
    host->m_pending->column = stop.column;
    luaL_error(L, "%s", stop.message.toUtf8().constData());
  }

  // safepoints (loop back edges, calls): the step and real-time limits of the sandbox
  static void interrupt(lua_State* L, int gc)
  {
    if (gc >= 0) return;   // a garbage collector step: nothing may happen here
    SluaHost* host = hostOf(L);
    if (!host || host->m_pending) return;
    Interpreter& in = host->m_interp;
    ++in.m_steps;
    if (++in.m_eventSteps > in.m_limits.maxSteps)
      stopInside(L, host, Interpreter::Stop{"limit", in.stepLimitText(), currentLine(L), 1});
    if ((in.m_eventSteps & 1023) == 0 && in.elapsedMs() > in.m_limits.maxWallMs)
      stopInside(L, host, Interpreter::Stop{"limit", in.eventTimeText(), currentLine(L), 1});
    if ((in.m_eventSteps & 1023) == 0 && in.runElapsedMs() > in.m_limits.maxRunWallMs)
      stopInside(L, host, Interpreter::Stop{"limit", in.runTimeText(), currentLine(L), 1});
  }

  // a hard cap while running, far above the limit, so a runaway script cannot take the machine's memory; the limit itself is
  // checked after each event, after a garbage collection (SluaHost::measure)
  static int beforeAllocate(lua_State* L, size_t osize, size_t nsize)
  {
    if (nsize <= osize || lua_getmemcat(L) < USER_MEMCAT) return 0;
    SluaHost* host = hostOf(L);
    if (!host) return 0;
    const qint64 cap = 8 * qMax<qint64>(host->m_interp.memoryCap(), Slua::MEMORY_LIMIT);
    return qint64(lua_totalbytes(L, USER_MEMCAT) + (nsize - osize)) > cap ? 1 : 0;
  }

  static int currentLine(lua_State* L)
  {
    lua_Debug ar;
    for (int level = 0; level < 8; ++level)
    {
      if (!lua_getinfo(L, level, "sl", &ar)) break;
      if (ar.currentline > 0) return ar.currentline;
    }
    return 0;
  }

  // ---- values between Lua and the sandbox ----

  // a uuid value as its text (the engine keeps valid keys as 16 bytes; tostring gives the text)
  static QString uuidText(lua_State* L, int idx)
  {
    size_t len = 0;
    const char* s = luaL_tolstring(L, idx, &len);
    const QString text = QString::fromUtf8(s, int(len));
    lua_pop(L, 1);
    return text;
  }

  // the type name SLua gives in its messages (typeof: uuid, vector, quaternion, ...)
  static const char* typeName(lua_State* L, int idx)
  {
    if (lua_type(L, idx) == LUA_TUSERDATA && lua_getmetatable(L, idx))
    {
      lua_rawgetfield(L, -1, "__type");
      const char* name = lua_isstring(L, -1) ? lua_tostring(L, -1) : nullptr;
      lua_pop(L, 2);   // the metatables are fixed and read-only, so the name stays valid
      if (name) return name;
    }
    return luaL_typename(L, idx);
  }

  // Second Life's wording (measured by rezless on Aditi): "invalid argument #1 to 'OwnerSay' (string expected, got number)"
  [[noreturn]] static void badArgument(lua_State* L, int arg, const char* fn, const char* want)
  {
    luaL_error(L, "invalid argument #%d to '%s' (%s expected, got %s)", arg, fn, want, typeName(L, arg));
  }

  // one list entry; whole numbers become integers unless the function keeps the types of the entries (Linden Lab: "any
  // number where floor(val) == val and val is within int32 range will be acceptable, as will bools" where an ll function
  // needs an integer in a list)
  static Value listEntry(lua_State* L, int idx, bool wholeAsInteger, const char* fn)
  {
    switch (lua_type(L, idx))
    {
      case LUA_TNUMBER:
      {
        const double d = lua_tonumber(L, idx);
        if (wholeAsInteger && std::floor(d) == d && d >= -2147483648.0 && d <= 2147483647.0) return Value::integer(qint32(d));
        return Value::number(float(d));
      }
      case LUA_TBOOLEAN: return Value::integer(lua_toboolean(L, idx) ? 1 : 0);
      case LUA_TSTRING:
      {
        size_t len = 0;
        const char* s = lua_tolstring(L, idx, &len);
        return Value::string(QString::fromUtf8(s, int(len)));
      }
      case LUA_TVECTOR:
      {
        const float* v = lua_tovector(L, idx);
        return Value::vector(v[0], v[1], v[2]);
      }
      case LUA_TUSERDATA:
      {
        const uint8_t t = luaSL_lsl_type(L, idx);
        if (t == 4) return Value::key(uuidText(L, idx));   // LST_KEY
        if (t == 6)   // LST_QUATERNION
        {
          const float* q = luaSL_checkquaternion(L, idx);
          return Value::rotation(q[0], q[1], q[2], q[3]);
        }
        break;
      }
      default: break;
    }
    luaL_error(L, "non-LSL value in list");   // Second Life's wording (rezless, Aditi)
  }

  // the functions whose list arguments are data: their numbers keep the type they have in Lua
  static bool keepsListTypes(const QString& name)
  {
    static const QSet<QString> names = {"llList2CSV", "llDumpList2String", "llList2Json", "llListSort", "llListSortStrided", "llListStatistics",
                                        "llListFindList", "llListFindListNext", "llListFindStrided", "llListInsertList", "llListReplaceList",
                                        "llList2ListSlice", "llList2ListStrided", "llListRandomize", "llJsonSetValue", "llLinksetDataWrite"};
    return names.contains(name);
  }

  // a number argument: a number or a text that is a number (Second Life: Fabs("2") is 2), never a boolean
  static double numberArgument(lua_State* L, int arg, const char* fn)
  {
    const int t = lua_type(L, arg);
    if (t != LUA_TNUMBER && t != LUA_TSTRING) badArgument(L, arg, fn, "number");
    int isnum = 0;
    const double d = lua_tonumberx(L, arg, &isnum);
    if (!isnum) badArgument(L, arg, fn, "number");
    return d;
  }

  static Value argument(lua_State* L, int arg, Type type, const char* fn, const QString& lslName, bool compat)
  {
    switch (type)
    {
      case Type::Integer:
      {
        // llcompat keeps LSL's way and takes true and false as 1 and 0 (Second Life: llcompat.GetSubString("abcdef", true, 3) is "bcd")
        if (compat && lua_isboolean(L, arg)) return Value::integer(lua_toboolean(L, arg) ? 1 : 0);
        // cut toward zero and kept inside LSL's 32 bits (Second Life: GetSubString("abcdef", 1, 2147483648) is the whole text)
        const double d = numberArgument(L, arg, fn);
        if (std::isnan(d)) return Value::integer(0);
        return Value::integer(qint32(qBound(-2147483648.0, std::trunc(d), 2147483647.0)));
      }
      case Type::Float:
        return Value::number(float(numberArgument(L, arg, fn)));
      case Type::String:
      case Type::Key:
      {
        if (lua_type(L, arg) == LUA_TUSERDATA && luaSL_lsl_type(L, arg) == 4)
        {
          const QString s = uuidText(L, arg);
          return type == Type::Key ? Value::key(s) : Value::string(s);
        }
        // a text or a uuid, never a number (Second Life: OwnerSay(5) is an error)
        if (lua_type(L, arg) != LUA_TSTRING) badArgument(L, arg, fn, type == Type::Key ? "uuid" : "string");
        size_t len = 0;
        const char* s = lua_tolstring(L, arg, &len);
        const QString text = QString::fromUtf8(s, int(len));
        return type == Type::Key ? Value::key(text) : Value::string(text);
      }
      case Type::Vector:
      {
        if (lua_type(L, arg) != LUA_TVECTOR) badArgument(L, arg, fn, "vector");
        const float* v = lua_tovector(L, arg);
        return Value::vector(v[0], v[1], v[2]);
      }
      case Type::Rotation:
      {
        if (lua_type(L, arg) != LUA_TUSERDATA || luaSL_lsl_type(L, arg) != 6) badArgument(L, arg, fn, "quaternion");
        const float* q = luaSL_checkquaternion(L, arg);
        return Value::rotation(q[0], q[1], q[2], q[3]);
      }
      case Type::List:
      {
        if (lua_type(L, arg) != LUA_TTABLE) badArgument(L, arg, fn, "table");
        const int n = lua_objlen(L, arg);
        std::vector<Value> list;
        list.reserve(size_t(qMax(0, n)));
        const bool whole = !keepsListTypes(lslName);
        for (int i = 1; i <= n; ++i)
        {
          lua_rawgeti(L, arg, i);
          if (lua_isnil(L, -1)) luaL_error(L, "%s: the list has a hole at entry %d", fn, i);
          list.push_back(listEntry(L, -1, whole, fn));
          lua_pop(L, 1);
        }
        return Value::makeList(std::move(list));
      }
      default: break;
    }
    return Value();
  }

  static void pushKey(lua_State* L, const QString& s, bool inList)
  {
    const QByteArray b = s.toUtf8();
    luaSL_pushuuidlstring(L, b.constData(), size_t(b.size()));
    // SLua keeps only valid keys as uuid values; any other text stays text (a list must not get a hole)
    if (inList && lua_isnil(L, -1))
    {
      lua_pop(L, 1);
      lua_pushlstring(L, b.constData(), size_t(b.size()));
    }
  }

  static void push(lua_State* L, const Value& v, bool inList = false)
  {
    lua_rawcheckstack(L, 2);
    switch (v.type)
    {
      case Type::Integer: lua_pushnumber(L, double(v.i)); break;
      case Type::Float: lua_pushnumber(L, double(v.f[0])); break;
      case Type::String:
      {
        const QByteArray b = v.s.toUtf8();
        lua_pushlstring(L, b.constData(), size_t(b.size()));
        break;
      }
      case Type::Key: pushKey(L, v.s, inList); break;
      case Type::Vector: lua_pushvector(L, v.f[0], v.f[1], v.f[2]); break;
      case Type::Rotation: luaSL_pushquaternion(L, v.f[0], v.f[1], v.f[2], v.f[3]); break;
      case Type::List:
      {
        lua_createtable(L, int(v.list.size()), 0);
        int i = 1;
        for (const Value& e : v.list)
        {
          push(L, e, true);
          lua_rawseti(L, -2, i++);
        }
        break;
      }
      default: lua_pushnil(L); break;
    }
  }

  // ll.Foo / llcompat.Foo for a function the engine does not have itself: runs the sandbox's llFoo
  static int llFunction(lua_State* L)
  {
    const bool compat = lua_toboolean(L, lua_upvalueindex(1));
    const char* luaName = lua_tostring(L, lua_upvalueindex(2));
    SluaHost* host = hostOf(L);
    if (!host || !luaName) luaL_error(L, "ll function without a script");
    const QString lslName = QStringLiteral("ll") + QString::fromUtf8(luaName);
    const BuiltinFunction* b = Builtins::function(lslName);
    const SluaFunction* rules = SluaData::function(lslName);
    if (!b) luaL_error(L, "%s is not known to the sandbox", luaName);
    const QByteArray shown = QString::fromUtf8(luaName).toUtf8();   // Second Life names the function without "ll."

    std::vector<Value> args;
    args.reserve(b->args.size());
    for (size_t i = 0; i < b->args.size(); ++i)
    {
      const int arg = int(i) + 1;
      Value v = argument(L, arg, b->args[i], shown.constData(), lslName, compat);
      // positions count from 1 in SLua's ll; 0 is an error there, negative positions still count from the end
      if (!compat && rules && rules->indexArg(int(i)) && v.type == Type::Integer)
      {
        if (v.i == 0) luaL_error(L, "passed 0 when a 1-based index was expected");
        if (v.i > 0) v.i -= 1;
      }
      args.push_back(v);
    }

    Interpreter& in = host->m_interp;
    in.m_line = currentLine(L);
    in.m_column = 1;
    if (!b->supported)
      stopInside(L, host, Interpreter::Stop{"unsupported", lslName + " is not supported yet in the Script Lab sandbox, so the script was stopped here.", in.m_line, 1});
    Value result;
    try
    {
      result = in.callBuiltin(lslName, args);
    }
    catch (const Interpreter::Stop& stop)
    {
      Interpreter::Stop s = stop;
      if (s.line <= 0) { s.line = in.m_line; s.column = 1; }
      stopInside(L, host, s);
    }
    catch (const Interpreter::Reset&)
    {
      host->m_pending.reset(new SluaHost::Pending);
      host->m_pending->reset = true;
      luaL_error(L, "llResetScript");
    }

    if (b->returnType == Type::Void) return 0;
    if (!compat && rules && result.type == Type::Integer)
    {
      if (rules->has(SluaFunction::ReturnsBool)) { lua_pushboolean(L, result.i != 0); return 1; }
      if (rules->has(SluaFunction::ReturnsIndex))
      {
        if (result.i == -1 && rules->has(SluaFunction::ReturnsNil)) { lua_pushnil(L); return 1; }
        lua_pushnumber(L, double(result.i >= 0 ? result.i + 1 : result.i));
        return 1;
      }
    }
    push(L, result);
    return 1;
  }

  // the functions of Linden Lab's definitions that the engine's own ll and llcompat tables do not have, as llFunction
  static void addFunctions(lua_State* L, const char* tableName, bool compat)
  {
    lua_getglobal(L, tableName);
    if (!lua_istable(L, -1)) { lua_pop(L, 1); return; }
    for (const QString& name : allFunctions())
    {
      const SluaFunction* f = SluaData::function(name);
      if (!f || !f->has(compat ? SluaFunction::InLlcompat : SluaFunction::InLl) || !Builtins::function(name)) continue;
      const QByteArray member = name.mid(2).toUtf8();
      lua_rawgetfield(L, -1, member.constData());
      const bool has = !lua_isnil(L, -1);
      lua_pop(L, 1);
      if (has) continue;   // the engine's own function
      lua_pushboolean(L, compat);
      lua_pushstring(L, member.constData());
      lua_pushcclosure(L, llFunction, member.constData(), 2);
      lua_setfield(L, -2, member.constData());
    }
    lua_pop(L, 1);
  }

  static QStringList allFunctions()
  {
    static const QStringList names = [] {
      QStringList out;
#define SLUA_FUNCTION(name, flags, mask) out << QStringLiteral(name);
#define SLUA_EVENT(name, flags)
#define SLUA_UUID_CONSTANT(name)
#include "../lsl/slua_data.inc"
#undef SLUA_FUNCTION
#undef SLUA_EVENT
#undef SLUA_UUID_CONSTANT
      return out;
    }();
    return names;
  }
};

#endif

SluaHost::SluaHost(Interpreter& interp, std::shared_ptr<const SluaProgram> program)
  : m_interp(interp), m_program(std::move(program))
{
}

SluaHost::~SluaHost()
{
  close();
}

void SluaHost::close()
{
#ifdef PINGLYMOTION_HAVE_SLUA
  if (m_L) lua_close(m_L);
  delete static_cast<Runtime*>(m_runtime);
#endif
  m_L = nullptr;
  m_thread = nullptr;
  m_runtime = nullptr;
  m_events.clear();
  m_mainDone = false;
  m_memory = 0;
}

void SluaHost::reset()
{
  close();
#ifdef PINGLYMOTION_HAVE_SLUA
  Slua::initEngine();
  auto* runtime = new Runtime;
  runtime->slIdentifier = LUA_SL_IDENTIFIER;
  runtime->slStateKind = LUA_SLSTATE_SCRIPT;
  runtime->host = this;
  runtime->clockProvider = &SluaBridge::clock;
  runtime->performanceClockProvider = &SluaBridge::clock;
  runtime->setTimerEventCb = &SluaBridge::setTimer;
  runtime->eventHandlerRegistrationCb = &SluaBridge::registerEvent;
  m_runtime = runtime;

  lua_State* L = luaL_newstate();
  if (!L) throw Interpreter::Stop{"limit", "The SLua engine could not start (no memory).", 0, 0};
  m_L = L;
  lua_setthreaddata(L, runtime);
  lua_Callbacks* cb = lua_callbacks(L);
  cb->userthread = &SluaBridge::userThread;
  cb->interrupt = &SluaBridge::interrupt;
  cb->beforeallocate = &SluaBridge::beforeAllocate;

  // the libraries a script has in Second Life: Luau's own, SLua's types (uuid, quaternion, LLEvents, LLTimers, ...), ll and
  // llcompat with the engine's own functions and the sandbox's for the rest, lljson, llbase64 and the constants
  luaL_openlibs(L);
  luaopen_sl(L, 0);
  luaopen_ll(L, 0);
  lua_pop(L, 1);
  SluaBridge::addFunctions(L, "ll", false);
  SluaBridge::addFunctions(L, "llcompat", true);
  luaopen_cjson(L);
  lua_pop(L, 1);
  luaopen_llbase64(L);
  lua_pop(L, 1);
  luaSL_set_constant_globals(L);
  luaL_sandbox(L);

  // the script's own thread, with its own globals and its memory counted apart
  m_thread = lua_newthread(L);
  luaL_sandboxthread(m_thread);
  lua_setmemcat(m_thread, USER_MEMCAT);
  luaSL_createeventmanager(m_thread);
  lua_pushvalue(m_thread, -1);
  lua_pushvalue(m_thread, -1);
  lua_setglobal(m_thread, "LLEvents");
  lua_setglobal(m_thread, LLEVENTS_GLOBAL_NAME);
  luaSL_createtimermanager(m_thread);
  lua_pushvalue(m_thread, -1);
  lua_setglobal(m_thread, "LLTimers");
  lua_setglobal(m_thread, LLTIMERS_GLOBAL_NAME);
  const std::string& code = m_program->bytecode;
  if (luau_load(m_thread, CHUNK_NAME, code.data(), code.size(), 0) != 0)
  {
    const QString message = QString::fromUtf8(lua_tostring(m_thread, -1));
    throw Interpreter::Stop{"error", "The SLua script could not be loaded: " + message, 0, 0};
  }
  // the main chunk stays on the thread's stack until state_entry
  lua_xmove(m_thread, L, 1);
  lua_setfield(L, LUA_REGISTRYINDEX, "PINGLY_MAIN");
  measure();
#endif
}

bool SluaHost::handles(const QString& event) const
{
  if (event == QLatin1String("state_entry")) return !m_mainDone;
  return m_events.contains(event);
}

void SluaHost::dispatch(const QString& name, const std::vector<Value>& args)
{
#ifdef PINGLYMOTION_HAVE_SLUA
  if (!m_thread) return;
  lua_settop(m_thread, 0);
  if (name == QLatin1String("state_entry"))
  {
    if (m_mainDone) return;
    m_mainDone = true;
    lua_getfield(m_thread, LUA_REGISTRYINDEX, "PINGLY_MAIN");
    call(0, QStringLiteral("the start of the script"));
    return;
  }
  if (!m_events.contains(name)) return;
  lua_getfield(m_thread, LUA_REGISTRYINDEX, LLEVENTS_HANDLEEVENT_KEY);
  lua_getglobal(m_thread, LLEVENTS_GLOBAL_NAME);
  lua_pushstring(m_thread, name.toUtf8().constData());
  const BuiltinEvent* e = Builtins::event(name);
  for (size_t i = 0; i < args.size(); ++i)
  {
    // link_message gives its last value as a string in SLua (Linden Lab's definitions)
    if (name == QLatin1String("link_message") && i == 3 && args[i].type == Type::Key)
      SluaBridge::push(m_thread, Value::string(args[i].s));
    else if (e && i < e->args.size() && e->args[i] == Type::Key && args[i].type == Type::String)
      SluaBridge::pushKey(m_thread, args[i].s, true);
    else
      SluaBridge::push(m_thread, args[i]);
  }
  call(int(args.size()) + 2, QStringLiteral("the %1 event").arg(name));
#else
  Q_UNUSED(name);
  Q_UNUSED(args);
#endif
}

void SluaHost::call(int nargs, const QString& what)
{
#ifdef PINGLYMOTION_HAVE_SLUA
  m_pending.reset();
  const int status = lua_pcall(m_thread, nargs, 0, 0);
  QString message;
  if (status != 0)
  {
    size_t len = 0;
    const char* s = lua_tolstring(m_thread, -1, &len);
    message = s ? QString::fromUtf8(s, int(len)) : QStringLiteral("an error without a message");
  }
  lua_settop(m_thread, 0);
  if (m_pending)
  {
    std::unique_ptr<Pending> pending = std::move(m_pending);
    if (pending->reset) throw Interpreter::Reset();
    throw Interpreter::Stop{pending->kind, pending->message, pending->line, pending->column};
  }
  if (status == LUA_ERRMEM)
    throw Interpreter::Stop{"limit", QString("Stack-Heap Collision: the script used more memory than it may have (%1 bytes for an SLua script) in %2, so it was stopped.")
                                       .arg(m_interp.memoryCap()).arg(what), 0, 0};
  if (status != 0)
  {
    // "script:12: attempt to call a nil value": the line out of the engine's message
    int line = 0;
    static const QString prefix = QStringLiteral("script:");
    if (message.startsWith(prefix))
    {
      const int colon = message.indexOf(QLatin1Char(':'), prefix.size());
      bool number = false;
      const int n = colon > 0 ? message.mid(prefix.size(), colon - prefix.size()).toInt(&number) : 0;
      if (number)
      {
        line = n;
        message = message.mid(colon + 1).trimmed();
      }
    }
    throw Interpreter::Stop{"error", QString("SLua error in %1: %2").arg(what, message), line, line > 0 ? 1 : 0};
  }
  measure();
#else
  Q_UNUSED(nargs);
  Q_UNUSED(what);
#endif
}

void SluaHost::measure()
{
#ifdef PINGLYMOTION_HAVE_SLUA
  if (!m_L) return;
  lua_gc(m_L, LUA_GCCOLLECT, 0);
  m_memory = qint64(lua_totalbytes(m_L, USER_MEMCAT));
  m_interp.m_memory = m_memory;
  m_interp.notePeak();
  if (m_memory > m_interp.memoryCap())
    throw Interpreter::Stop{"limit", QString("Stack-Heap Collision: the script uses %1 bytes and an SLua script may have %2, so it was stopped.")
                                       .arg(m_memory).arg(m_interp.memoryCap()), 0, 0};
#endif
}

} // namespace lsl
