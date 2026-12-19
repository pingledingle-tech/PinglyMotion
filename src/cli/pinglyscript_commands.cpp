/*
 * PinglyMotion - the pinglyscript command-line tool: the commands crawl (WP-29, the menu crawler), compare (OpenCollar
 * stress test, 6 Dec 2026) and capabilities
 *
 * Moved out of cli/pinglyscript.cpp when that file passed about 1200 lines (code review of 8 Dec 2026; docs/DEV.md); the
 * helpers they use are declared in cli/pinglyscript_internal.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

#include "cli/pinglyscript_internal.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/crawl.h"
#include "sl_verified.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/lint.h"
#include "scriptlab/lua/sluascript.h"
#include "scriptlab/rlvbehaviours.h"

namespace pscli
{
  // --entry: a JSON input object, "touch" or "touch:<object>"
  QString readEntry(const QString& text, QJsonArray& entry)
  {
    if (text == QLatin1String("touch")) { entry = QJsonArray{QJsonObject{{"type", "touch"}}}; return QString(); }
    if (text.startsWith(QLatin1String("touch:")) && text.size() > 6)
    {
      entry = QJsonArray{QJsonObject{{"type", "touch"}, {"object", text.mid(6)}}};
      return QString();
    }
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (doc.isObject()) { entry = QJsonArray{doc.object()}; return QString(); }
    if (doc.isArray()) { entry = doc.array(); return QString(); }
    return QStringLiteral("--entry must be touch, touch:<object name> or an input as JSON, such as {\"type\":\"chat\",\"channel\":5,\"text\":\"menu\"}.");
  }

  int commandCrawl(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--test", "--mode", "--language", "--entry", "--textbox", "--max-runs"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.size() > 1) return usageError(QStringLiteral("crawl takes one script; give several in the test file's \"objects\"."));
    if (o.files.isEmpty() && o.test.isEmpty()) return usageError(QStringLiteral("crawl needs a .lsl file, or --test with a test file that has \"objects\"."));
    const QString testName = o.test.isEmpty() ? QString() : displayName(o.test);
    const QString name = testName.isEmpty() ? displayName(o.files.first()) : testName;
    QVector<Finding> findings;
    auto stop = [&](const QString& code, const QString& message) {
      findings.push_back({name, 0, 0, "error", code, message});
      if (o.json)
      {
        QJsonArray list;
        for (const Finding& f : findings) list.append(findingJson(f));
        printJson(QJsonObject{{"command", "crawl"}, {"level", LEVEL_SYNTAX}, {"passed", false}, {"simulation", QString::fromLatin1(SIMULATION_NOTE)}, {"findings", list}});
      }
      else
      {
        for (const Finding& f : findings) print(findingLine(f));
        print(QStringLiteral("RESULT crawl: FAIL (not run, 1 error) [%1]").arg(LEVEL_SYNTAX));
      }
      return 1;
    };

    QJsonObject request;
    if (!o.test.isEmpty())
    {
      QString text;
      const QString problem = readText(o.test, MAX_TEST_FILE_BYTES, text);
      if (!problem.isEmpty()) return usageError(testName + QStringLiteral(": ") + problem);
      const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
      if (!doc.isObject()) return stop(QStringLiteral("test-file"), QStringLiteral("The test file must be one JSON object."));
      request = doc.object();
      // a run test file can be crawled as it is: what only run reads is left out
      for (const char* key : {"note", "expect", "log_types", "rlv"}) request.remove(key);
      {
        const QString why = takeTestMode(request, o);
        if (!why.isEmpty()) return stop(QStringLiteral("test-file"), why);
      }
      for (const char* key : {"command", "source"})
        if (request.contains(key))
          return stop(QStringLiteral("test-file"), QStringLiteral("The test file cannot give \"%1\"; the script comes from the command line or \"objects\".").arg(key));
      if (request.contains("objects") && !o.files.isEmpty())
        return usageError(QStringLiteral("give either a .lsl file or a test file with \"objects\", not both."));
      if (request.contains("objects") || request.contains("inventory"))
      {
        const QString fileProblem = loadObjectFiles(request, QFileInfo(o.test == QLatin1String("-") ? QStringLiteral(".") : o.test).dir());
        if (!fileProblem.isEmpty()) return stop(QStringLiteral("test-file"), fileProblem);
      }
      if (!request.contains("objects") && o.files.isEmpty()) return usageError(QStringLiteral("the test file has no \"objects\", so give the .lsl file to crawl."));
    }
    if (!o.files.isEmpty())
    {
      QString source;
      const QString problem = readText(o.files.first(), lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
      if (!problem.isEmpty()) return stop(QStringLiteral("file"), problem);
      request["source"] = source;
      if (isSlua(o, o.files.first())) request["language"] = QStringLiteral("slua");
    }
    if (!o.entry.isEmpty())
    {
      QJsonArray entry;
      const QString problem = readEntry(o.entry, entry);
      if (!problem.isEmpty()) return usageError(problem);
      request["entry"] = entry;
    }
    if (!request.contains("entry")) request["entry"] = QJsonArray{QJsonObject{{"type", "touch"}}};
    if (!o.textBox.isEmpty())
    {
      QJsonArray rules = request.value("textbox").toArray();
      for (const QString& rule : o.textBox)
        rules.append(QJsonObject{{"prompt", rule.section(QLatin1Char('='), 0, 0)}, {"text", rule.section(QLatin1Char('='), 1)}});
      request["textbox"] = rules;
    }
    if (o.maxRuns > 0) request["max_runs"] = o.maxRuns;

    const QJsonObject answer = lsl::Crawl::crawl(request, o.mode);
    if (!answer.value("ok").toBool())
    {
      const QJsonArray errors = answer.value("errors").toArray();
      if (errors.isEmpty()) return stop(QStringLiteral("run"), answer.value("error").toString());
      for (const QJsonValue& v : errors)
      {
        const QJsonObject d = v.toObject();
        findings.push_back({d.contains("object") ? QStringLiteral("%1 (object %2)").arg(name, d.value("object").toString()) : name, d.value("line").toInt(),
                            d.value("column").toInt(), "error", "compile", d.value("message").toString()});
      }
      return stop(QStringLiteral("run"), QStringLiteral("The scripts do not compile, so nothing was pressed."));
    }
    for (const QJsonValue& v : answer.value("findings").toArray())
    {
      const QJsonObject f = v.toObject();
      findings.push_back({name, 0, 0, f.value("severity").toString(), f.value("code").toString(),
                          f.value("message").toString() + (f.value("code").toString() == QLatin1String("crawl-incomplete") ? QString() : QStringLiteral(" At: ") + f.value("where").toString())});
    }
    const int errors = count(findings, "error"), warnings = count(findings, "warning");
    const QJsonArray dialogs = answer.value("dialogs").toArray();
    const bool passed = errors == 0;
    if (o.json)
    {
      QJsonArray list;
      const QJsonArray raw = answer.value("findings").toArray();
      for (int i = 0; i < findings.size(); ++i)
      {
        QJsonObject f = findingJson(findings.at(i));
        if (i < raw.size()) f["path"] = raw.at(i).toObject().value("path");
        if (i < raw.size() && raw.at(i).toObject().contains("run_path")) f["run_path"] = raw.at(i).toObject().value("run_path");
        list.append(f);
      }
      printJson(QJsonObject{{"command", "crawl"}, {"level", LEVEL_SIMULATED}, {"passed", passed}, {"simulation", QString::fromLatin1(SIMULATION_NOTE)},
                            {"findings", list}, {"dialogs", dialogs}, {"coverage", answer.value("coverage")}, {"runs", answer.value("runs")}, {"complete", answer.value("complete")},
                            {"snapshot", answer.value("snapshot")}});
    }
    else
    {
      print(QString::fromLatin1(SIMULATION_NOTE));
      for (const QJsonValue& v : dialogs)
      {
        const QJsonObject d = v.toObject();
        QStringList buttons;
        for (const QJsonValue& b : d.value("buttons").toArray()) buttons << b.toString();
        print(QStringLiteral("DIALOG %1: %2%3 [%4]").arg(d.value("where").toString(), d.contains("object") ? d.value("object").toString() + QStringLiteral(": ") : QString(),
                                                        compact(d.value("message")), d.value("text_box").toBool() ? QStringLiteral("text box") : buttons.join(QStringLiteral(", "))));
      }
      for (const Finding& f : findings) print(findingLine(f));
      // crawler 2.0: which buttons were not pressed, and how many were
      int notPressedLines = 0, notPressedMore = 0;
      for (const QJsonValue& v : dialogs)
      {
        const QJsonObject d = v.toObject();
        QStringList left;
        for (const QJsonValue& b : d.value("not_pressed").toArray()) left << b.toString();
        if (d.value("text_box").toBool() && !d.value("answered").toBool()) left << QStringLiteral("[text box]");
        if (left.isEmpty()) continue;
        if (notPressedLines++ < 20) print(QStringLiteral("NOT PRESSED %1: %2").arg(d.value("where").toString(), left.join(QStringLiteral(", "))));
        else ++notPressedMore;
      }
      if (notPressedMore > 0) print(QStringLiteral("NOT PRESSED: %1 more (--json lists them all)").arg(plural(notPressedMore, "dialog")));
      const QJsonObject buttons = answer.value("coverage").toObject().value("buttons").toObject();
      // WP-08 task 39: whether the world started once (the snapshot) or for every run
      const QJsonObject snap = answer.value("snapshot").toObject();
      if (snap.value("used").toBool())
        print(QStringLiteral("SNAPSHOT crawl: the world started once and each run began from a copy at t=%1 (checked against %2 fresh runs)")
                .arg(snap.value("until").toDouble()).arg(snap.value("checked_runs").toInt()));
      else
        print(QStringLiteral("SNAPSHOT crawl: not used, the world started for every run: %1").arg(snap.value("reason").toString()));
      const int skippedButtons = buttons.value("skipped").toInt();
      print(QStringLiteral("COVERAGE crawl: %1 of %2 pressed (%3 %)%4")
              .arg(buttons.value("pressed").toInt()).arg(plural(buttons.value("total").toInt(), "button")).arg(buttons.value("percent").toInt())
              .arg(skippedButtons > 0 ? QStringLiteral(", %1 left out (\"skip\")").arg(skippedButtons) : QString()));
      print(QStringLiteral("RESULT crawl: %1 (%2, %3, %4, %5%6) [%7]")
              .arg(passed ? "PASS" : "FAIL", plural(int(dialogs.size()), "dialog"), plural(answer.value("runs").toInt(), "run"), plural(errors, "error"), plural(warnings, "warning"),
                   answer.value("complete").toBool() ? QString() : QStringLiteral(", incomplete"), LEVEL_SIMULATED));
    }
    return passed ? 0 : 1;
  }

  // ---- compare: two versions side by side (OpenCollar stress test, 6 Dec 2026, new item 4) ----

  // the numbers compare shows for one run (the --json answer of run)
  QJsonObject compareNumbers(const QJsonObject& ran)
  {
    const QJsonObject answer = ran.value("answer").toObject();
    const QJsonArray log = answer.value("log").toArray();
    // the first test input, if any: the start-up is what happens before it (an answer of the RLV viewer is not a
    // test input: OpenCollar test round 2, gap 4, where @versionnew's answer at t=12.5 cut a start-up that ran to t=33)
    double firstInput = -1.0;
    for (const QJsonValue& v : log)
      if (v.toObject().value("type").toString() == QLatin1String("input") && v.toObject().value("from").toString() != QLatin1String("viewer"))
      {
        firstInput = v.toObject().value("t").toDouble();
        break;
      }
    double startup = 0.0;
    int events = 0, chat = 0, links = 0, rlv = 0, dialogs = 0;
    static const QSet<QString> chatTypes = {"say", "shout", "whisper", "region_say", "region_say_to", "owner_say", "instant_message"};
    QHash<QString, double> timerSeconds;   // the last time set by each script ("<object>/<script>")
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      const QString type = e.value("type").toString();
      const double t = e.value("t").toDouble();
      // repeating timers and sensors never end, so they do not make the start-up longer
      const bool repeating = type == QLatin1String("event") && (e.value("name").toString() == QLatin1String("timer") ||
                                                                e.value("name").toString() == QLatin1String("sensor") ||
                                                                e.value("name").toString() == QLatin1String("no_sensor"));
      // a timer set again to the time it already had is a heartbeat, not start-up work (OpenCollar's oc_states
      // sets its 15-second timer again on every tick: OpenCollar test round 2, gap 4)
      bool rearm = false;
      if (type == QLatin1String("timer_set"))
      {
        const QString who = e.value("object").toString() + QLatin1Char('/') + e.value("script").toString();
        const double seconds = e.value("seconds").toDouble();
        rearm = timerSeconds.contains(who) && timerSeconds.value(who) == seconds && seconds > 0.0;
        timerSeconds.insert(who, seconds);
      }
      if ((firstInput < 0.0 || t < firstInput) && !repeating && !rearm && type != QLatin1String("sleep")) startup = qMax(startup, t);
      if (type == QLatin1String("event")) ++events;
      else if (chatTypes.contains(type)) ++chat;
      else if (type == QLatin1String("message_linked")) ++links;
      else if (type == QLatin1String("rlv_command")) ++rlv;
      else if (type == QLatin1String("dialog")) ++dialogs;
    }
    double total = 0.0;
    for (const QJsonValue& m : answer.value("memory").toArray()) total += m.toObject().value("memory_peak").toDouble();
    int errors = 0, warnings = 0;
    for (const QJsonValue& f : ran.value("findings").toArray())
      (f.toObject().value("severity").toString() == QLatin1String("error") ? errors : warnings)++;
    const QJsonObject high = answer.value("memory_highest").toObject();
    return QJsonObject{{"ran", ran.contains("answer")}, {"passed", ran.value("passed").toBool()}, {"startup_seconds", std::round(startup * 1000.0) / 1000.0},
                       {"events", events}, {"chat_lines", chat}, {"link_messages", links}, {"rlv_lines", rlv}, {"dialogs", dialogs},
                       {"scripts", answer.value("memory").toArray().size()}, {"memory_total", total},
                       {"memory_highest", high.isEmpty() ? QJsonValue() : QJsonValue(QString("%1 %2% (%3 bytes)").arg(high.value("script").toString(), compact(high.value("memory_percent")), compact(high.value("memory_peak"))))},
                       {"log_truncated", answer.value("log_truncated").toBool()}, {"errors", errors}, {"warnings", warnings}};
  }

  int commandCompare(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--seconds", "--mode", "--language"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.size() != 2) return usageError(QStringLiteral("compare needs two files: two .lsl scripts or two test files (.json), the old version first."));
    QJsonObject sides[2];
    for (int i = 0; i < 2; ++i)
    {
      const QString& file = o.files.at(i);
      QStringList runArgs{QStringLiteral("--json")};
      if (file.endsWith(QLatin1String(".json"), Qt::CaseInsensitive)) runArgs << QStringLiteral("--test") << file;
      else runArgs << file;
      if (o.seconds >= 0) runArgs << QStringLiteral("--seconds") << QString::number(o.seconds);
      if (o.modeGiven) runArgs << QStringLiteral("--mode") << Rlv::modeName(o.mode);
      if (!o.language.isEmpty()) runArgs << QStringLiteral("--language") << o.language;
      QString text;
      int code = 0;
      {
        QString* before = outputSink;
        outputSink = &text;
        code = commandRun(runArgs);
        outputSink = before;
      }
      const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
      if (code == 2 || !doc.isObject()) return usageError(displayName(file) + QStringLiteral(": ") + text.trimmed().left(300));
      sides[i] = compareNumbers(doc.object());
    }
    const QString a = displayName(o.files.at(0)), b = displayName(o.files.at(1));
    const bool ran = sides[0].value("ran").toBool() && sides[1].value("ran").toBool();
    static const QStringList rows = {"startup_seconds", "events", "chat_lines", "link_messages", "rlv_lines", "dialogs", "scripts", "memory_total", "memory_highest", "errors", "warnings"};
    if (o.json)
    {
      printJson(QJsonObject{{"command", "compare"}, {"level", LEVEL_SIMULATED}, {"simulation", QString::fromLatin1(SIMULATION_NOTE)},
                            {"old", QJsonObject{{"file", a}, {"numbers", sides[0]}}}, {"new", QJsonObject{{"file", b}, {"numbers", sides[1]}}}, {"ran", ran}});
    }
    else
    {
      print(QString::fromLatin1(SIMULATION_NOTE));
      print(QStringLiteral("COMPARE old=%1 new=%2").arg(a, b));
      for (const QString& row : rows)
      {
        auto shown = [](const QJsonValue& v) { return v.isString() ? v.toString() : compact(v); };
        const QString left = shown(sides[0].value(row)), right = shown(sides[1].value(row));
        QString change;
        if (sides[0].value(row).isDouble() && sides[1].value(row).isDouble())
        {
          const double d = sides[1].value(row).toDouble() - sides[0].value(row).toDouble();
          change = d == 0.0 ? QStringLiteral(" (same)") : QStringLiteral(" (%1%2)").arg(d > 0 ? "+" : "").arg(compact(QJsonValue(std::round(d * 1000.0) / 1000.0)));
        }
        print(QStringLiteral("COMPARE %1: %2 | %3%4").arg(row, left.isEmpty() ? QStringLiteral("-") : left, right.isEmpty() ? QStringLiteral("-") : right, change));
      }
      for (int i = 0; i < 2; ++i)
        if (sides[i].value("log_truncated").toBool()) print(QStringLiteral("NOTE %1: the log was cut, so the counts are too low; give a shorter \"seconds\".").arg(i == 0 ? a : b));
      print(QStringLiteral("RESULT compare: %1 [%2]").arg(ran ? QStringLiteral("both ran") : QStringLiteral("a version did not run (see errors)"), LEVEL_SIMULATED));
    }
    return ran ? 0 : 1;
  }

  // ---- capabilities: what this build can do, for a tool that calls it (job 2 of the plan) ----

  int commandCapabilities(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (!o.files.isEmpty()) return usageError(QStringLiteral("capabilities takes no file."));
    const int total = lsl::Builtins::functionCount();
    const int running = lsl::Builtins::supportedFunctions().size();
    const QStringList codes = {"compile", "not-simulated", "rlv-syntax", "rlv-unknown", "rlv-param", "rlv-option", "rlv-no-key", "rlv-refused", "rlv-line-limit", "listen-growing", "runtime-error",
                               "runtime-limit", "runtime-unsupported", "memory-near-limit", "expect-failed", "input-rejected", "test-file", "scenario-file",
                               "scenario-empty", "scenario-not-run", "step-skipped", "file", "run",
                               "no-dialog", "dialog-no-close", "dialog-no-back", "button-silent", "blank-slot", "crawl-incomplete",
                               // wave 2 of the test platform (WP-08 tasks 36-37)
                               "contract-broken", "contract-unused", "memory-growing", "listens-growing", "suite-chaos",
                               "relay-no-version", "relay-no-implversion", "relay-silent", "relay-ok-not-applied", "relay-ko-but-applied",
                               "relay-bad-reply", "relay-ok-to-garbage", "relay-wrong-target", "relay-release-kept", "relay-no-release-answer",
                               "obeys-stranger", "obeys-name"};
    // WP-08 task 38: what a person recorded in real Second Life, counted from reference/ by tools/gen_sl_verified.py
    QJsonArray slSources;
    int slLsl = 0, slRlv = 0, slDifferences = 0;
    for (const slverified::Source& s : slverified::SOURCES)
    {
      slSources.append(QJsonObject{{"kind", s.kind}, {"file", s.file}, {"viewer", s.viewer}, {"date", s.date}, {"answers", s.answers}, {"differences", s.differences}});
      (QLatin1String(s.kind) == QLatin1String("lsl") ? slLsl : slRlv) += s.answers;
      slDifferences += s.differences;
    }
    QStringList keys = lsl::Expect::keys();
    keys.removeAll(QStringLiteral("note"));
    QJsonObject answer{
      {"simulation", QString::fromLatin1(SIMULATION_NOTE)},
      {"commands", QJsonArray{"check", "run", "rlv", "scenario", "crawl", "compare", "suite", "cover", "mutate", "states", "relay-check", "stranger", "capabilities", "version", "help"}},
      {"codes", QJsonArray::fromStringList(codes)},
      {"lint_ids", QJsonArray::fromStringList(lsl::Lint::ids())},
      {"expect_keys", QJsonArray::fromStringList(keys)},
      {"rlv_modes", QJsonArray{"rlva", "rlv"}},
      {"levels", QJsonArray{LEVEL_SYNTAX, LEVEL_SOURCE, LEVEL_SIMULATED}},
      // a run's own answers are never checked in Second Life; only the recorded answers below were compared there
      {"live_verified", false},
      {"verified_in_sl", QJsonObject{{"lsl_answers", slLsl}, {"rlv_answers", slRlv}, {"known_differences", slDifferences},
                                     {"measured_by_others", slverified::OTHERS_MEASURED}, {"sources", slSources},
                                     {"note", "Only these recorded answers were compared with Second Life; everything else is simulated."}}},
      {"lsl_functions", QJsonObject{{"total", total}, {"run_in_sandbox", running}, {"not_yet", total - running}}},
      {"lsl_events", lsl::Builtins::eventCount()},
      // WP-20: SLua scripts are checked and run when the build has Linden Lab's engine
      {"slua", lsl::Slua::available()},
      {"slua_engine", lsl::Slua::engineCommit()},
      {"slua_lint_ids", QJsonArray::fromStringList(lsl::Slua::available() ? lsl::Slua::lintIds() : QStringList())},
      {"languages", lsl::Slua::available() ? QJsonArray{"lsl", "slua"} : QJsonArray{"lsl"}},
    };
    const QJsonObject version = versionInfo();
    for (auto it = version.begin(); it != version.end(); ++it) answer.insert(it.key(), it.value());
    if (o.json) printJson(answer);
    else
    {
      print(versionLines());
      print(QString::fromLatin1(SIMULATION_NOTE));
      print(QStringLiteral("LSL functions: %1 of %2 run in the sandbox; the others stop a run with runtime-unsupported.").arg(running).arg(total));
      print(QStringLiteral("Levels: %1 (check), %2 (rlv), %3 (run, scenario).").arg(LEVEL_SYNTAX, LEVEL_SOURCE, LEVEL_SIMULATED));
      print(QStringLiteral("Compared with Second Life: %1 LSL and %2 RLV answers recorded in Firestorm and Kokua (%3 known differences, see reference/); "
                           "%4 more answers measured by others. Everything else is simulated, and no run of yours is checked in Second Life.")
              .arg(slLsl).arg(slRlv).arg(slDifferences).arg(slverified::OTHERS_MEASURED));
      print(QStringLiteral("Codes: ") + codes.join(QStringLiteral(", ")) + QStringLiteral(", and the lint ids: ") + lsl::Lint::ids().join(QStringLiteral(", ")) + QStringLiteral("."));
      print(QStringLiteral("Expect keys: ") + keys.join(QStringLiteral(", ")) + QStringLiteral("."));
      if (lsl::Slua::available())
        print(QStringLiteral("SLua: .luau and .slua files are checked and run (Linden Lab's SLua engine, commit %1). SLua lint ids: %2.")
                .arg(lsl::Slua::engineCommit().left(12), lsl::Slua::lintIds().join(QStringLiteral(", "))));
      else
        print(QStringLiteral("SLua: not in this build (made without the SLua engine)."));
    }
    return 0;
  }
} // namespace pscli
