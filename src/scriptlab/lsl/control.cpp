/*
 * PinglyMotion Script Lab - the control commands lsl_check, lsl_lint, lsl_run and lsl_event
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cmath>

#include <QHash>
#include <QJsonArray>
#include <QRandomGenerator>

#include "builtins.h"
#include "contract.h"
#include "control.h"
#include "generate.h"
#include "interp.h"
#include "lexer.h"
#include "lint.h"
#include "parser.h"
#include "rlvworld.h"
#include "sandbox.h"
#include "session.h"
#include "soak.h"
#include "scriptlab/rlvstate.h"
#include "../lua/sluascript.h"
#include "control_internal.h"

namespace lsl
{
namespace Control
{

using namespace detail;

namespace
{
  QJsonObject fail(const QString& message)
  {
    return QJsonObject{{"ok", false}, {"error", message}};
  }


  QJsonArray diagnostics(const std::vector<Diagnostic>& list)
  {
    QJsonArray out;
    for (const Diagnostic& d : list)
      out.append(QJsonObject{{"line", d.line}, {"column", d.column}, {"message", d.message}});
    return out;
  }


  // checks the keys and the source; empty when fine
  QString checkRequest(const QJsonObject& request, const QStringList& known)
  {
    for (auto it = request.begin(); it != request.end(); ++it)
      if (!known.contains(it.key()))
        return "Unknown option \"" + clip(it.key(), 40) + "\". Options: " + known.mid(1).join(", ") + ".";
    if (!request.value("source").isString()) return "Missing \"source\": the LSL script as text.";
    if (request.value("source").toString().size() > Lexer::MAX_SOURCE_CHARS)
      return QString("\"source\" is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS);
    return QString();
  }
}

QJsonObject check(const QJsonObject& request)
{
  const QString problem = checkRequest(request, {"command", "source", "language"});
  if (!problem.isEmpty()) return fail(problem);
  const QJsonValue language = request.value("language");
  if (request.contains("language") && language != QJsonValue("lsl") && language != QJsonValue("slua"))
    return fail("\"language\" must be \"lsl\" (the default) or \"slua\" (Second Life's Lua).");
  if (language == QJsonValue("slua"))
  {
    // WP-20 part 2: an SLua script: Linden Lab's engine compiles it, the SLua lint adds its warnings (as pinglyscript
    // check). A build without the engine gives one error at line 1 that says so, as pinglyscript check does.
    const Slua::CheckResult checked = Slua::check(request.value("source").toString());
    QJsonArray errors;
    QJsonArray warnings;
    for (const Slua::Finding& f : checked.findings)
    {
      QJsonObject d{{"line", f.line}, {"column", f.column}, {"message", f.message}};
      if (f.error) errors.append(d);
      else
      {
        d["id"] = f.code;
        warnings.append(d);
      }
    }
    return QJsonObject{{"ok", true}, {"valid", checked.ok()}, {"language", "slua"}, {"errors", errors}, {"warnings", warnings}};
  }
  const Parser::Result parsed = Parser::parse(request.value("source").toString());
  QJsonObject answer{{"ok", true}, {"valid", parsed.ok()}, {"errors", diagnostics(parsed.errors)}, {"warnings", diagnostics(parsed.warnings)}};
  if (parsed.script)
  {
    QJsonArray states;
    for (const State& s : parsed.script->states) states.append(s.name);
    answer["states"] = states;
  }
  return answer;
}

QJsonObject lint(const QJsonObject& request)
{
  const QString problem = checkRequest(request, {"command", "source"});
  if (!problem.isEmpty()) return fail(problem);
  const Lint::Result result = Lint::lint(request.value("source").toString());
  QJsonArray warnings;
  for (const LintWarning& w : result.warnings)
    warnings.append(QJsonObject{{"line", w.line}, {"column", w.column}, {"id", w.id}, {"message", w.message}});
  return QJsonObject{{"ok", true}, {"valid", result.valid()}, {"errors", diagnostics(result.errors)}, {"warnings", warnings}};
}

namespace
{

  double rounded(double t) { return std::round(t * 1000.0) / 1000.0; }

  // step 19: where the experience and the estate stand now ("experience" only when one is set up, "estate" only when one was given or
  // llManageEstateAccess changed a list), so an answer without them is the same as before
  // "memory": the report of every script (peak code plus values against its limit); "memory_warnings": the ones near the limit
  void addMemoryAnswer(QJsonObject& answer, const Sandbox& sandbox)
  {
    const QJsonArray report = sandbox.memoryReport();
    QJsonArray warnings;
    for (const QJsonValue& v : report)
      if (v.toObject().contains("memory_warning")) warnings.append(v);
    answer["memory"] = report;
    answer["memory_warnings"] = warnings;
    // 29 Dec 2026: how many scripts each object of two or more has, and the memory they reserve. Second Life counts a script's whole
    // limit (64 KB, or what llSetMemoryLimit set) for the avatar who wears it or the land it stands on, not what it uses.
    QJsonArray load;
    for (const QJsonValue& v : report)
    {
      const QJsonObject m = v.toObject();
      int at = -1;
      for (int i = 0; i < load.size(); ++i)
        if (load[i].toObject().value("object") == m.value("object")) at = i;
      if (at < 0) { load.append(QJsonObject{{"object", m.value("object")}, {"scripts", 0}, {"reserved", 0.0}}); at = int(load.size()) - 1; }
      QJsonObject e = load[at].toObject();
      e["scripts"] = e.value("scripts").toInt() + 1;
      e["reserved"] = e.value("reserved").toDouble() + m.value("limit").toDouble();
      load[at] = e;
    }
    QJsonArray several;
    for (const QJsonValue& v : load)
      if (v.toObject().value("scripts").toInt() > 1) several.append(v);
    if (!several.isEmpty()) answer["script_load"] = several;
    // OpenCollar stress test, 6 Dec 2026 (new item 3): the script with the highest peak share of its limit, easy to find
    QJsonObject highest;
    for (const QJsonValue& v : report)
      if (highest.isEmpty() || v.toObject().value("memory_percent").toDouble() > highest.value("memory_percent").toDouble()) highest = v.toObject();
    if (!highest.isEmpty())
      answer["memory_highest"] = QJsonObject{{"object", highest.value("object")}, {"script", highest.value("script")}, {"memory_peak", highest.value("memory_peak")},
                                             {"limit", highest.value("limit")}, {"memory_percent", highest.value("memory_percent")}};
  }

  void addExperienceAnswer(QJsonObject& answer, const Sandbox& sandbox)
  {
    const ExperienceState& x = sandbox.experience();
    if (x.present)
    {
      QJsonObject store;
      for (auto it = x.store.begin(); it != x.store.end(); ++it) store[it.key()] = it.value();
      answer["experience"] = QJsonObject{{"key", x.key}, {"name", x.name}, {"state", x.state == ExperienceState::None ? "enabled" : (x.state == ExperienceState::Disabled ? "disabled" : "suspended")},
                                         {"members", QJsonArray::fromStringList(x.members)}, {"blocked", QJsonArray::fromStringList(x.blocked)},
                                         {"store", store}, {"store_bytes", double(x.used())}, {"quota", double(x.quota)}};
    }
    const EstateState& e = sandbox.estate();
    if (!e.owner.isEmpty() || !e.managers.isEmpty() || !e.allowedAgents.isEmpty() || !e.allowedGroups.isEmpty() || !e.bannedAgents.isEmpty() || e.mainland)
      answer["estate"] = QJsonObject{{"owner", e.owner}, {"managers", QJsonArray::fromStringList(e.managers)}, {"allowed_agents", QJsonArray::fromStringList(e.allowedAgents)},
                                     {"allowed_groups", QJsonArray::fromStringList(e.allowedGroups)}, {"banned_agents", QJsonArray::fromStringList(e.bannedAgents)}, {"mainland", e.mainland}};
  }

  QJsonObject rlvAnswer(const Sandbox& sandbox, const RlvState& state)
  {
    return QJsonObject{{"lines", sandbox.rlvLines()}, {"refused", sandbox.refusedLines()}, {"state", RlvWorld::stateJson(state)}};
  }
}

// "log_limit" of a request: how many log entries to keep, World::MAX_LOG_ENTRIES unless given; false with a problem
static bool readLogLimit(const QJsonObject& request, int& limit, QString& problem)
{
  if (!request.contains("log_limit")) return true;
  const QJsonValue v = request.value("log_limit");
  const double n = v.toDouble();
  if (!v.isDouble() || !std::isfinite(n) || n != std::floor(n) || n < World::MAX_LOG_ENTRIES || n > World::MAX_LOG_LIMIT)
  {
    problem = QString("\"log_limit\" must be a whole number of log entries from %1 (the default) to %2.").arg(World::MAX_LOG_ENTRIES).arg(World::MAX_LOG_LIMIT);
    return false;
  }
  limit = int(n);
  return true;
}

// when the log was cut: how many entries it keeps and the simulated time of the last one kept, so a reader knows
// where the log stops and how to get the rest ("log_limit")
static void addLogCut(QJsonObject& answer, const Sandbox& sandbox)
{
  if (!sandbox.truncated()) return;
  answer["log_limit"] = sandbox.logLimit();
  const QJsonArray& log = sandbox.log();
  if (!log.isEmpty()) answer["log_cut_after"] = log.last().toObject().value("t");
}

// 8 Dec 2026 (sandbox gap item 3): the run stopped at its seconds with events still waiting; only then, so other answers
// stay as they were
static void addWaitingAnswer(QJsonObject& answer, const Sandbox& sandbox)
{
  const int waiting = sandbox.waitingEvents();
  if (waiting > 0) answer["events_waiting"] = waiting;
}

// WP-08 task 39: what a snapshot keeps (see control.h)
struct Snapshot::Data
{
  struct Parsed
  {
    std::shared_ptr<const Script> script;
    std::vector<Diagnostic> warnings;
  };
  QHash<QString, Parsed> parses;     // "0" or "1" (SLua) and the source -> the compiled script
  std::unique_ptr<RlvState> rlv;     // the boot's RLV state (the boot sandbox points at it)
  std::unique_ptr<Sandbox> boot;     // the world at until
};

Snapshot::Snapshot(double until) : d(new Data), m_until(until) {}
Snapshot::~Snapshot()
{
  // the sandbox points at the RLV state, so it goes first
  if (d) d->boot.reset();
}
bool Snapshot::ready() const { return d && d->boot; }

QJsonObject run(const QJsonObject& given, RlvState* rlv, Session* session) { return run(given, rlv, session, nullptr); }

QJsonObject run(const QJsonObject& given, RlvState* rlv, Session* session, Snapshot* snapshot)
{
  t_itemScriptChars = 0;
  // a snapshot only for a plain run (crawl); anything else runs as before
  if (snapshot && (session || given.contains("chaos") || given.contains("memory_curve")))
  {
    if (!snapshot->ready()) snapshot->m_problem = "the world uses chaos, a memory curve or a session";
    snapshot = nullptr;
  }
  const bool taking = snapshot && !snapshot->ready();
  // WP-08 task 36: repeat inputs and chaos become plain inputs and answers before anything else is read
  QJsonObject chaosReport;
  QString generateProblem;
  const QJsonObject request = Generate::expand(given, given.value("seconds").toDouble(DEFAULT_SECONDS), chaosReport, generateProblem);
  if (!generateProblem.isEmpty()) return fail(generateProblem);
  const bool generated = request.value("inputs") != given.value("inputs");
  for (auto it = request.begin(); it != request.end(); ++it)
  {
    static const QStringList known = {"command", "source", "objects", "seconds", "inputs", "keep_rlv",
                                       "description", "scale", "start_parameter", "inventory", "avatars", "http", "region", "experience", "estate", "transfers",
                                       "order", "seed", "script_memory", "permissions", "replies", "relay", "startup", "rlv_folders",
                                       "log_limit", "balance", "start_delay", "language", "creator", "rlv_mode",
                                       "copy", "modify", "transfer", "next_owner", "contracts", "memory_curve", "chaos", "timing"};
    if (!known.contains(it.key()))
      return fail("Unknown option \"" + clip(it.key(), 40) + "\". Options: " + known.mid(1).join(", ") + ".");
  }
  const bool several = request.contains("objects");
  if (several && request.contains("source"))
    return fail("Give either \"source\" (one script) or \"objects\" (several scripts), not both.");
  if (several)
    for (const char* field : {"description", "scale", "start_parameter", "inventory", "start_delay", "language", "creator", "copy", "modify", "transfer", "next_owner"})
      if (request.contains(field)) return fail(QString("With \"objects\", give \"%1\" inside each object, not at the top.").arg(field));
  if (!several)
  {
    if (!request.value("source").isString()) return fail("Missing \"source\": the LSL script as text (or \"objects\" for several scripts).");
    if (request.value("source").toString().size() > Lexer::MAX_SOURCE_CHARS)
      return fail(QString("\"source\" is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS));
  }

  // how many log entries the run keeps (Pingle-Works report after WP-14: a long run lost the end of its log)
  int logLimit = World::MAX_LOG_ENTRIES;
  QString logProblem;
  if (!readLogLimit(request, logLimit, logProblem)) return fail(logProblem);

  // run with Second Life's per-script memory limit (code and values together); off unless given
  Limits scriptLimits;
  if (request.contains("script_memory"))
  {
    const QJsonValue m = request.value("script_memory");
    const double n = m.toDouble();
    if (!m.isDouble() || !std::isfinite(n) || n != std::floor(n) || n < MIN_SCRIPT_MEMORY || n > Limits::SCRIPT_MEMORY_MAX)
      return fail(QString("\"script_memory\" must be a whole number of bytes from %1 to %2 (Second Life's limit for a script is %2; leave it out to run without the limit).")
                    .arg(MIN_SCRIPT_MEMORY).arg(Limits::SCRIPT_MEMORY_MAX));
    scriptLimits.slMemory = qint64(n);
  }
  double seconds = DEFAULT_SECONDS;
  if (request.contains("seconds"))
  {
    if (!request.value("seconds").isDouble()) return fail("\"seconds\" must be a number.");
    seconds = request.value("seconds").toDouble();
    if (!std::isfinite(seconds) || seconds < 0 || seconds > MAX_SECONDS + MAX_TOTAL_SKIP)
      return fail(QString("\"seconds\" must be between 0 and %1 (simulated seconds).").arg(MAX_SECONDS));
  }

  if (request.contains("keep_rlv") && !request.value("keep_rlv").isBool()) return fail("\"keep_rlv\" must be true or false.");
  const bool keepRlv = request.value("keep_rlv").toBool(false);
  // 7 Dec 2026 (owner's script checker gap 4): the RLV dialect of the owner's viewer for this run, as the Viewer rules
  // switch of Script Lab and pinglyscript --mode: "rlva" (Firestorm) or "rlv" (the RLV specification, Kokua)
  bool hasRlvMode = false;
  Rlv::Mode rlvMode = Rlv::Mode::Rlva;
  if (request.contains("rlv_mode"))
  {
    if (!request.value("rlv_mode").isString() || !Rlv::parseMode(request.value("rlv_mode").toString(), rlvMode))
      return fail("\"rlv_mode\" must be \"rlva\" (RLVa as in Firestorm) or \"rlv\" (the RLV specification and Kokua).");
    hasRlvMode = true;
  }

  // Anafin HUD test, gap 3: the order the scripts run in; shuffle without a seed picks one, and the answer says which
  RunOrder order = RunOrder::Fixed;
  quint32 seed = 0;
  if (request.contains("order"))
  {
    const QString mode = request.value("order").toString();
    if (!request.value("order").isString() || (mode != "fixed" && mode != "reverse" && mode != "shuffle"))
      return fail("\"order\" must be \"fixed\" (list order, the default), \"reverse\" or \"shuffle\" (with \"seed\").");
    order = mode == "reverse" ? RunOrder::Reverse : (mode == "shuffle" ? RunOrder::Shuffle : RunOrder::Fixed);
  }
  // F7 of the Script Lab test report: "settle" runs every state_entry first and delivers the chat said in them afterwards
  bool settle = false;
  if (request.contains("startup"))
  {
    const QString mode = request.value("startup").toString();
    if (!request.value("startup").isString() || (mode != "ordered" && mode != "settle"))
      return fail("\"startup\" must be \"ordered\" (each script's state_entry in run order, chat heard only by listens already open; the default) "
                  "or \"settle\" (every state_entry first, then the chat said in them is delivered).");
    settle = mode == "settle";
  }
  if (request.contains("seed"))
  {
    if (order != RunOrder::Shuffle) return fail("\"seed\" is only used with \"order\": \"shuffle\".");
    const double v = request.value("seed").toDouble(std::nan(""));
    if (!request.value("seed").isDouble() || !std::isfinite(v) || v < 0.0 || v > double(MAX_SEED) || v != std::floor(v))
      return fail(QString("\"seed\" must be a whole number from 0 to %1.").arg(double(MAX_SEED), 0, 'f', 0));
    seed = quint32(v);
  }
  else if (order == RunOrder::Shuffle)
    seed = QRandomGenerator::global()->generate();

  // the objects and their scripts
  std::vector<ObjectSpec> specs;
  std::vector<std::vector<ScriptSource>> sources;
  std::vector<bool> severalScripts;
  if (several)
  {
    if (!request.value("objects").isArray()) return fail("\"objects\" must be a list of objects, each with name and source.");
    const QJsonArray list = request.value("objects").toArray();
    if (list.isEmpty() || list.size() > Sandbox::MAX_OBJECTS) return fail(QString("\"objects\" must hold 1 to %1 objects%2").arg(Sandbox::MAX_OBJECTS).arg(Sandbox::GUARD_NOTE));
    qint64 total = 0;
    int scriptCount = 0;
    for (int i = 0; i < list.size(); ++i)
    {
      const QString where = QString("Object %1: ").arg(i + 1);
      if (!list[i].isObject()) return fail(where + "must be an object with name and source.");
      ObjectSpec spec;
      std::vector<ScriptSource> source;
      const QString problem = readObject(list[i].toObject(), where, spec, source);
      if (!problem.isEmpty()) return fail(problem);
      for (const ObjectSpec& other : specs)
      {
        if (!spec.key.isEmpty() && other.key == spec.key) return fail(where + "two objects have the key " + spec.key + "; each needs its own key.");
      }
      // 29 Dec 2026 (Pingle-Works): two objects may have one name, as in Second Life (an avatar who wears two buckets). Both
      // scripts read the same llGetObjectName; the log and the inputs call the second one "<name> 2", like a rezzed copy
      auto listed = [&specs](const QString& name) {
        for (const ObjectSpec& other : specs)
          if (other.name == name) return true;
        return false;
      };
      if (listed(spec.name))
      {
        spec.called = spec.name;
        int n = 2;
        while (listed(spec.called + " " + QString::number(n))) ++n;
        spec.name = spec.called + " " + QString::number(n);
      }
      for (const ScriptSource& script : source) total += script.source.size();
      if (total > MAX_TOTAL_SOURCE_CHARS) return fail(QString("The scripts together are too long (at most %1 characters)%2").arg(MAX_TOTAL_SOURCE_CHARS).arg(Sandbox::GUARD_NOTE));
      scriptCount += int(source.size());
      if (scriptCount > Sandbox::MAX_SCRIPTS) return fail(QString("At most %1 scripts in all objects together%2").arg(Sandbox::MAX_SCRIPTS).arg(Sandbox::GUARD_NOTE));
      specs.push_back(spec);
      severalScripts.push_back(list[i].toObject().contains("scripts"));
      sources.push_back(source);
    }
  }
  else
  {
    ObjectSpec spec;
    const QString problem = readObjectState(request, "", spec);
    if (!problem.isEmpty()) return fail(problem);
    // 8 Dec 2026 (sandbox gap item 3): the object's permissions, which its script has too
    const QString permsProblem = readPerms(request, "", spec.perms);
    if (!permsProblem.isEmpty()) return fail(permsProblem);
    specs.push_back(spec);
    ScriptSource script;
    script.source = request.value("source").toString();
    const QString languageProblem = readLanguage(request, QString(), script.slua);
    if (!languageProblem.isEmpty()) return fail(languageProblem);
    const QString delayProblem = readStartDelay(request, QString(), script.startDelay);
    if (!delayProblem.isEmpty()) return fail(delayProblem);
    sources.push_back({script});
    severalScripts.push_back(false);
  }

  std::vector<AvatarSpec> avatars;
  if (request.contains("avatars"))
  {
    const QString problem = readAvatars(request.value("avatars"), avatars);
    if (!problem.isEmpty()) return fail(problem);
  }

  std::vector<HttpReply> http;
  if (request.contains("http"))
  {
    const QString problem = readHttp(request.value("http"), http);
    if (!problem.isEmpty()) return fail(problem);
  }

  std::vector<TransferPlan> transfers;
  if (request.contains("transfers"))
  {
    const QString problem = readTransfers(request.value("transfers"), transfers);
    if (!problem.isEmpty()) return fail(problem);
  }

  AnswerPlans permissions, rlvReplies, dataserverReplies;
  if (request.contains("permissions"))
  {
    const QString problem = readPermissions(request.value("permissions"), permissions);
    if (!problem.isEmpty()) return fail(problem);
  }
  if (request.contains("replies"))
  {
    const QString problem = readReplies(request.value("replies"), rlvReplies, dataserverReplies);
    if (!problem.isEmpty()) return fail(problem);
  }

  RegionSettings region;
  if (request.contains("region"))
  {
    const QString problem = readRegion(request.value("region"), region);
    if (!problem.isEmpty()) return fail(problem);
  }
  // 15 Dec 2026: how time behaves, from the owner's measurements in Second Life (sltiming.h)
  if (request.contains("timing"))
  {
    const QString problem = SlTiming::read(request.value("timing"), region.timing);
    if (!problem.isEmpty()) return fail(problem);
  }

  ExperienceState experience;
  if (request.contains("experience"))
  {
    const QString problem = readExperience(request.value("experience"), experience);
    if (!problem.isEmpty()) return fail(problem);
  }
  EstateState estate;
  if (request.contains("estate"))
  {
    const QString problem = readEstate(request.value("estate"), estate);
    if (!problem.isEmpty()) return fail(problem);
  }

  // job 23: the built-in RLV relay worn by the owner
  bool relayOn = false;
  RlvRelay::Settings relay;
  if (request.contains("relay"))
  {
    const QString problem = readRelay(request.value("relay"), relayOn, relay);
    if (!problem.isEmpty()) return fail(problem);
  }

  // Kokua findings: the #RLV folder of the run
  RlvState::SharedFolder sharedRoot;
  const bool hasShared = request.contains("rlv_folders");
  if (hasShared)
  {
    if (!request.value("rlv_folders").isObject())
      return fail("\"rlv_folders\" must be the #RLV folder: {\"folders\": [{\"name\": ..., \"items\": [...], \"folders\": [...]}]}.");
    const QString problem = readSharedFolder(request.value("rlv_folders").toObject(), sharedRoot, 0, true);
    if (!problem.isEmpty()) return fail(problem);
  }

  std::vector<SandboxInput> inputs;
  if (request.contains("inputs"))
  {
    if (!request.value("inputs").isArray()) return fail("\"inputs\" must be a list of objects.");
    const QJsonArray list = request.value("inputs").toArray();
    if (list.size() > (generated ? Generate::MAX_GENERATED : MAX_INPUTS)) return fail(QString("At most %1 inputs (%2 with repeat inputs and chaos).").arg(MAX_INPUTS).arg(Generate::MAX_GENERATED));
    static const QStringList known = {"at", "type", "object", "channel", "kind", "name", "id", "text", "button", "point", "link", "hold", "with", "face", "st", "uv", "normal", "binormal", "touch_pos", "change", "levels", "edges",
                                       "amount", "url", "method", "body", "headers", "address", "subject", "idata", "channel_key", "phase", "pos", "tnum", "targetpos", "ourpos", "dt", "item", "item_type", "position", "key", "value", "damage", "damage_type", "mode", "buttons", "axes", "skip", "to", "region", "pause", "teleport", "offline", "detach_event", "name_wait"};
    for (int i = 0; i < list.size(); ++i)
    {
      const QString where = QString("Input %1: ").arg(i + 1);
      if (!list[i].isObject()) return fail(where + "must be an object.");
      SandboxInput in;
      const QString problem = readInput(list[i].toObject(), known, where, in);
      if (!problem.isEmpty()) return fail(problem);
      const ObjectSpec* touched = in.object.isEmpty() ? &specs.front() : nullptr;
      for (const ObjectSpec& spec : specs)
        if (spec.name == in.object) touched = &spec;
      if (!touched)   // an object can be named by its key too
        for (const ObjectSpec& spec : specs)
          if (!spec.key.isEmpty() && spec.key == in.object) { touched = &spec; in.object = spec.name; }
      if (!touched && rezzable(specs, in.object)) { inputs.push_back(in); continue; }   // WP-09: an object rezzed while it runs
      if (!touched) return fail(where + "there is no object named \"" + clip(in.object, 63) + "\".");
      if (in.link > touched->prims)
        return fail(where + QString("the object \"%1\" has %2 prim(s); there is no link %3.").arg(clip(touched->name, 63)).arg(touched->prims).arg(in.link));
      inputs.push_back(in);
    }
  }
  // time_jump inputs (Pingle-Works wish 5): the clock may run past 3600 seconds by the seconds they skip
  double totalSkip = 0.0;
  for (const SandboxInput& in : inputs)
    if (in.type == "time_jump") totalSkip += in.skip;
  if (totalSkip > MAX_TOTAL_SKIP)
    return fail(QString("All time_jump inputs together can skip at most %1 seconds (100 days).").arg(MAX_TOTAL_SKIP, 0, 'f', 0));
  if (seconds > MAX_SECONDS + totalSkip)
  {
    if (totalSkip == 0.0) return fail(QString("\"seconds\" must be between 0 and %1 (simulated seconds).").arg(MAX_SECONDS));
    return fail(QString("\"seconds\" must be between 0 and %1 (simulated seconds; %2 with the time_jump inputs of this run).").arg(MAX_SECONDS).arg(MAX_SECONDS + totalSkip, 0, 'f', 0));
  }
  for (size_t i = 0; i < inputs.size(); ++i)
    if (inputs[i].at > MAX_SECONDS + totalSkip)
    {
      if (totalSkip == 0.0) return fail(QString("Input %1: \"at\" must be between 0 and %2.").arg(i + 1).arg(MAX_SECONDS));
      return fail(QString("Input %1: \"at\" must be between 0 and %2 (%3 with the time_jump inputs of this run).").arg(i + 1).arg(MAX_SECONDS).arg(MAX_SECONDS + totalSkip, 0, 'f', 0));
    }

  // WP-08 task 37: the contracts between the scripts, checked on the log after the run
  if (request.contains("contracts"))
  {
    const QString problem = Contract::read(request.value("contracts"));
    if (!problem.isEmpty()) return fail(problem);
  }
  // WP-08 task 36: the memory curve, a sample every so many simulated seconds
  double curveStep = 0.0;
  if (request.contains("memory_curve"))
  {
    curveStep = request.value("memory_curve").toDouble(-1.0);
    if (!request.value("memory_curve").isDouble() || !std::isfinite(curveStep) || curveStep < Soak::MIN_STEP || curveStep > MAX_SECONDS + MAX_TOTAL_SKIP)
      return fail(QString("\"memory_curve\" must be the simulated seconds between two samples of every script's memory, from %1 to %2.").arg(Soak::MIN_STEP).arg(MAX_SECONDS));
    // a long run samples less often, so a curve keeps at most Soak::MAX_SAMPLES points
    curveStep = qMax(curveStep, seconds / double(Soak::MAX_SAMPLES - 1));
  }

  // compile every script first: nothing runs unless all compile
  std::vector<std::vector<ScriptEntry>> scripts;
  QJsonArray warnings;
  for (size_t i = 0; i < sources.size(); ++i)
  {
    std::vector<ScriptEntry> entries;
    for (const ScriptSource& source : sources[i])
    {
      const QString cacheKey = QLatin1String(source.slua ? "1" : "0") + source.source;
      if (snapshot && snapshot->d->parses.contains(cacheKey))
      {
        const Snapshot::Data::Parsed& cached = snapshot->d->parses[cacheKey];
        for (const Diagnostic& d : cached.warnings)
        {
          QJsonObject w{{"line", d.line}, {"column", d.column}, {"message", d.message}};
          if (several) w["object"] = specs[i].name;
          if (severalScripts[i]) w["script"] = source.name;
          warnings.append(w);
        }
        ScriptEntry entry;
        entry.name = source.name;
        entry.link = source.link;
        entry.running = source.running;
        entry.hasPerms = source.hasPerms;
        entry.perms = source.perms;
        entry.script = cached.script;
        entries.push_back(entry);
        continue;
      }
      Parser::Result parsed = parseScript(source.source, source.slua);
      if (!parsed.ok())
      {
        QJsonObject answer;
        if (!several) answer = fail("The script does not compile, so it was not run. The errors are listed (the same as lsl_check).");
        else if (severalScripts[i])
          answer = fail("The script \"" + source.name + "\" of object \"" + specs[i].name + "\" does not compile, so nothing was run. The errors are listed (the same as lsl_check).");
        else
          answer = fail("The script of object \"" + specs[i].name + "\" does not compile, so nothing was run. The errors are listed (the same as lsl_check).");
        if (several) answer["object"] = specs[i].name;
        if (severalScripts[i]) answer["script"] = source.name;
        answer["errors"] = diagnostics(parsed.errors);
        return answer;
      }
      for (const Diagnostic& d : parsed.warnings)
      {
        QJsonObject w{{"line", d.line}, {"column", d.column}, {"message", d.message}};
        if (several) w["object"] = specs[i].name;
        if (severalScripts[i]) w["script"] = source.name;
        warnings.append(w);
      }
      ScriptEntry entry;
      entry.name = source.name;
      entry.link = source.link;
      entry.running = source.running;
      entry.hasPerms = source.hasPerms;
      entry.perms = source.perms;
      entry.script = std::shared_ptr<const Script>(std::move(parsed.script));
      if (snapshot) snapshot->d->parses.insert(cacheKey, Snapshot::Data::Parsed{entry.script, parsed.warnings});
      entries.push_back(entry);
    }
    scripts.push_back(entries);
  }

  std::unique_ptr<RlvState> ownState;
  if (!rlv || taking) ownState.reset(new RlvState);
  // taking a snapshot: the world keeps an RLV state of its own, in the caller's dialect
  if (taking && rlv) ownState->setMode(rlv->mode());
  RlvState& state = rlv && !taking ? *rlv : *ownState;
  // a change of dialect clears what is held, as the Viewer rules switch does
  if (hasRlvMode) state.setMode(rlvMode);
  if (!keepRlv) state.reset();
  std::unique_ptr<Sandbox> sandbox(new Sandbox(state, several));
  for (size_t i = 0; i < specs.size(); ++i)
  {
    const QString problem = severalScripts[i] ? sandbox->addObject(specs[i], scripts[i], scriptLimits) : sandbox->addObject(specs[i], scripts[i].front().script, scriptLimits);
    if (!problem.isEmpty()) return fail(QString("Object %1: ").arg(i + 1) + problem);
  }
  for (size_t i = 0; i < avatars.size(); ++i)
  {
    const QString problem = sandbox->addAvatar(avatars[i]);
    if (!problem.isEmpty()) return fail(QString("Avatar %1: ").arg(i + 1) + problem);
  }
  if (hasShared)
  {
    QMap<QString, QString> keyByName;
    for (const QJsonValue& v : sandbox->objectsJson())
    {
      const QJsonObject o = v.toObject();
      if (!keyByName.contains(o.value("name").toString())) keyByName.insert(o.value("name").toString(), o.value("key").toString());
    }
    resolveItemObjects(sharedRoot, keyByName);
    const QString problem = state.setSharedFolders(sharedRoot);
    if (!problem.isEmpty()) return fail(problem);
  }
  else if (!keepRlv) state.clearSharedFolders();
  sandbox->setHttpReplies(http);
  sandbox->setTransfers(transfers);
  sandbox->setAnswers(AnswerKind::Permission, permissions);
  sandbox->setAnswers(AnswerKind::Rlv, rlvReplies);
  sandbox->setAnswers(AnswerKind::Dataserver, dataserverReplies);
  sandbox->setRegion(region);
  sandbox->setExperience(experience);
  sandbox->setEstate(estate);
  sandbox->setRunOrder(order, seed);
  sandbox->setSettleStartup(settle);
  sandbox->setLogLimit(logLimit);
  {
    // start delays, slot by slot: the objects in order, each object's scripts in order
    int slot = 0;
    for (const std::vector<ScriptSource>& list : sources)
      for (const ScriptSource& source : list) sandbox->setStartDelay(slot++, source.startDelay);
  }
  {
    // the L$ balances: on when the owner's or any avatar's balance is given
    MoneyBook book;
    if (request.contains("balance"))
    {
      qint64 owner = 0;
      QString problem;
      if (!readBalance(request.value("balance"), owner, problem)) return fail(problem);
      book.balances.insert(Sandbox::OWNER_KEY, owner);
    }
    sandbox->setMoney(book);   // adds the avatars' balances (their keys are known once they are added)
  }
  if (relayOn) sandbox->setRelay(relay);
  if (taking)
  {
    // WP-08 task 39: the world runs to the snapshot's time once and is kept
    const int objects = sandbox->objectCount(), scriptsBuilt = sandbox->scriptCount();
    for (const SandboxInput& in : inputs) sandbox->addInput(in);
    sandbox->setEnd(snapshot->until());
    sandbox->start();
    sandbox->runUntil(snapshot->until(), false);
    QString why;
    if (sandbox->objectCount() != objects || sandbox->scriptCount() != scriptsBuilt)
      why = "an object was rezzed, copied or linked, or a script loaded, before the menu opened";
    else if (sandbox->waitingEvents() > 0)
      why = QString("the scripts were still busy at t=%1 (events waiting)").arg(snapshot->until());
    else
      sandbox->canBeSnapshot(why);
    if (!why.isEmpty())
    {
      snapshot->m_problem = why;
      return QJsonObject{{"ok", true}, {"snapshot", false}, {"reason", why}};
    }
    snapshot->d->rlv = std::move(ownState);
    snapshot->d->boot = std::move(sandbox);
    return QJsonObject{{"ok", true}, {"snapshot", true}};
  }
  bool restored = false;
  if (snapshot)
  {
    QString why;
    restored = sandbox->restoreFrom(*snapshot->d->boot, why);
    if (!restored) return fail("the world snapshot does not fit this run: " + why);
    // what the boot delivered is not delivered again
    for (const SandboxInput& in : inputs)
      if (in.at > snapshot->until()) sandbox->addInput(in);
  }
  else
    for (const SandboxInput& in : inputs) sandbox->addInput(in);
  sandbox->setEnd(seconds);   // 8 Dec 2026: the state_entry events of start() already stop at the end too
  if (!restored) sandbox->start();
  Soak::Recorder curve;
  if (curveStep > 0.0)
  {
    curve.sample(*sandbox, 0.0);
    for (int i = 1; double(i) * curveStep < seconds - 1e-9; ++i)
    {
      sandbox->runUntil(double(i) * curveStep);
      curve.sample(*sandbox, double(i) * curveStep);
    }
  }
  sandbox->runUntil(seconds);
  if (curveStep > 0.0) curve.sample(*sandbox, seconds);

  QJsonObject answer{{"ok", true}, {"log", sandbox->log()}, {"log_truncated", sandbox->truncated()}};
  addLogCut(answer, *sandbox);
  if (sandbox->money().on) answer["balances"] = sandbox->balancesJson();
  {
    const QJsonArray inventories = sandbox->inventoriesJson();   // WP-09 parts 2 to 4: what the avatars hold
    if (!inventories.isEmpty()) answer["inventories"] = inventories;
  }
  if (!several)
  {
    const Interpreter& interp = sandbox->interpreter(0);
    answer["stopped"] = interp.stopped();
    answer["state"] = interp.currentState();
    answer["time"] = rounded(interp.now());
    answer["steps"] = double(interp.steps());
    answer["open_listens"] = interp.openListens();
    answer["timer"] = interp.timerInterval();
    if (interp.stopped()) answer["stop_reason"] = interp.stopReason();
  }
  else
  {
    answer["stopped"] = sandbox->allStopped();
    answer["time"] = rounded(sandbox->now());
  }
  addWaitingAnswer(answer, *sandbox);
  answer["objects"] = sandbox->objectsJson();
  addMemoryAnswer(answer, *sandbox);
  if (!sandbox->lastDialog().isEmpty()) answer["dialog"] = sandbox->lastDialog();
  // A rezzed object the avatar owns may send RLV (Firestorm's RLVa takes it, and the project owner chose to follow
  // that on 4 Dec 2026); an object someone else owns needs a relay the avatar wears. The sandbox runs the lines and
  // warns once per rezzed object. Only with "objects": a single "source" has no "attached" and stands in for a
  // worn object.
  if (several)
  {
    QSet<QString> sent;
    for (const QJsonValue& v : sandbox->log())
      if (v.toObject().value("type").toString() == QLatin1String("rlv_command")) sent.insert(v.toObject().value("object").toString());
    for (const QJsonValue& v : answer.value("objects").toArray())
    {
      const QJsonObject o = v.toObject();
      // the log names the object by its name when the run has several objects, else by its key
      if (o.value("attached").toInt() > 0 || (!sent.contains(o.value("key").toString()) && !sent.contains(o.value("name").toString()))) continue;
      QJsonObject w{{"code", "rlv-rezzed"},
                    {"message", "Object \"" + o.value("name").toString() + "\" sent RLV commands while rezzed, not worn. The viewer takes them only "
                                "because the avatar owns the object and is in the same region. A trap or furniture that someone else owns cannot "
                                "reach the viewer: it needs a relay the avatar wears."}};
      if (several) w["object"] = o.value("name").toString();
      warnings.append(w);
    }
  }
  // OpenCollar stress test, 6 Dec 2026 (new warning 2): a script whose open listeners only grew in the run
  for (const QJsonValue& v : sandbox->listenGrowth())
  {
    const QJsonObject g = v.toObject();
    QJsonObject w{{"code", "listen-growing"},
                  {"message", QString("Script \"%1\"%2 opened %3 listeners and closed none in this run (llListenRemove, a reset or a state change). "
                                      "If the number keeps growing, llListen fails at 65 in Second Life: remove the old listener before a new one.")
                                .arg(g.value("script").toString(), several ? " in object \"" + g.value("object").toString() + "\"" : QString())
                                .arg(g.value("open_listens").toInt())}};
    if (several) w["object"] = g.value("object").toString();
    warnings.append(w);
  }
  // item 5 of the sandbox gap list: chat Second Life's throttles dropped (chatthrottle.h), one warning per owner and kind
  for (const auto& [owner, throttle] : sandbox->chatThrottles())
  {
    const QString who = several ? " of the owner " + owner : QString();
    auto add = [&](ChatThrottle::Kind kind, const QString& text) {
      const int n = throttle.droppedCount(kind);
      if (n == 0) return;
      warnings.append(QJsonObject{{"code", "chat-throttled"},
                                  {"message", QString("%1 message%2 dropped, the first at t=%3: %4").arg(n).arg(n == 1 ? " was" : "s were")
                                                .arg(rounded(throttle.firstDrop(kind))).arg(text)}});
    };
    add(ChatThrottle::Kind::Chat, QString("the objects%1 sent more than %2 messages on channel 0 or DEBUG_CHANNEL in %3 seconds, and Second Life "
                                          "drops chat past that. Say less, or use another channel for messages between objects.")
                                    .arg(who).arg(ChatThrottle::CHAT_LIMIT).arg(ChatThrottle::CHAT_WINDOW));
    add(ChatThrottle::Kind::SayTo, QString("the objects%1 sent %2 llRegionSayTo messages on channel 0 to one destination in %3 seconds, so "
                                           "Second Life blocks every llRegionSayTo of the owner in the region, on every channel, until the region "
                                           "restarts. Use another channel, or llOwnerSay for debugging.")
                                     .arg(who).arg(ChatThrottle::SAY_TO_LIMIT).arg(ChatThrottle::SAY_TO_WINDOW));
    add(ChatThrottle::Kind::Im, QString("the objects%1 sent more than %2 instant messages in half an hour, and Second Life drops the rest.")
                                  .arg(who).arg(ChatThrottle::IM_LIMIT));
  }
  if (request.contains("contracts"))
    for (const QJsonValue& v : Contract::check(request.value("contracts"), sandbox->log())) warnings.append(v);
  if (curveStep > 0.0)
  {
    answer["memory_curve"] = curve.curves();
    for (const QJsonValue& v : curve.findings()) warnings.append(v);
  }
  if (!chaosReport.isEmpty()) answer["chaos"] = chaosReport;
  if (request.contains("timing")) answer["timing"] = sandbox->region().timing.describe(seconds);
  answer["warnings"] = warnings;
  addExperienceAnswer(answer, *sandbox);
  // only when the request gave "order", so an answer without it is the same as before
  if (request.contains("order"))
  {
    QJsonObject used{{"mode", request.value("order").toString()}, {"scripts", QJsonArray::fromStringList(sandbox->runOrderNames())}};
    if (order == RunOrder::Shuffle) used["seed"] = double(seed);
    answer["order"] = used;
  }
  answer["rlv"] = rlvAnswer(*sandbox, state);
  if (sandbox->hasAvatarViewers()) answer["rlv_avatars"] = sandbox->avatarRlvJson();
  if (sandbox->hasAvatarViewers()) answer["rlv_avatars"] = sandbox->avatarRlvJson();
  if (sandbox->relay()) answer["relay"] = sandbox->relay()->toJson();
  answer["note"] = "A sandbox with a simulated clock, not Second Life: test the final script in Second Life too.";
  // keep the world for lsl_event (only with the shared RLV state, which outlives it)
  if (session && rlv) session->set(std::move(sandbox));
  return answer;
}

QJsonObject event(const QJsonObject& request, Session* session)
{
  Sandbox* sandbox = session ? session->sandbox() : nullptr;
  static const QStringList known = {"command", "type", "object", "channel", "kind", "name", "id", "text", "button", "point", "link", "hold", "with", "face", "st", "uv", "normal", "binormal", "touch_pos", "change", "levels", "edges",
                                    "amount", "url", "method", "body", "headers", "address", "subject", "idata", "channel_key", "seconds", "phase", "pos", "tnum", "targetpos", "ourpos", "dt", "item", "item_type", "position", "key", "value", "damage", "damage_type", "mode", "buttons", "axes", "skip", "to", "region", "pause", "teleport", "offline", "detach_event", "name_wait"};
  SandboxInput in;
  const QString problem = readInput(request, known, QString(), in);
  if (!problem.isEmpty())
  {
    QString message = problem;
    if (message.startsWith("unknown field")) message = "Unknown option" + message.mid(13);
    message[0] = message[0].toUpper();
    return fail(message);
  }
  if (!request.contains("type"))
    return fail("Missing \"type\": chat, touch, dialog, attach, detach, changed, sit, stand, control, money, http_request, email, remote_data, collision, land_collision, "
                "moving, at_target, not_at_target, step, drop, experience, relay_release, relay_ping, damage, game_control, time_jump, take or rez.");
  double seconds = DEFAULT_EVENT_SECONDS;
  if (request.contains("seconds"))
  {
    if (!request.value("seconds").isDouble()) return fail("\"seconds\" must be a number.");
    seconds = request.value("seconds").toDouble();
    if (!std::isfinite(seconds) || seconds < 0 || seconds > MAX_SECONDS)
      return fail(QString("\"seconds\" must be between 0 and %1 (simulated seconds).").arg(MAX_SECONDS));
  }
  // a held touch without "seconds" runs on until it is let go, so its touch_end is in this answer
  else if (in.hold > seconds) seconds = in.hold;
  // a time jump moves the clock by its skip first: the seconds count from where it lands (the run stops at its end since
  // 8 Dec 2026, so the timer that fell due in the jump still fires in this answer)
  if (in.type == "time_jump") seconds += in.skip;
  if (!sandbox) return fail("There is no running world to send the event to. Start one with lsl_run first (with \"source\" or \"objects\").");
  if (!in.object.isEmpty() && sandbox->indexOf(in.object) < 0)
    return fail("There is no object named \"" + clip(in.object, 63) + "\" in the world of the last lsl_run.");
  if (in.link > 0)
  {
    const int prims = sandbox->prims(in.object.isEmpty() ? 0 : sandbox->indexOf(in.object));
    if (in.link > prims) return fail(QString("The object has %1 prim(s); there is no link %2.").arg(prims).arg(in.link));
  }
  if (sandbox->allStopped()) return fail("Every script in the world of the last lsl_run has stopped; run lsl_run again.");

  sandbox->newCommand();
  in.at = sandbox->now();
  sandbox->addInput(in);
  sandbox->runUntil(sandbox->now() + seconds);

  QJsonObject answer{{"ok", true}, {"log", sandbox->log()}, {"log_truncated", sandbox->truncated()},
                     {"stopped", sandbox->allStopped()}, {"time", rounded(sandbox->now())}, {"objects", sandbox->objectsJson()}};
  addLogCut(answer, *sandbox);
  addWaitingAnswer(answer, *sandbox);
  if (sandbox->money().on) answer["balances"] = sandbox->balancesJson();
  {
    const QJsonArray inventories = sandbox->inventoriesJson();   // WP-09 parts 2 to 4: what the avatars hold
    if (!inventories.isEmpty()) answer["inventories"] = inventories;
  }
  if (!sandbox->lastDialog().isEmpty()) answer["dialog"] = sandbox->lastDialog();
  addExperienceAnswer(answer, *sandbox);
  addMemoryAnswer(answer, *sandbox);
  answer["rlv"] = rlvAnswer(*sandbox, sandbox->rlv());
  if (sandbox->hasAvatarViewers()) answer["rlv_avatars"] = sandbox->avatarRlvJson();
  if (sandbox->relay()) answer["relay"] = sandbox->relay()->toJson();
  answer["note"] = "A sandbox with a simulated clock, not Second Life: test the final script in Second Life too.";
  session->notify();
  return answer;
}

}
}
