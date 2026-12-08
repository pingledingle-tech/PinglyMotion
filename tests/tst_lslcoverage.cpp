/*
 * PinglyMotion - tests: code coverage, mutants and the state graph of LSL scripts
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 item 31): src/scriptlab/lsl/coverage.h,
 * mutate.h, stategraph.h and the commands pinglyscript cover, mutate and states (src/cli/cover_cmd.h) on the door
 * in tests/pinglyscript/cover_*.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "cli/cover_cmd.h"
#include "scriptlab/lsl/ast.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/coverage.h"
#include "scriptlab/lsl/mutate.h"
#include "scriptlab/lsl/parser.h"
#include "scriptlab/lsl/stategraph.h"

using namespace lsl;

class LslCoverageTest : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void mapListsWhatToReach();
    void untouchedHandlerAndOneWayBranch();
    void runsAddUp();
    void loopBranches();
    void noSinkAfterTheRecorder();
    void stateGraphFromTheTree();
    void stateChangesTaken();
    void mutantsFromTheTree();
    void mutantsCompileAndPickSpreads();
    void coverCommandWeakTest();
    void coverCommandFullTestAndMin();
    void coverCommandJson();
    void mutateCommandFindsSurvivors();
    void mutateCommandRefusesFailingTests();
    void statesCommand();
    void commandLineMistakes();

  private:
    static QString data(const QString& name) { return QStringLiteral(PINGLYMOTION_COVER_DATA "/cover_") + name; }
    // runs one script in the sandbox (inputs: touches at the given seconds)
    static void run(const QString& source, const QList<double>& touches, double seconds = 5);
};

namespace
{
  const char* const LIGHT =
    "integer on = FALSE;\n"                       // 1
    "flip()\n"                                    // 2
    "{\n"                                         // 3
    "    on = !on;\n"                             // 4
    "}\n"                                         // 5
    "default\n"                                   // 6
    "{\n"                                         // 7
    "    state_entry()\n"                         // 8
    "    {\n"                                     // 9
    "        llOwnerSay(\"ready\");\n"            // 10
    "    }\n"                                     // 11
    "    touch_start(integer n)\n"                // 12
    "    {\n"                                     // 13
    "        flip();\n"                           // 14
    "        if (on) llOwnerSay(\"on\");\n"       // 15
    "        else llOwnerSay(\"off\");\n"         // 16
    "    }\n"                                     // 17
    "}\n";                                        // 18

  std::unique_ptr<Script> parse(const QString& source)
  {
    Parser::Result r = Parser::parse(source);
    if (!r.ok()) return nullptr;
    return std::move(r.script);
  }

  QString cli(int (*command)(const QStringList&, QString*), const QStringList& args, int& code)
  {
    QString out;
    code = command(args, &out);
    return out;
  }

  // the line of the text answer that starts with prefix
  QString lineStarting(const QString& text, const QString& prefix)
  {
    for (const QString& l : text.split(QLatin1Char('\n')))
      if (l.startsWith(prefix)) return l;
    return QString();
  }
}

void LslCoverageTest::initTestCase()
{
  QVERIFY2(QDir(QStringLiteral(PINGLYMOTION_COVER_DATA)).exists(), PINGLYMOTION_COVER_DATA);
}

void LslCoverageTest::run(const QString& source, const QList<double>& touches, double seconds)
{
  QJsonArray inputs;
  for (double at : touches) inputs.append(QJsonObject{{"at", at}, {"type", "touch"}});
  QJsonObject request{{"command", "lsl_run"}, {"source", source}, {"seconds", seconds}};
  if (!inputs.isEmpty()) request["inputs"] = inputs;
  const QJsonObject answer = Control::run(request);
  QVERIFY2(answer.value("ok").toBool(true), qPrintable(QString::fromUtf8(QJsonDocument(answer).toJson())));
}

void LslCoverageTest::mapListsWhatToReach()
{
  const auto script = parse(QString::fromLatin1(LIGHT));
  QVERIFY(script);
  const coverage::Map map = coverage::buildMap(*script);
  // statements: on = !on (4), llOwnerSay (10), flip() (14), the if (15), its two calls (15, 16)
  QCOMPARE(int(map.statements.size()), 6);
  QCOMPARE(map.lines, (std::set<int>{4, 10, 14, 15, 16}));
  QCOMPARE(int(map.branches.size()), 1);
  QCOMPARE(map.branches[0].kind, QStringLiteral("if"));
  QCOMPARE(int(map.handlers.size()), 2);
  QCOMPARE(map.handlers[1].name, QStringLiteral("touch_start"));
  QCOMPARE(int(map.functions.size()), 1);
  QCOMPARE(map.states, QStringList{QStringLiteral("default")});
  // the same text gives the same fingerprint, another text another one
  QCOMPARE(coverage::buildMap(*parse(QString::fromLatin1(LIGHT))).fingerprint, map.fingerprint);
  QVERIFY(coverage::buildMap(*parse(QString::fromLatin1(LIGHT) + "\n")).fingerprint == map.fingerprint);
  QVERIFY(coverage::buildMap(*parse(QString::fromLatin1(LIGHT).replace("flip();", "flip(); flip();"))).fingerprint != map.fingerprint);
}

void LslCoverageTest::untouchedHandlerAndOneWayBranch()
{
  const QString source = QString::fromLatin1(LIGHT);
  coverage::Recorder recorder;
  recorder.start();
  run(source, {});
  recorder.stop();
  const coverage::Map map = coverage::buildMap(*parse(source));
  coverage::Report r = coverage::report(map, recorder.hits(map.fingerprint));
  QCOMPARE(r.linesHit, 1);
  QCOMPARE(r.lines, 5);
  QCOMPARE(coverage::lineRanges(r.missedLines), QStringLiteral("4, 14-16"));
  QCOMPARE(r.missedHandlers, QStringList{QStringLiteral("state default, touch_start (line 12)")});
  QCOMPARE(r.missedFunctions, QStringList{QStringLiteral("flip (line 2)")});
  QCOMPARE(r.missedBranches, QStringList{QStringLiteral("line 15: the if never ran")});
  QCOMPARE(r.statesHit, 1);

  // one touch: the light goes on, the else never runs
  coverage::Recorder second;
  second.start();
  run(source, {1.0});
  second.stop();
  r = coverage::report(map, second.hits(map.fingerprint));
  QCOMPARE(r.linesHit, 4);
  QCOMPARE(coverage::lineRanges(r.missedLines), QStringLiteral("16"));
  QCOMPARE(r.missedBranches, QStringList{QStringLiteral("line 15: the if was never false")});
  QCOMPARE(r.branchesHit, 1);
  QCOMPARE(r.branches, 2);
  QVERIFY(r.missedHandlers.isEmpty());
  QCOMPARE(coverage::percent(r.linesHit, r.lines), QStringLiteral("80.0"));
}

void LslCoverageTest::runsAddUp()
{
  const QString source = QString::fromLatin1(LIGHT);
  coverage::Recorder recorder;
  recorder.start();
  run(source, {1.0});
  recorder.forgetScripts();
  run(source, {1.0, 2.0});
  recorder.stop();
  const coverage::Map map = coverage::buildMap(*parse(source));
  const coverage::Hits& hits = recorder.hits(map.fingerprint);
  const coverage::Report r = coverage::report(map, hits);
  QCOMPARE(r.linesHit, r.lines);
  QCOMPARE(r.branchesHit, 2);
  // three touches in all ran flip() three times
  QCOMPARE(hits.statements.at(coverage::placeKey(14, 9)), qint64(3));
  QCOMPARE(hits.branches.at(coverage::placeKey(15, 9)).first, qint64(2));
  QCOMPARE(hits.branches.at(coverage::placeKey(15, 9)).second, qint64(1));
}

void LslCoverageTest::loopBranches()
{
  const QString source = QStringLiteral(
    "default\n{\n    state_entry()\n    {\n        integer i;\n"
    "        for (i = 0; i < 3; i++) llOwnerSay((string)i);\n"
    "        while (i > 10) i--;\n"
    "        do { i--; } while (i > 0);\n    }\n}\n");
  coverage::Recorder recorder;
  recorder.start();
  run(source, {});
  recorder.stop();
  const coverage::Map map = coverage::buildMap(*parse(source));
  const coverage::Report r = coverage::report(map, recorder.hits(map.fingerprint));
  QCOMPARE(r.branches, 6);
  QCOMPARE(r.branchesHit, 5);
  QCOMPARE(r.missedBranches, QStringList{QStringLiteral("line 7: the while condition was never true")});
  QCOMPARE(coverage::lineRanges(r.missedLines), QString());   // "i--" is on line 7 with the while, which ran
}

void LslCoverageTest::noSinkAfterTheRecorder()
{
  QVERIFY(t_coverageSink == nullptr);
  {
    coverage::Recorder outer;
    outer.start();
    QVERIFY(t_coverageSink == &outer);
    {
      coverage::Recorder inner;
      inner.start();
      QVERIFY(t_coverageSink == &inner);
    }
    QVERIFY(t_coverageSink == &outer);
  }
  QVERIFY(t_coverageSink == nullptr);
}

void LslCoverageTest::stateGraphFromTheTree()
{
  const auto script = parse(QStringLiteral(
    "default\n{\n"
    "    touch_start(integer n) { state running; }\n"     // 3
    "    timer() { state default; }\n"                     // 4
    "}\n"
    "state running\n{\n"
    "    state_exit() { state lost; }\n"                   // 8
    "    timer() { if (TRUE) state default; else state done; }\n"   // 9
    "}\n"
    "state done\n{\n    state_entry() { }\n}\n"
    "state lost\n{\n    state_entry() { }\n}\n"
    "state island\n{\n    state_entry() { state done; }\n}\n"));
  QVERIFY(script);
  const stategraph::Graph g = stategraph::build(*script);
  QCOMPARE(g.states, (QStringList{"default", "running", "done", "lost", "island"}));
  QCOMPARE(int(g.edges.size()), 5);
  QCOMPARE(g.edges[0].from, QStringLiteral("default"));
  QCOMPARE(g.edges[0].event, QStringLiteral("touch_start"));
  QCOMPARE(g.edges[0].to, QStringLiteral("running"));
  QCOMPARE(g.edges[0].line, 3);
  QVERIFY(g.edges[1].ignored);   // state_exit
  QCOMPARE(g.edges[1].to, QStringLiteral("lost"));
  // lost is reached only from state_exit (LSL ignores it there), island by nothing
  QCOMPARE(g.unreachable, (QStringList{"lost", "island"}));
  QCOMPARE(g.notes, QStringList{QStringLiteral("line 4: \"state default;\" in state default does nothing")});
  const QStringList lines = stategraph::text(g);
  QVERIFY(lines.contains(QStringLiteral("STATE island: 0 in, 1 out, UNREACHABLE (no change leads here from default)")));
  QVERIFY(lines.contains(QStringLiteral("CHANGE running --state_exit--> lost (line 8) IGNORED: LSL changes no state in state_exit")));
  QVERIFY(lines.contains(QStringLiteral("CHANGE default --touch_start--> running (line 3)")));
}

void LslCoverageTest::stateChangesTaken()
{
  const QString source = QStringLiteral(
    "default\n{\n    touch_start(integer n) { state on; }\n}\n"
    "state on\n{\n    touch_start(integer n) { state default; }\n    timer() { state off; }\n}\n"
    "state off\n{\n    state_entry() { }\n}\n");
  coverage::Recorder recorder;
  recorder.start();
  run(source, {1.0, 2.0, 3.0});
  recorder.stop();
  const auto script = parse(source);
  const coverage::Map map = coverage::buildMap(*script);
  const coverage::Hits& hits = recorder.hits(map.fingerprint);
  QCOMPARE(hits.stateChanges.at({QStringLiteral("default"), QStringLiteral("on")}), qint64(2));
  QCOMPARE(hits.stateChanges.at({QStringLiteral("on"), QStringLiteral("default")}), qint64(1));
  const stategraph::Graph g = stategraph::build(*script);
  const QStringList lines = stategraph::text(g, &hits.stateChanges);
  QVERIFY(lines.contains(QStringLiteral("CHANGE default --touch_start--> on (line 3) taken 2")));
  QVERIFY(lines.contains(QStringLiteral("CHANGE on --timer--> off (line 8) NEVER TAKEN")));
  const QJsonObject js = stategraph::json(g, &hits.stateChanges);
  QCOMPARE(js.value("changes_taken").toObject().value("hit").toInt(), 2);
  QCOMPARE(js.value("changes_taken").toObject().value("total").toInt(), 3);
  const coverage::Report r = coverage::report(map, hits);
  QCOMPARE(r.missedStates, QStringList{QStringLiteral("off")});
}

void LslCoverageTest::mutantsFromTheTree()
{
  const QString source = QStringLiteral(
    "default\n{\n    touch_start(integer n)\n    {\n"
    "        vector v = <1, 2, 3>;\n"                      // 5
    "        if (n < 3 && !FALSE) llOwnerSay((string)v);\n" // 6
    "        n += 2;\n"                                     // 7
    "        state other;\n"                                // 8
    "    }\n}\n"
    "state other\n{\n    state_entry() { }\n}\n");
  const std::vector<mutate::Mutant> all = mutate::generate(source);
  QStringList seen;
  for (const mutate::Mutant& m : all) seen.append(QStringLiteral("%1:%2 %3: %4").arg(m.line).arg(m.column).arg(m.kind, m.description));
  // the vector's brackets are never taken for comparisons, and its numbers are in a declaration's value, which is changed too
  QVERIFY2(seen.contains(QStringLiteral("6:15 operator: < to <=")), qPrintable(seen.join('\n')));
  QVERIFY(seen.contains(QStringLiteral("6:19 operator: && to ||")));
  QVERIFY(seen.contains(QStringLiteral("6:22 not: ! left out")));
  QVERIFY(seen.contains(QStringLiteral("6:23 constant: FALSE to TRUE")));
  QVERIFY(seen.contains(QStringLiteral("6:17 number: 3 to 4")));
  QVERIFY(seen.contains(QStringLiteral("6:9 condition: if (n < 3 && !FALSE) tests the opposite")));
  QVERIFY(seen.contains(QStringLiteral("6:30 delete: removed: llOwnerSay((string)v);")));
  QVERIFY(seen.contains(QStringLiteral("7:11 operator: += to -=")));
  QVERIFY(seen.contains(QStringLiteral("7:14 number: 2 to 3")));
  QVERIFY(seen.contains(QStringLiteral("7:9 delete: removed: n += 2;")));
  QVERIFY(seen.contains(QStringLiteral("8:9 delete: removed: state other;")));
  for (const QString& s : seen) QVERIFY2(!s.startsWith(QLatin1String("5:")) || s.contains(QLatin1String("number")), qPrintable(s));
  // sorted by place
  for (size_t i = 1; i < all.size(); ++i)
    QVERIFY(all[i - 1].line < all[i].line || (all[i - 1].line == all[i].line && all[i - 1].column <= all[i].column));
  // a script that does not compile has none
  QVERIFY(mutate::generate(QStringLiteral("default { state_entry() { llOwnerSay(1 }")).empty());
}

void LslCoverageTest::mutantsCompileAndPickSpreads()
{
  QFile file(data(QStringLiteral("door.lsl")));
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString source = QString::fromUtf8(file.readAll());
  const std::vector<mutate::Mutant> all = mutate::generate(source);
  QVERIFY(all.size() > 10);
  for (const mutate::Mutant& m : all)
  {
    const QString changed = mutate::apply(source, m);
    QVERIFY2(changed != source, qPrintable(m.description));
    QVERIFY2(Parser::parse(changed).ok(), qPrintable(QStringLiteral("%1:%2 %3").arg(m.line).arg(m.column).arg(m.description)));
  }
  const std::vector<mutate::Mutant> five = mutate::pick(all, 5);
  QCOMPARE(int(five.size()), 5);
  QCOMPARE(five.front().offset, all.front().offset);
  QVERIFY(five.back().line > all[all.size() / 2].line);
  QCOMPARE(int(mutate::pick(all, 1000).size()), int(all.size()));
  QVERIFY(mutate::pick(all, 0).empty());
}

void LslCoverageTest::coverCommandWeakTest()
{
  int code = -1;
  const QString out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_once.json"))}, code);
  QCOMPARE(code, 0);
  QVERIFY2(out.contains(QStringLiteral(": PASS\n")), qPrintable(out));
  const QString cover = lineStarting(out, QStringLiteral("COVER "));
  QVERIFY2(cover.contains(QStringLiteral("door.lsl: lines 6 of 14 (42.9 %), branches 2 of 4, handlers 2 of 5, functions 1 of 1, states 1 of 3, state changes 0 of 2")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("  NOT RUN lines 22-23, 27, 35, 40-42, 50\n")));
  QVERIFY(out.contains(QStringLiteral("  NOT RUN handler state locked, timer (line 38)\n")));
  QVERIFY(out.contains(QStringLiteral("  BRANCH line 20: the if was never true\n")));
  QVERIFY(out.contains(QStringLiteral("  BRANCH line 26: the if was never false\n")));
  QVERIFY(out.contains(QStringLiteral("  STATE broken never entered\n")));
  QVERIFY(out.contains(QStringLiteral("  STATE CHANGE default --touch_start--> locked (line 23) never taken\n")));
  QVERIFY(out.trimmed().endsWith(QStringLiteral("RESULT cover: lines 6 of 14 (42.9 %) in 1 script [simulated]")));
}

void LslCoverageTest::coverCommandFullTestAndMin()
{
  int code = -1;
  QString out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--test"),
                                        data(QStringLiteral("door_full.json"))}, code);
  QCOMPARE(code, 0);
  QVERIFY2(lineStarting(out, QStringLiteral("COVER ")).contains(QStringLiteral("lines 13 of 14 (92.9 %), branches 4 of 4, handlers 4 of 5, functions 1 of 1, states 2 of 3, state changes 2 of 2")),
           qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("  NOT RUN handler state broken, state_entry (line 48)\n")));
  // --min: below it the answer is 1
  out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--min"), QStringLiteral("80")}, code);
  QCOMPARE(code, 1);
  QVERIFY2(out.contains(QStringLiteral("below --min 80 %")), qPrintable(out));
  // a failing test makes the answer 1, and coverage is still given
  out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_wrong.json"))}, code);
  QCOMPARE(code, 1);
  QVERIFY2(out.contains(QStringLiteral(": FAIL")) && out.contains(QStringLiteral("a test FAILED")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("COVER ")));
}

void LslCoverageTest::coverCommandJson()
{
  int code = -1;
  const QString out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--json")}, code);
  QCOMPARE(code, 0);
  const QJsonObject js = QJsonDocument::fromJson(out.toUtf8()).object();
  QCOMPARE(js.value("command").toString(), QStringLiteral("cover"));
  QCOMPARE(js.value("level").toString(), QStringLiteral("simulated"));
  QVERIFY(js.value("passed").toBool());
  QCOMPARE(js.value("lines").toObject().value("hit").toInt(), 6);
  const QJsonObject script = js.value("scripts").toArray().at(0).toObject();
  QVERIFY(script.value("file").toString().endsWith(QStringLiteral("door.lsl")));
  QCOMPARE(script.value("branches").toObject().value("total").toInt(), 4);
  QCOMPARE(script.value("missed_states").toArray().size(), 2);
  const QJsonObject graph = script.value("state_graph").toObject();
  QCOMPARE(graph.value("unreachable").toArray().at(0).toString(), QStringLiteral("broken"));
  QCOMPARE(graph.value("changes").toArray().size(), 2);
  QCOMPARE(graph.value("changes").toArray().at(0).toObject().value("taken").toInt(), 0);
  QVERIFY(js.value("note").toString().contains(QStringLiteral("not in Second Life")));
}

void LslCoverageTest::mutateCommandFindsSurvivors()
{
  int code = -1;
  // the weak test: most mutants on the lines it runs survive
  QString out = cli(pinglyscriptMutate, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--json")}, code);
  QCOMPARE(code, 0);
  QJsonObject js = QJsonDocument::fromJson(out.toUtf8()).object();
  const int weakKilled = js.value("killed").toInt();
  const int weakSurvived = js.value("survived").toInt();
  QVERIFY2(weakSurvived > 0, qPrintable(out));
  QVERIFY(js.value("not_reached").toInt() > 0);
  QCOMPARE(js.value("not_compiled").toInt(), 0);
  // "open" is said only when open = !open ran: leaving out the ! is noticed
  bool notKilled = false;
  for (const QJsonValue& m : js.value("mutants").toArray())
    if (m.toObject().value("kind").toString() == QLatin1String("not")) notKilled = m.toObject().value("result").toString() == QLatin1String("killed");
  QVERIFY2(notKilled, qPrintable(out));

  // both tests: more mutants are tried and the score is higher
  out = cli(pinglyscriptMutate, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--test"), data(QStringLiteral("door_full.json")),
                                 QStringLiteral("--json")}, code);
  QCOMPARE(code, 0);
  js = QJsonDocument::fromJson(out.toUtf8()).object();
  QVERIFY2(js.value("killed").toInt() > weakKilled, qPrintable(out));
  QVERIFY(js.value("not_reached").toInt() < 5);

  // text, --max and --min-score
  out = cli(pinglyscriptMutate, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--max"), QStringLiteral("3"),
                                 QStringLiteral("--min-score"), QStringLiteral("100")}, code);
  const QString result = lineStarting(out, QStringLiteral("RESULT mutate: "));
  QVERIFY2(result.contains(QStringLiteral("not tried (--max 3)")), qPrintable(out));
  QVERIFY(result.endsWith(QStringLiteral("[simulated]")));
  QCOMPARE(code, result.contains(QStringLiteral("below --min-score")) ? 1 : 0);
  // the script on the command line with a test without objects
  out = cli(pinglyscriptMutate, {data(QStringLiteral("door.lsl")), QStringLiteral("--test"), data(QStringLiteral("door_plain.json"))}, code);
  QCOMPARE(code, 0);
  QVERIFY2(lineStarting(out, QStringLiteral("RESULT mutate: ")).contains(QStringLiteral("mutants killed")), qPrintable(out));
}

void LslCoverageTest::mutateCommandRefusesFailingTests()
{
  int code = -1;
  const QString out = cli(pinglyscriptMutate, {QStringLiteral("--test"), data(QStringLiteral("door_wrong.json"))}, code);
  QCOMPARE(code, 1);
  QVERIFY2(out.contains(QStringLiteral("fails on the unchanged scripts")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("RESULT mutate: not run [simulated]")));
}

void LslCoverageTest::statesCommand()
{
  int code = -1;
  QString out = cli(pinglyscriptStates, {data(QStringLiteral("door.lsl"))}, code);
  QCOMPARE(code, 0);
  QVERIFY2(out.contains(QStringLiteral("  STATE broken: 0 in, 0 out, UNREACHABLE (no change leads here from default)\n")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("  CHANGE default --touch_start--> locked (line 23)\n")));
  QVERIFY(out.trimmed().endsWith(QStringLiteral("RESULT states: 1 script, 1 unreachable state [source-checked]")));
  out = cli(pinglyscriptStates, {data(QStringLiteral("door.lsl")), QStringLiteral("--test"), data(QStringLiteral("door_plain.json"))}, code);
  QCOMPARE(code, 0);
  QVERIFY2(out.contains(QStringLiteral("CHANGE default --touch_start--> locked (line 23) taken 1")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("[simulated]")));
  out = cli(pinglyscriptStates, {data(QStringLiteral("door.lsl")), QStringLiteral("--dot")}, code);
  QCOMPARE(code, 0);
  QVERIFY2(out.startsWith(QStringLiteral("digraph states {")), qPrintable(out));
  QVERIFY(out.contains(QStringLiteral("\"broken\" [color=gray, fontcolor=gray];")));
  QVERIFY(out.contains(QStringLiteral("\"default\" -> \"locked\" [label=\"touch_start (line 23)\"];")));
  out = cli(pinglyscriptStates, {data(QStringLiteral("door.lsl")), QStringLiteral("--test"), data(QStringLiteral("door_plain.json")), QStringLiteral("--dot")}, code);
  QVERIFY(out.contains(QStringLiteral("\"default\" -> \"locked\" [label=\"touch_start (line 23) x1\"];")));
  out = cli(pinglyscriptStates, {data(QStringLiteral("door.lsl")), QStringLiteral("--json")}, code);
  const QJsonObject js = QJsonDocument::fromJson(out.toUtf8()).object();
  QCOMPARE(js.value("level").toString(), QStringLiteral("source-checked"));
  QCOMPARE(js.value("scripts").toArray().at(0).toObject().value("states").toArray().size(), 3);
}

void LslCoverageTest::commandLineMistakes()
{
  int code = -1;
  QString out = cli(pinglyscriptCover, {}, code);
  QCOMPARE(code, 2);
  QVERIFY(out.startsWith(QStringLiteral("usage error: give a .lsl file, a test file with --test, or both.")));
  out = cli(pinglyscriptMutate, {data(QStringLiteral("door.lsl"))}, code);
  QCOMPARE(code, 2);
  QVERIFY(out.contains(QStringLiteral("give a test file with --test")));
  out = cli(pinglyscriptMutate, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--max"), QStringLiteral("0")}, code);
  QCOMPARE(code, 2);
  QVERIFY(out.contains(QStringLiteral("--max must be a whole number from 1 to 500.")));
  out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("door_once.json")), QStringLiteral("--fast")}, code);
  QCOMPARE(code, 2);
  QVERIFY(out.contains(QStringLiteral("unknown option \"--fast\".")));
  out = cli(pinglyscriptStates, {data(QStringLiteral("door_once.json"))}, code);
  QCOMPARE(code, 2);
  QVERIFY(out.contains(QStringLiteral("states reads LSL scripts (.lsl) only.")));
  // a test file that names a script outside its folder and the one above is refused, as by run
  out = cli(pinglyscriptCover, {QStringLiteral("--test"), data(QStringLiteral("outside.json"))}, code);
  QCOMPARE(code, 2);
  QVERIFY2(out.contains(QStringLiteral("must be named relative to the test file")), qPrintable(out));
}

QTEST_GUILESS_MAIN(LslCoverageTest)
#include "tst_lslcoverage.moc"
