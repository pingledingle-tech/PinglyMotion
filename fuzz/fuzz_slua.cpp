/*
 * PinglyMotion - fuzz target for SLua scripts in the Script Lab (WP-20, audit 5 Dec finding 4)
 *
 * Feeds any bytes, read as UTF-8, to the SLua check (Slua::check: Linden Lab's
 * SLua engine compiles the script, then our lint looks at its syntax tree;
 * what `pinglyscript check` does with a .luau file). Every finding must have a
 * place, a code and a message, and the script compiles exactly when no finding
 * is an error. Slua::parse must agree with it. A script that compiles is then
 * run in the sandbox with small limits, the way lsl_run runs it, with a chat, a
 * touch and a timer's worth of time (llOwnerSay("@...") goes to the RLV core),
 * and then as two objects in one Sandbox, worn and nearby, with chat, touch,
 * dialog and link messages between them. Nothing may crash, and a run must stay
 * inside its limits.
 *
 * The SLua engine is in the build only with -DPINGLYMOTION_LUA=ON (the Fuzz
 * workflow builds with it). Without it every script is refused with a finding
 * that says so, and the target only checks that.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cstdlib>

#include <QCoreApplication>
#include <QString>

#include "scriptlab/lsl/interp.h"
#include "scriptlab/lsl/parser.h"
#include "scriptlab/lsl/rlvworld.h"
#include "scriptlab/lsl/sandbox.h"
#include "scriptlab/lua/sluascript.h"
#include "scriptlab/rlvstate.h"

using namespace lsl;

namespace
{

void check(bool ok)
{
  if (!ok) abort();
}

void quiet(QtMsgType type, const QMessageLogContext&, const QString& message)
{
  if (type == QtFatalMsg)
  {
    fprintf(stderr, "%s\n", qPrintable(message));
    abort();
  }
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
  qInstallMessageHandler(quiet);
  static QCoreApplication app(*argc, *argv);
  if (Slua::available()) Slua::initEngine();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  const QString source = QString::fromUtf8(reinterpret_cast<const char*>(data), static_cast<int>(size));

  // pinglyscript check / lsl_check for an SLua script
  const Slua::CheckResult checked = Slua::check(source);
  static const QStringList lintIds = Slua::lintIds();
  int errors = 0;
  for (const Slua::Finding& f : checked.findings)
  {
    check(f.line >= 1 && f.column >= 1);
    check(!f.message.isEmpty() && !f.code.isEmpty());
    if (f.error) ++errors;
    else check(lintIds.contains(f.code));
  }
  check(checked.ok() == (errors == 0));
  if (!Slua::available())
  {
    check(!checked.ok());
    return 0;
  }
  if (checked.ok()) check(checked.program->source == source && !checked.program->bytecode.empty());

  const Parser::Result parsed = Slua::parse(source);
  check(parsed.ok() == checked.ok());
  check(int(parsed.errors.size()) == errors);
  for (const Diagnostic& d : parsed.errors) check(d.line >= 1 && d.column >= 1 && !d.message.isEmpty());
  if (!parsed.ok()) return 0;
  check(parsed.script->slua != nullptr);
  check(parsed.script->states.size() == 1 && parsed.script->states.front().name == "default");

  // lsl_run: one object, a chat and a touch, five seconds of simulated time
  Limits limits;
  limits.maxSteps = 20000;
  limits.maxWallMs = 1000;
  limits.maxEvents = 200;
  RlvState rlv;
  RlvWorld world(rlv);
  Interpreter interp(*parsed.script, world, limits);
  world.attach(&interp);
  Input chat;
  chat.at = 1.0;
  chat.channel = 1;
  chat.text = "hello";
  interp.addInput(chat);
  Input touch;
  touch.at = 2.0;
  touch.type = "touch";
  interp.addInput(touch);
  interp.start();
  interp.runUntil(5.0);
  check(world.entries().size() <= World::MAX_LOG_ENTRIES + 1);
  check(interp.now() <= 1.0e7);
  check(world.rlvLines() <= RlvWorld::MAX_RLV_LINES);
  check(rlv.restrictions().size() <= RlvState::MAX_OBJECTS * RlvState::MAX_RESTRICTIONS_PER_OBJECT);
  check(!RlvWorld::stateJson(rlv).isEmpty());

  // two objects in one sandbox: the same script worn and nearby, sharing one clock and one RLV state
  std::shared_ptr<const Script> script(Slua::parse(source).script.release());
  check(script != nullptr);
  RlvState shared;
  Sandbox sandbox(shared, true);
  ObjectSpec worn;
  worn.name = "a";
  worn.attached = 35;
  ObjectSpec near;
  near.name = "b";
  near.position[1] = 140.0f;
  check(sandbox.addObject(worn, script, limits).isEmpty());
  check(sandbox.addObject(near, script, limits).isEmpty());
  const char* types[] = {"chat", "touch", "dialog", "detach", "attach", "changed"};
  for (int i = 0; i < 6; ++i)
  {
    SandboxInput in;
    in.at = 0.5 * (i + 1);
    in.type = types[i];
    in.object = i % 2 ? "b" : "a";
    in.channel = i - 2;
    in.text = "x";
    in.change = 1 << (i % 13);
    check(sandbox.addInput(in));
  }
  sandbox.start();
  sandbox.runUntil(3.0);
  check(sandbox.log().size() <= World::MAX_LOG_ENTRIES + 2);
  check(sandbox.now() <= 1.0e7);
  check(sandbox.rlvLines() <= 2 * RlvWorld::MAX_RLV_LINES);
  check(sandbox.objectsJson().size() == 2);
  check(shared.restrictions().size() <= RlvState::MAX_OBJECTS * RlvState::MAX_RESTRICTIONS_PER_OBJECT);
  return 0;
}
