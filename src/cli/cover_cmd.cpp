/*
 * PinglyMotion - pinglyscript: code coverage, mutation testing and the state graph of LSL scripts (cover_cmd.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "cli/cover_cmd.h"

#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "cli/pinglyscript.h"
#include "scriptlab/lsl/ast.h"
#include "scriptlab/lsl/coverage.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/mutate.h"
#include "scriptlab/lsl/parser.h"
#include "scriptlab/lsl/stategraph.h"

namespace
{
  const char* const LEVEL_SIMULATED = "simulated";
  const char* const LEVEL_SOURCE = "source-checked";
  const char* const NOTE =
    "Coverage and mutants are measured in the sandbox, not in Second Life. LSL scripts only: SLua scripts are run, not measured.";
  constexpr qint64 MAX_TEST_BYTES = 4 * 1024 * 1024;
  constexpr int MAX_TESTS = 64;
  constexpr int DEFAULT_MUTANTS = 40;
  constexpr int MAX_MUTANTS = 500;

  class Out
  {
    public:
      explicit Out(QString* to) : m_to(to) {}
      void line(const QString& text) const
      {
        if (m_to)
        {
          m_to->append(text);
          m_to->append(QLatin1Char('\n'));
          return;
        }
        std::fputs(text.toUtf8().constData(), stdout);
        std::fputc('\n', stdout);
      }
      void json(const QJsonObject& o) const { line(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Indented)).trimmed()); }
      int usage(const QString& message) const
      {
        line(QStringLiteral("usage error: ") + message);
        line(QStringLiteral("Run \"pinglyscript help\" for the commands."));
        return 2;
      }

    private:
      QString* m_to;
  };

  QString readFile(const QString& path, qint64 limit, QString& text)
  {
    if (QFileInfo(path).isDir()) return QStringLiteral("This is a folder, not a file.");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return QStringLiteral("There is no such file, or it cannot be read.");
    const QByteArray bytes = file.read(limit + 1);
    if (bytes.size() > limit) return QStringLiteral("The file is too large (at most %1 bytes).").arg(limit);
    text = QString::fromUtf8(bytes);
    return QString();
  }

  bool isScriptName(const QString& name)
  {
    const QString suffix = QFileInfo(name).suffix().toLower();
    return suffix == QLatin1String("lsl") || suffix == QLatin1String("luau") || suffix == QLatin1String("slua") || suffix == QLatin1String("lua");
  }

  bool isLslName(const QString& name) { return QFileInfo(name).suffix().toLower() == QLatin1String("lsl"); }

  // the same rule as pinglyscript run (review A9): a script named by a test file is in the test file's folder or the one above
  QString scriptPathProblem(const QString& rel, const QDir& base, QString& path)
  {
    if (!isScriptName(rel)) return QStringLiteral("\"file\" must be a script (.lsl, .luau, .slua or .lua).");
    if (QDir::isAbsolutePath(rel) || rel.contains(QLatin1Char(':'))) return QStringLiteral("\"file\" must be named relative to the test file.");
    const QFileInfo info(base.filePath(rel));
    if (!info.exists()) return QStringLiteral("there is no such file.");
    const QString real = info.canonicalFilePath();
    if (!isScriptName(real)) return QStringLiteral("\"file\" is a link to a file that is not a script.");
    QDir root(base.canonicalPath().isEmpty() ? base.absolutePath() : base.canonicalPath());
    root.cdUp();
    const QString top = root.canonicalPath().isEmpty() ? root.absolutePath() : root.canonicalPath();
    const QString inside = QDir(top).relativeFilePath(real);
    if (inside.startsWith(QLatin1String("..")) || QDir::isAbsolutePath(inside))
      return QStringLiteral("\"file\" must be in the test file's folder or the folder above it.");
    path = real;
    return QString();
  }

  struct Options
  {
    QStringList scripts;        // .lsl (and other script) files on the command line
    QStringList tests;
    QStringList passOn;         // --seconds, --mode, --language with their values, for run
    bool json = false;
    bool dot = false;
    double min = -1.0;          // cover --min, mutate --min-score
    int max = DEFAULT_MUTANTS;
    QString error;
  };

  Options readOptions(const QStringList& args, const QStringList& allowed)
  {
    Options o;
    for (int i = 0; i < args.size(); ++i)
    {
      const QString a = args.at(i);
      auto value = [&](QString& out) {
        if (i + 1 >= args.size()) { o.error = a + QStringLiteral(" needs a value."); return false; }
        out = args.at(++i);
        return true;
      };
      if (a.startsWith(QLatin1String("--")) && !allowed.contains(a)) { o.error = QStringLiteral("unknown option \"%1\".").arg(a.left(40)); return o; }
      if (a == QLatin1String("--json")) o.json = true;
      else if (a == QLatin1String("--dot")) o.dot = true;
      else if (a == QLatin1String("--test"))
      {
        QString v;
        if (!value(v)) return o;
        o.tests.append(v);
      }
      else if (a == QLatin1String("--seconds") || a == QLatin1String("--mode") || a == QLatin1String("--language"))
      {
        QString v;
        if (!value(v)) return o;
        o.passOn << a << v;
      }
      else if (a == QLatin1String("--min") || a == QLatin1String("--min-score"))
      {
        QString v;
        if (!value(v)) return o;
        bool ok = false;
        o.min = v.toDouble(&ok);
        if (!ok || o.min < 0.0 || o.min > 100.0) { o.error = a + QStringLiteral(" must be a percentage from 0 to 100."); return o; }
      }
      else if (a == QLatin1String("--max"))
      {
        QString v;
        if (!value(v)) return o;
        bool ok = false;
        o.max = v.toInt(&ok);
        if (!ok || o.max < 1 || o.max > MAX_MUTANTS) { o.error = QStringLiteral("--max must be a whole number from 1 to %1.").arg(MAX_MUTANTS); return o; }
      }
      else if (a.startsWith(QLatin1Char('-')) && a != QLatin1String("-")) { o.error = QStringLiteral("unknown option \"%1\".").arg(a.left(40)); return o; }
      else o.scripts.append(a);
    }
    if (o.tests.size() > MAX_TESTS) o.error = QStringLiteral("at most %1 test files.").arg(MAX_TESTS);
    return o;
  }

  // the scripts a test file names in "file" (objects, their scripts, the scripts of their inventory items)
  void forEachFile(QJsonObject& request, const std::function<void(QJsonObject&)>& visit)
  {
    auto scriptsOf = [&](QJsonObject& holder) {
      if (!holder.contains("scripts")) return;
      QJsonArray scripts = holder.value("scripts").toArray();
      for (int j = 0; j < scripts.size(); ++j)
      {
        QJsonObject s = scripts.at(j).toObject();
        visit(s);
        scripts[j] = s;
      }
      holder["scripts"] = scripts;
    };
    if (!request.contains("objects")) return;
    QJsonArray objects = request.value("objects").toArray();
    for (int i = 0; i < objects.size(); ++i)
    {
      QJsonObject o = objects.at(i).toObject();
      visit(o);
      scriptsOf(o);
      if (o.contains("inventory"))
      {
        QJsonArray items = o.value("inventory").toArray();
        for (int k = 0; k < items.size(); ++k)
        {
          QJsonObject item = items.at(k).toObject();
          scriptsOf(item);
          items[k] = item;
        }
        o["inventory"] = items;
      }
      objects[i] = o;
    }
    request["objects"] = objects;
  }

  struct TestFile
  {
    QString path;
    QJsonObject request;
    QStringList scripts;   // canonical paths of the scripts it names
  };

  QString loadTest(const QString& path, TestFile& out)
  {
    QString text;
    const QString problem = readFile(path, MAX_TEST_BYTES, text);
    if (!problem.isEmpty()) return path + QStringLiteral(": ") + problem;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    out.path = path;
    if (!doc.isObject()) return QString();   // run reports the broken file
    out.request = doc.object();
    const QDir base = QFileInfo(path).absoluteDir();
    QString why;
    forEachFile(out.request, [&](QJsonObject& o) {
      if (!o.contains("file") || !why.isEmpty()) return;
      QString real;
      const QString p = scriptPathProblem(o.value("file").toString(), base, real);
      if (!p.isEmpty()) why = path + QStringLiteral(": ") + o.value("file").toString().left(80) + QStringLiteral(": ") + p;
      else if (!out.scripts.contains(real)) out.scripts.append(real);
    });
    return why;
  }

  struct RunResult
  {
    int code = 2;
    bool passed = false;
    QString failure;   // the first error finding, for the text answer
  };

  RunResult runOne(const QString& script, const QString& test, const QStringList& passOn)
  {
    QStringList args{QStringLiteral("run")};
    if (!script.isEmpty()) args << script;
    if (!test.isEmpty()) args << QStringLiteral("--test") << test;
    args << passOn << QStringLiteral("--json");
    QString text;
    RunResult r;
    r.code = pinglyscriptRun(args, &text);
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (doc.isObject())
    {
      r.passed = doc.object().value("passed").toBool();
      for (const QJsonValue& f : doc.object().value("findings").toArray())
        if (f.toObject().value("severity").toString() == QLatin1String("error"))
        {
          r.failure = f.toObject().value("message").toString().left(160);
          break;
        }
    }
    else r.failure = text.trimmed().section(QLatin1Char('\n'), 0, 0).left(160);
    return r;
  }

  QString shown(const QString& path)
  {
    const QString rel = QDir::current().relativeFilePath(path);
    return rel.startsWith(QLatin1String("..")) ? QFileInfo(path).fileName() : rel;
  }

  // the scripts of a command: the one on the command line and the ones the test files name, without repeats
  QStringList scriptsOf(const Options& o, const std::vector<TestFile>& tests)
  {
    QStringList out;
    for (const QString& s : o.scripts)
    {
      const QString real = QFileInfo(s).canonicalFilePath().isEmpty() ? QFileInfo(s).absoluteFilePath() : QFileInfo(s).canonicalFilePath();
      if (!out.contains(real)) out.append(real);
    }
    for (const TestFile& t : tests)
      for (const QString& s : t.scripts)
        if (!out.contains(s)) out.append(s);
    return out;
  }

  struct Measured
  {
    QString path;
    bool lsl = true;
    QString problem;                  // cannot be read or does not compile
    lsl::coverage::Map map;
    lsl::coverage::Report report;
    std::unique_ptr<lsl::Script> script;
  };

  Measured measure(const QString& path, const lsl::coverage::Recorder* recorder)
  {
    Measured m;
    m.path = path;
    m.lsl = isLslName(path);
    if (!m.lsl) return m;
    QString source;
    m.problem = readFile(path, lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
    if (!m.problem.isEmpty()) return m;
    lsl::Parser::Result parsed = lsl::Parser::parse(source);
    if (!parsed.ok())
    {
      m.problem = QStringLiteral("the script does not compile");
      return m;
    }
    m.script = std::move(parsed.script);
    m.map = lsl::coverage::buildMap(*m.script);
    static const lsl::coverage::Hits none;
    m.report = lsl::coverage::report(m.map, recorder ? recorder->hits(m.map.fingerprint) : none);
    return m;
  }

  // runs every test (once, with a script on the command line, or each test file) with the recorder on
  struct TestRun { QString name; RunResult result; };
  // a test file with "objects" names its own scripts: the script of the command line is then only measured, not given to run
  std::vector<TestRun> runAll(const Options& o, const std::vector<TestFile>& tests, lsl::coverage::Recorder& recorder)
  {
    std::vector<TestRun> out;
    const QString script = o.scripts.isEmpty() ? QString() : o.scripts.first();
    recorder.start();
    if (tests.empty()) out.push_back({shown(script), runOne(script, QString(), o.passOn)});
    for (const TestFile& t : tests)
    {
      out.push_back({t.path, runOne(t.request.contains("objects") ? QString() : script, t.path, o.passOn)});
      recorder.forgetScripts();
    }
    recorder.stop();
    return out;
  }

  QString testLine(const TestRun& r)
  {
    return QStringLiteral("TEST %1: %2%3").arg(r.name, r.result.passed ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                                               r.result.passed || r.result.failure.isEmpty() ? QString() : QStringLiteral(" (") + r.result.failure + QLatin1Char(')'));
  }

  QString checkCommon(const Options& o, bool needTest)
  {
    if (!o.error.isEmpty()) return o.error;
    if (o.scripts.size() > 1) return QStringLiteral("give one script; give several in the test file's \"objects\".");
    if (needTest && o.tests.isEmpty()) return QStringLiteral("give a test file with --test (the test whose coverage is measured).");
    if (o.scripts.isEmpty() && o.tests.isEmpty()) return QStringLiteral("give a .lsl file, a test file with --test, or both.");
    return QString();
  }
}

// ---------------------------------------------------------------- cover

int pinglyscriptCover(const QStringList& arguments, QString* output)
{
  const Out out(output);
  const Options o = readOptions(arguments, {"--json", "--test", "--seconds", "--mode", "--language", "--min"});
  const QString problem = checkCommon(o, false);
  if (!problem.isEmpty()) return out.usage(problem);
  std::vector<TestFile> tests;
  for (const QString& t : o.tests)
  {
    TestFile tf;
    const QString why = loadTest(t, tf);
    if (!why.isEmpty()) return out.usage(why);
    tests.push_back(tf);
  }

  lsl::coverage::Recorder recorder;
  const std::vector<TestRun> runs = runAll(o, tests, recorder);
  bool allPassed = true;
  for (const TestRun& r : runs) allPassed = allPassed && r.result.passed;

  int lines = 0, linesHit = 0;
  QJsonArray scriptsJson;
  QStringList textLines;
  for (const TestRun& r : runs) textLines.append(testLine(r));
  int measuredCount = 0;
  for (const QString& path : scriptsOf(o, tests))
  {
    const Measured m = measure(path, &recorder);
    QJsonObject js{{"file", shown(path)}, {"language", m.lsl ? "lsl" : "slua"}};
    if (!m.lsl)
    {
      js["measured"] = false;
      textLines.append(QStringLiteral("COVER %1: not measured (SLua scripts are run, not measured)").arg(shown(path)));
      scriptsJson.append(js);
      continue;
    }
    if (!m.problem.isEmpty())
    {
      js["measured"] = false;
      js["problem"] = m.problem;
      textLines.append(QStringLiteral("COVER %1: not measured (%2)").arg(shown(path), m.problem));
      scriptsJson.append(js);
      continue;
    }
    ++measuredCount;
    const lsl::coverage::Report& rep = m.report;
    lines += rep.lines;
    linesHit += rep.linesHit;
    const lsl::stategraph::Graph graph = lsl::stategraph::build(*m.script);
    const lsl::stategraph::Taken& taken = recorder.hits(m.map.fingerprint).stateChanges;
    const QJsonObject graphJson = lsl::stategraph::json(graph, &taken);
    const QJsonObject changes = graphJson.value("changes_taken").toObject();
    QJsonObject r = lsl::coverage::reportJson(rep);
    for (auto it = r.begin(); it != r.end(); ++it) js[it.key()] = it.value();
    js["measured"] = true;
    js["state_graph"] = graphJson;
    scriptsJson.append(js);

    textLines.append(QStringLiteral("COVER %1: lines %2 of %3 (%4 %), branches %5 of %6, handlers %7 of %8, functions %9 of %10, states %11 of %12, state changes %13 of %14")
                       .arg(shown(path)).arg(rep.linesHit).arg(rep.lines).arg(lsl::coverage::percent(rep.linesHit, rep.lines))
                       .arg(rep.branchesHit).arg(rep.branches).arg(rep.handlersHit).arg(rep.handlers).arg(rep.functionsHit).arg(rep.functions)
                       .arg(rep.statesHit).arg(rep.states).arg(changes.value("hit").toInt()).arg(changes.value("total").toInt()));
    if (!rep.missedLines.empty()) textLines.append(QStringLiteral("  NOT RUN lines ") + lsl::coverage::lineRanges(rep.missedLines));
    for (const QString& h : rep.missedHandlers) textLines.append(QStringLiteral("  NOT RUN handler ") + h);
    for (const QString& f : rep.missedFunctions) textLines.append(QStringLiteral("  NOT RUN function ") + f);
    for (const QString& b : rep.missedBranches) textLines.append(QStringLiteral("  BRANCH ") + b);
    for (const QString& s : rep.missedStates) textLines.append(QStringLiteral("  STATE %1 never entered").arg(s));
    for (const lsl::stategraph::Edge& e : graph.edges)
      if (!e.ignored && !taken.count({e.from, e.to}))
        textLines.append(QStringLiteral("  STATE CHANGE %1 --%2--> %3 (line %4) never taken").arg(e.from, e.event, e.to).arg(e.line));
  }

  const bool belowMin = o.min >= 0.0 && lines > 0 && 100.0 * linesHit / lines + 1e-9 < o.min;
  const QString level = QString::fromLatin1(LEVEL_SIMULATED);
  if (o.json)
  {
    QJsonArray testsJson;
    for (const TestRun& r : runs) testsJson.append(QJsonObject{{"test", r.name}, {"passed", r.result.passed}});
    QJsonObject js{{"command", "cover"}, {"level", level}, {"passed", allPassed && !belowMin}, {"note", QString::fromLatin1(NOTE)},
                   {"tests", testsJson}, {"scripts", scriptsJson},
                   {"lines", QJsonObject{{"hit", linesHit}, {"total", lines}, {"percent", lsl::coverage::percent(linesHit, lines).toDouble()}}}};
    if (o.min >= 0.0) js["min"] = o.min;
    out.json(js);
  }
  else
  {
    for (const QString& l : textLines) out.line(l);
    QString result = QStringLiteral("RESULT cover: lines %1 of %2 (%3 %) in %4 script%5").arg(linesHit).arg(lines)
                       .arg(lsl::coverage::percent(linesHit, lines)).arg(measuredCount).arg(measuredCount == 1 ? "" : "s");
    if (!allPassed) result += QStringLiteral(", a test FAILED");
    if (belowMin) result += QStringLiteral(", below --min %1 %").arg(o.min);
    out.line(result + QStringLiteral(" [%1]").arg(level));
  }
  return allPassed && !belowMin ? 0 : 1;
}

// ---------------------------------------------------------------- mutate

int pinglyscriptMutate(const QStringList& arguments, QString* output)
{
  const Out out(output);
  const Options o = readOptions(arguments, {"--json", "--test", "--seconds", "--mode", "--language", "--max", "--min-score"});
  const QString problem = checkCommon(o, true);
  if (!problem.isEmpty()) return out.usage(problem);
  std::vector<TestFile> tests;
  for (const QString& t : o.tests)
  {
    TestFile tf;
    const QString why = loadTest(t, tf);
    if (!why.isEmpty()) return out.usage(why);
    tests.push_back(tf);
  }

  // 1. the tests on the unchanged scripts, with coverage: a mutant on a line no test runs is not tried
  lsl::coverage::Recorder recorder;
  const std::vector<TestRun> base = runAll(o, tests, recorder);
  for (const TestRun& r : base)
    if (!r.result.passed)
    {
      const QString why = QStringLiteral("the test %1 fails on the unchanged scripts%2; mutants say something only when the tests pass first.")
                            .arg(r.name, r.result.failure.isEmpty() ? QString() : QStringLiteral(" (") + r.result.failure + QLatin1Char(')'));
      if (o.json) out.json(QJsonObject{{"command", "mutate"}, {"level", LEVEL_SIMULATED}, {"passed", false}, {"error", why}});
      else
      {
        out.line(QStringLiteral("ERROR ") + why);
        out.line(QStringLiteral("RESULT mutate: not run [%1]").arg(LEVEL_SIMULATED));
      }
      return 1;
    }

  struct Candidate { QString path; QString source; lsl::mutate::Mutant mutant; };
  std::vector<Candidate> reached;
  int notReached = 0;
  QJsonArray skippedScripts;
  for (const QString& path : scriptsOf(o, tests))
  {
    if (!isLslName(path))
    {
      skippedScripts.append(QJsonObject{{"file", shown(path)}, {"why", "SLua scripts are not mutated"}});
      continue;
    }
    QString source;
    if (!readFile(path, lsl::Lexer::MAX_SOURCE_CHARS * 4, source).isEmpty()) continue;
    const Measured m = measure(path, &recorder);
    if (!m.problem.isEmpty()) continue;
    for (const lsl::mutate::Mutant& mu : lsl::mutate::generate(source))
    {
      if (m.report.hitLines.count(mu.line)) reached.push_back({path, source, mu});
      else ++notReached;
    }
  }
  // spread evenly over the list (as lsl::mutate::pick), keeping the candidate by index
  std::vector<size_t> chosen;
  if (int(reached.size()) <= o.max)
    for (size_t i = 0; i < reached.size(); ++i) chosen.push_back(i);
  else
    for (int k = 0; k < o.max; ++k) chosen.push_back(size_t((qint64(k) * qint64(reached.size())) / o.max));
  const int notTried = int(reached.size()) - int(chosen.size());

  // 2. each mutant: the scripts as the test files name them, inlined into a copy of the test file, one script changed
  QTemporaryDir temp;
  if (!temp.isValid()) return out.usage(QStringLiteral("no temporary folder can be made for the mutants."));
  int killed = 0, survived = 0, invalid = 0;
  QJsonArray mutantsJson;
  QStringList textLines;
  for (size_t index : chosen)
  {
    const Candidate& c = reached[index];
    const QString changed = lsl::mutate::apply(c.source, c.mutant);
    QJsonObject mj{{"file", shown(c.path)}, {"line", c.mutant.line}, {"column", c.mutant.column}, {"kind", c.mutant.kind}, {"change", c.mutant.description}};
    if (!lsl::Parser::parse(changed).ok())
    {
      ++invalid;
      mj["result"] = "not compiled";
      mutantsJson.append(mj);
      continue;
    }
    bool anyFailed = false;
    QString failure;
    QString scriptArg;
    const bool onCommandLine = !o.scripts.isEmpty() && QFileInfo(o.scripts.first()).canonicalFilePath() == c.path;
    if (!o.scripts.isEmpty())
    {
      scriptArg = temp.filePath(QFileInfo(o.scripts.first()).fileName());
      QFile f(scriptArg);
      QString text;
      if (onCommandLine) text = changed;
      else readFile(o.scripts.first(), lsl::Lexer::MAX_SOURCE_CHARS * 4, text);
      if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return out.usage(QStringLiteral("a mutant cannot be written to the temporary folder."));
      f.write(text.toUtf8());
    }
    const std::vector<TestRun> runs = [&]() {
      std::vector<TestRun> list;
      if (tests.empty()) list.push_back({shown(c.path), runOne(scriptArg, QString(), o.passOn)});
      for (size_t t = 0; t < tests.size(); ++t)
      {
        QJsonObject request = tests[t].request;
        const QDir dir = QFileInfo(tests[t].path).absoluteDir();
        forEachFile(request, [&](QJsonObject& obj) {
          if (!obj.contains("file")) return;
          const QString rel = obj.value("file").toString();
          QString real;
          if (!scriptPathProblem(rel, dir, real).isEmpty()) return;
          QString text;
          if (real == c.path) text = changed;
          else readFile(real, lsl::Lexer::MAX_SOURCE_CHARS * 4, text);
          obj.remove("file");
          obj["source"] = text;
          if (!isLslName(real) && !obj.contains("language")) obj["language"] = QStringLiteral("slua");
        });
        const QString copy = temp.filePath(QStringLiteral("mutant-%1.json").arg(t));
        QFile f(copy);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) continue;
        f.write(QJsonDocument(request).toJson(QJsonDocument::Compact));
        f.close();
        list.push_back({tests[t].path, runOne(tests[t].request.contains("objects") ? QString() : scriptArg, copy, o.passOn)});
      }
      return list;
    }();
    QJsonArray failedBy;
    for (const TestRun& r : runs)
      if (!r.result.passed)
      {
        anyFailed = true;
        failedBy.append(r.name);
        if (failure.isEmpty()) failure = r.result.failure;
      }
    if (anyFailed)
    {
      ++killed;
      mj["result"] = "killed";
      mj["failed_tests"] = failedBy;
    }
    else
    {
      ++survived;
      mj["result"] = "survived";
      textLines.append(QStringLiteral("SURVIVED %1:%2:%3 %4 (no test failed)").arg(shown(c.path)).arg(c.mutant.line).arg(c.mutant.column).arg(c.mutant.description));
    }
    mutantsJson.append(mj);
  }

  const int judged = killed + survived;
  const QString score = lsl::coverage::percent(killed, judged);
  const bool belowMin = o.min >= 0.0 && judged > 0 && 100.0 * killed / judged + 1e-9 < o.min;
  if (o.json)
  {
    QJsonObject js{{"command", "mutate"}, {"level", LEVEL_SIMULATED}, {"passed", !belowMin}, {"note", QString::fromLatin1(NOTE)},
                   {"killed", killed}, {"survived", survived}, {"not_compiled", invalid}, {"not_reached", notReached},
                   {"not_tried", notTried}, {"max", o.max}, {"score", score.toDouble()}, {"mutants", mutantsJson}};
    if (!skippedScripts.isEmpty()) js["skipped"] = skippedScripts;
    if (o.min >= 0.0) js["min_score"] = o.min;
    out.json(js);
  }
  else
  {
    for (const QString& l : textLines) out.line(l);
    QString result = QStringLiteral("RESULT mutate: %1 of %2 mutants killed (%3 %), %4 survived, %5 did not compile, %6 on lines no test runs")
                       .arg(killed).arg(judged).arg(score).arg(survived).arg(invalid).arg(notReached);
    if (notTried > 0) result += QStringLiteral(", %1 not tried (--max %2)").arg(notTried).arg(o.max);
    if (belowMin) result += QStringLiteral(", below --min-score %1 %").arg(o.min);
    out.line(result + QStringLiteral(" [%1]").arg(LEVEL_SIMULATED));
  }
  return belowMin ? 1 : 0;
}

// ---------------------------------------------------------------- states

int pinglyscriptStates(const QStringList& arguments, QString* output)
{
  const Out out(output);
  const Options o = readOptions(arguments, {"--json", "--test", "--seconds", "--mode", "--language", "--dot"});
  if (!o.error.isEmpty()) return out.usage(o.error);
  if (o.scripts.isEmpty()) return out.usage(QStringLiteral("states needs a .lsl file."));
  if (!o.tests.isEmpty() && o.scripts.size() > 1)
    return out.usage(QStringLiteral("with --test give one script; a test file with \"objects\" names its own scripts."));
  if (o.dot && o.json) return out.usage(QStringLiteral("give --dot or --json, not both."));
  for (const QString& s : o.scripts)
    if (!isLslName(s)) return out.usage(s.left(80) + QStringLiteral(": states reads LSL scripts (.lsl) only."));

  lsl::coverage::Recorder recorder;
  std::vector<TestRun> runs;
  std::vector<TestFile> tests;
  for (const QString& t : o.tests)
  {
    TestFile tf;
    const QString why = loadTest(t, tf);
    if (!why.isEmpty()) return out.usage(why);
    tests.push_back(tf);
  }
  if (!tests.empty()) runs = runAll(o, tests, recorder);
  bool allPassed = true;
  for (const TestRun& r : runs) allPassed = allPassed && r.result.passed;

  QJsonArray scriptsJson;
  QString dotText;
  QStringList textLines;
  for (const TestRun& r : runs) textLines.append(testLine(r));
  int unreachable = 0;
  for (const QString& path : o.scripts)
  {
    QString source;
    const QString why = readFile(path, lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
    if (!why.isEmpty()) return out.usage(path.left(80) + QStringLiteral(": ") + why);
    const lsl::Parser::Result parsed = lsl::Parser::parse(source);
    if (!parsed.ok())
    {
      const lsl::Diagnostic d = parsed.errors.empty() ? lsl::Diagnostic() : parsed.errors.front();
      return out.usage(QStringLiteral("%1: the script does not compile (line %2, column %3: %4); run \"pinglyscript check\".").arg(path.left(80)).arg(d.line).arg(d.column).arg(d.message));
    }
    const lsl::stategraph::Graph g = lsl::stategraph::build(*parsed.script);
    unreachable += g.unreachable.size();
    const lsl::stategraph::Taken* taken = nullptr;
    if (!o.tests.isEmpty()) taken = &recorder.hits(lsl::coverage::buildMap(*parsed.script).fingerprint).stateChanges;
    QJsonObject js = lsl::stategraph::json(g, taken);
    js["file"] = shown(path);
    scriptsJson.append(js);
    if (o.dot) dotText += lsl::stategraph::dot(g, taken);
    textLines.append(QStringLiteral("SCRIPT %1: %2 state%3, %4 change%5").arg(shown(path)).arg(g.states.size()).arg(g.states.size() == 1 ? "" : "s")
                       .arg(g.edges.size()).arg(g.edges.size() == 1 ? "" : "s"));
    for (const QString& l : lsl::stategraph::text(g, taken)) textLines.append(QStringLiteral("  ") + l);
  }
  const QString level = QString::fromLatin1(o.tests.isEmpty() ? LEVEL_SOURCE : LEVEL_SIMULATED);
  if (o.dot) out.line(dotText.trimmed());
  else if (o.json)
    out.json(QJsonObject{{"command", "states"}, {"level", level}, {"passed", allPassed}, {"scripts", scriptsJson}});
  else
  {
    for (const QString& l : textLines) out.line(l);
    out.line(QStringLiteral("RESULT states: %1 script%2, %3 unreachable state%4%5 [%6]").arg(o.scripts.size()).arg(o.scripts.size() == 1 ? "" : "s")
               .arg(unreachable).arg(unreachable == 1 ? "" : "s").arg(allPassed ? QString() : QStringLiteral(", a test FAILED")).arg(level));
  }
  return allPassed ? 0 : 1;
}
