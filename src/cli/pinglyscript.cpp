/*
 * PinglyMotion - Pingly LSL/RLV Script Checker (command pinglyscript), a command-line tool without a window for LSL scripts and RLV lines
 *
 *   pinglyscript check <file.lsl> ...            errors and warnings, without running
 *   pinglyscript run <file.lsl> [--test <t.json>] run one script in the sandbox, with inputs and expectations
 *   pinglyscript rlv <file> ...                   check RLV lines (a text file of @ lines, or the @ text of a .lsl)
 *   pinglyscript scenario <file.rlvtest|folder>   run .rlvtest scenarios (as pinglymotion_rlvtest)
 *   pinglyscript crawl <file.lsl|--test t.json>  press every button of every menu the script shows (WP-29)
 *
 * Built on the Script Lab core the program already has (the LSL parser, lint, interpreter and sandbox
 * behind lsl_check, lsl_lint and lsl_run, the RLV parser and table, and the .rlvtest recipes); there is
 * no second interpreter. Every answer is plain text, one finding per line in the form
 * "<file>:<line>:<column>: <error|warning> <code>: <message>", and the last line starts with "RESULT".
 * With --json the same answer is one JSON object. Exit code 0: passed, 1: errors or failed expectations,
 * 2: the command itself was wrong (unknown option, missing file). Only QtCore, no display needed.
 * docs/SCRIPT_CLI.md has the details.
 *
 * The sandbox is a simulation with a simulated clock, not Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>

#include <cmath>
#include <cstdio>

#include "buildinfo.h"
#include "cli/cover_cmd.h"
#include "cli/protocol_cmd.h"
#include "cli/pinglyscript.h"
#include "cli/pinglyscript_internal.h"
#include "cli/suite.h"
#include "scriptlab/labfolder.h"
#include "scriptlab/labrecipe.h"
#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/crawl.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/lint.h"
#include "scriptlab/lsl/parser.h"
#include "scriptlab/lsl/world.h"
#include "scriptlab/lua/sluascript.h"
#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvcommand.h"
#include "scriptlab/rlvstate.h"

namespace pscli
{
  const char* const SIMULATION_NOTE =
    "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too.";
  // How sure an answer is (job 4 of the plan, docs/SCRIPT_CLI.md, "How sure an answer is"). A run is never
  // "live-verified"; the answers recorded in real Second Life are counted in sl_verified.h (capabilities shows them).
  const char* const LEVEL_SYNTAX = "syntax-checked";   // the compiler rules, from Linden Lab's definitions
  const char* const LEVEL_SOURCE = "source-checked";   // the RLV table, compared with RLVa's source and the RLV specification
  const char* const LEVEL_SIMULATED = "simulated";     // a run in the sandbox
  const qint64 MAX_TEST_FILE_BYTES = 1048576;
  const qint64 MAX_RLV_FILE_BYTES = 1048576;
  const int MAX_EXPECTS = lsl::Expect::MAX;

  // where print writes: standard output, or the text of pinglyscriptRun's caller (the web page, WP-15)
  QString* outputSink = nullptr;

  void print(const QString& text)
  {
    if (outputSink)
    {
      outputSink->append(text);
      outputSink->append(QLatin1Char('\n'));
      return;
    }
    std::fputs(text.toUtf8().constData(), stdout);
    std::fputc('\n', stdout);
  }

  void printJson(const QJsonObject& object)
  {
    print(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented)).trimmed());
  }

  QString compact(const QJsonValue& value) { return lsl::Expect::compact(value); }

  // ---- one finding ----


  QString findingLine(const Finding& f)
  {
    QString place = f.file;
    if (f.line > 0) place += QStringLiteral(":%1:%2").arg(f.line).arg(qMax(1, f.column));
    return QStringLiteral("%1: %2 %3: %4").arg(place, f.severity, f.code, f.message);
  }

  QJsonObject findingJson(const Finding& f)
  {
    QJsonObject o{{"file", f.file}, {"severity", f.severity}, {"code", f.code}, {"message", f.message}};
    if (f.line > 0)
    {
      o["line"] = f.line;
      o["column"] = qMax(1, f.column);
    }
    return o;
  }

  int count(const QVector<Finding>& list, const QString& severity)
  {
    int n = 0;
    for (const Finding& f : list)
      if (f.severity == severity) ++n;
    return n;
  }

  QString plural(int n, const char* word)
  {
    return QStringLiteral("%1 %2%3").arg(n).arg(QLatin1String(word)).arg(n == 1 ? QString() : QStringLiteral("s"));
  }

  // ---- reading files ----

  // reads a whole UTF-8 file, or standard input for "-"; empty error when it worked
  QString readText(const QString& path, qint64 limit, QString& text)
  {
    QFile file;
    if (path == QLatin1String("-"))
    {
      if (!file.open(stdin, QIODevice::ReadOnly)) return QStringLiteral("Standard input cannot be read.");
    }
    else
    {
      if (QFileInfo(path).isDir()) return QStringLiteral("This is a folder, not a file.");
      file.setFileName(path);
      if (!file.open(QIODevice::ReadOnly)) return QStringLiteral("There is no such file, or it cannot be read.");
    }
    const QByteArray bytes = file.read(limit + 1);
    if (bytes.size() > limit) return QStringLiteral("The file is too large (at most %1 bytes).").arg(limit);
    text = QString::fromUtf8(bytes);
    return QString();
  }

  QString displayName(const QString& path)
  {
    return path == QLatin1String("-") ? QStringLiteral("<stdin>") : path;
  }

  // ---- options ----


  // WP-20: the file is SLua (by --language, else by its name: .luau, .slua or .lua)
  bool isSlua(const Options& o, const QString& path)
  {
    if (!o.language.isEmpty()) return o.language == QLatin1String("slua");
    return lsl::Slua::isSluaFileName(path);
  }

  Options readOptions(const QStringList& args, const QStringList& allowed)
  {
    Options o;
    for (int i = 0; i < args.size(); ++i)
    {
      const QString& a = args.at(i);
      auto value = [&](QString& out) {
        if (i + 1 >= args.size()) { o.error = a + QStringLiteral(" needs a value."); return false; }
        out = args.at(++i);
        return true;
      };
      if (a.startsWith(QLatin1String("--")) && !allowed.contains(a))
      {
        o.error = QStringLiteral("Unknown option %1 for this command. Options: %2.").arg(a, allowed.isEmpty() ? QStringLiteral("none") : allowed.join(QStringLiteral(", ")));
        return o;
      }
      if (a == QLatin1String("--json")) o.json = true;
      else if (a == QLatin1String("--strict")) o.strict = true;
      else if (a == QLatin1String("--test")) { if (!value(o.test)) return o; }
      else if (a == QLatin1String("--objects")) { if (!value(o.objects)) return o; }
      else if (a == QLatin1String("--entry")) { if (!value(o.entry)) return o; }
      else if (a == QLatin1String("--textbox"))
      {
        QString rule;
        if (!value(rule)) return o;
        if (!rule.contains(QLatin1Char('=')) || o.textBox.size() >= lsl::Crawl::MAX_RULES)
        {
          o.error = QStringLiteral("--textbox must be \"<part of the text box message>=<answer>\", at most %1 times.").arg(lsl::Crawl::MAX_RULES);
          return o;
        }
        o.textBox << rule;
      }
      else if (a == QLatin1String("--max-runs"))
      {
        QString text;
        if (!value(text)) return o;
        bool ok = false;
        o.maxRuns = text.toInt(&ok);
        if (!ok || o.maxRuns < 1 || o.maxRuns > lsl::Crawl::MAX_RUNS)
        {
          o.error = QStringLiteral("--max-runs must be a whole number from 1 to %1.").arg(lsl::Crawl::MAX_RUNS);
          return o;
        }
      }
      else if (a == QLatin1String("--language"))
      {
        if (!value(o.language)) return o;
        if (o.language != QLatin1String("lsl") && o.language != QLatin1String("slua"))
        {
          o.error = QStringLiteral("--language must be lsl or slua (Second Life's Lua). Without it .luau, .slua and .lua files are SLua.");
          return o;
        }
      }
      else if (a == QLatin1String("--seed"))
      {
        QString text;
        if (!value(text)) return o;
        bool ok = false;
        const qulonglong seed = text.toULongLong(&ok);
        if (!ok || seed > 4294967295ULL) { o.error = QStringLiteral("--seed must be a whole number from 0 to 4294967295."); return o; }
        o.seed = quint32(seed);
        o.seedGiven = true;
      }
      else if (a == QLatin1String("--chaos"))
      {
        QString text;
        if (!value(text)) return o;
        bool ok = false;
        const qulonglong seed = text.toULongLong(&ok);
        if (!ok || seed > 4294967295ULL) { o.error = QStringLiteral("--chaos must be a whole number from 0 to 4294967295 (the seed of the faults)."); return o; }
        o.chaos = quint32(seed);
        o.chaosGiven = true;
      }
      else if (a == QLatin1String("--seconds"))
      {
        QString text;
        if (!value(text)) return o;
        bool ok = false;
        o.seconds = text.toDouble(&ok);
        if (!ok || !std::isfinite(o.seconds) || o.seconds < 0 || o.seconds > lsl::Control::MAX_SECONDS)
        {
          o.error = QStringLiteral("--seconds must be a number from 0 to %1 (simulated seconds).").arg(lsl::Control::MAX_SECONDS);
          return o;
        }
      }
      else if (a == QLatin1String("--mode"))
      {
        QString text;
        if (!value(text)) return o;
        if (!Rlv::parseMode(text, o.mode))
        {
          o.error = QStringLiteral("--mode must be rlva (Firestorm, the default) or rlv (the RLV specification, Kokua).");
          return o;
        }
        o.modeGiven = true;
      }
      else o.files << a;
    }
    return o;
  }

  // ---- version: which build this is, one string everywhere (docs/SCRIPT_CLI.md, "Which version is this?") ----

  QJsonObject versionInfo()
  {
    return QJsonObject{
      {"tool", "pinglyscript"},
      {"version", QStringLiteral(PINGLYMOTION_FULL_VERSION)},
      {"commit", QStringLiteral(PINGLYMOTION_COMMIT)},
      {"built", QStringLiteral(BUILD_TIMESTAMP_Z)},
      {"build_source", QStringLiteral(PINGLYMOTION_BUILD_SOURCE)},
    };
  }

  QString versionLines()
  {
    const QJsonObject v = versionInfo();
    return QStringLiteral("pinglyscript %1\nCommit: %2. Built: %3. From: %4.")
      .arg(v.value("version").toString(), v.value("commit").toString(), v.value("built").toString(), v.value("build_source").toString());
  }

  int usageError(const QString& message)
  {
    print(QStringLiteral("usage error: ") + message);
    print(QStringLiteral("Run \"pinglyscript help\" for the commands."));
    return 2;
  }

  // ---- check ----

  // WP-20: an SLua script: Linden Lab's engine compiles it, and the SLua lint adds its warnings
  QVector<Finding> checkSlua(const QString& file, const QString& source)
  {
    QVector<Finding> out;
    const lsl::Slua::CheckResult checked = lsl::Slua::check(source);
    for (const lsl::Slua::Finding& f : checked.findings)
      out.push_back({file, f.line, f.column, f.error ? "error" : "warning", f.code, f.message});
    return out;
  }

  QVector<Finding> checkSource(const QString& file, const QString& source, QJsonArray* states)
  {
    QVector<Finding> out;
    const lsl::Parser::Result parsed = lsl::Parser::parse(source);
    for (const lsl::Diagnostic& d : parsed.errors) out.push_back({file, d.line, d.column, "error", "compile", d.message});
    if (!parsed.ok()) return out;
    for (const lsl::Diagnostic& d : parsed.warnings) out.push_back({file, d.line, d.column, "warning", "not-simulated", d.message});
    if (states && parsed.script)
      for (const lsl::State& s : parsed.script->states) states->append(s.name);
    const lsl::Lint::Result lint = lsl::Lint::lint(source);
    for (const lsl::LintWarning& w : lint.warnings) out.push_back({file, w.line, w.column, "warning", w.id, w.message});
    std::stable_sort(out.begin(), out.end(), [](const Finding& a, const Finding& b) {
      return a.line != b.line ? a.line < b.line : a.column < b.column;
    });
    return out;
  }

  int commandCheck(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--strict", "--language"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.isEmpty()) return usageError(QStringLiteral("check needs at least one .lsl or .luau file (or - for standard input)."));
    QVector<Finding> all;
    QJsonArray files;
    for (const QString& path : o.files)
    {
      const QString name = displayName(path);
      QString source;
      const QString problem = readText(path, lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
      QVector<Finding> found;
      QJsonArray states;
      if (!problem.isEmpty()) found.push_back({name, 0, 0, "error", "file", problem});
      else if (source.size() > lsl::Lexer::MAX_SOURCE_CHARS)
        found.push_back({name, 0, 0, "error", "file", QStringLiteral("The script is too long (at most %1 characters).").arg(lsl::Lexer::MAX_SOURCE_CHARS)});
      else if (isSlua(o, path)) found = checkSlua(name, source);
      else found = checkSource(name, source, &states);
      const int errors = count(found, "error");
      QJsonArray list;
      for (const Finding& f : found) list.append(findingJson(f));
      files.append(QJsonObject{{"file", name}, {"language", isSlua(o, path) ? "slua" : "lsl"}, {"valid", errors == 0}, {"errors", errors}, {"warnings", count(found, "warning")}, {"states", states}, {"findings", list}});
      all += found;
    }
    const int errors = count(all, "error");
    const int warnings = count(all, "warning");
    const bool passed = errors == 0 && (!o.strict || warnings == 0);
    if (o.json)
    {
      printJson(QJsonObject{{"command", "check"}, {"level", LEVEL_SYNTAX}, {"passed", passed}, {"errors", errors}, {"warnings", warnings}, {"files", files}});
    }
    else
    {
      for (const Finding& f : all) print(findingLine(f));
      print(QStringLiteral("RESULT check: %1 (%2, %3 in %4) [%5]").arg(passed ? "PASS" : "FAIL", plural(errors, "error"), plural(warnings, "warning"), plural(o.files.size(), "file"), LEVEL_SYNTAX));
    }
    return passed ? 0 : 1;
  }

  // ---- rlv ----

  // the column (from 1) of the command in the line, searching from 'from' (an index into the lower-case line)
  int columnOf(const QString& lower, const QString& command, int& from)
  {
    const int at = lower.indexOf(command, from);
    if (at < 0) return 1;
    from = at + command.size();
    return at + 1;
  }

  QVector<Finding> checkRlvLine(const QString& file, int line, int startColumn, const QString& text, Rlv::Mode mode, int& commands)
  {
    QVector<Finding> out;
    const Rlv::ParseResult parsed = Rlv::parseLine(text);
    if (!parsed.ok())
    {
      out.push_back({file, line, startColumn, "error", "rlv-syntax", parsed.error});
      return out;
    }
    const QString lower = text.toLower();
    int from = 0;
    for (const Rlv::Command& c : parsed.commands)
    {
      ++commands;
      const int column = startColumn - 1 + columnOf(lower, c.text, from);
      if (!c.valid)
      {
        out.push_back({file, line, column, "error", "rlv-syntax", QStringLiteral("@%1: %2").arg(c.text, c.error)});
        continue;
      }
      const QString reason = Rlv::checkCommand(c, mode);
      if (!reason.isEmpty())
      {
        const bool known = Rlv::findBehaviour(c.behaviour, mode) != nullptr;
        out.push_back({file, line, column, "error", known ? "rlv-param" : "rlv-unknown",
                       reason.startsWith(QLatin1Char('@')) ? reason : QStringLiteral("@%1: %2").arg(c.text, reason)});
        continue;
      }
      const QString problem = Rlv::optionProblem(c, mode);
      if (!problem.isEmpty()) out.push_back({file, line, column, "warning", "rlv-option", problem});
      const QString noKey = Rlv::nullKeyNote(c, mode);
      if (!noKey.isEmpty()) out.push_back({file, line, column, "warning", "rlv-no-key", noKey});
    }
    return out;
  }

  int commandRlv(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--strict", "--mode"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.isEmpty()) return usageError(QStringLiteral("rlv needs at least one file: a text file with one @ line per line, or a .lsl script."));
    QVector<Finding> all;
    int lines = 0;
    int commands = 0;
    for (const QString& path : o.files)
    {
      const QString name = displayName(path);
      QString text;
      const QString problem = readText(path, MAX_RLV_FILE_BYTES, text);
      if (!problem.isEmpty())
      {
        all.push_back({name, 0, 0, "error", "file", problem});
        continue;
      }
      if (path.endsWith(QLatin1String(".lsl"), Qt::CaseInsensitive))
      {
        // the @ text of llOwnerSay, as lint reads it (the constant start of the text)
        const lsl::Lint::Result lint = lsl::Lint::lint(text);
        for (const lsl::Diagnostic& d : lint.errors) all.push_back({name, d.line, d.column, "error", "compile", d.message});
        for (const lsl::LintWarning& w : lint.warnings)
          if (w.id.startsWith(QLatin1String("rlv-"))) all.push_back({name, w.line, w.column, w.id == QLatin1String("rlv-no-key") ? "warning" : "error", w.id, w.message});
        continue;
      }
      const QStringList rows = text.split(QLatin1Char('\n'));
      for (int i = 0; i < rows.size(); ++i)
      {
        QString row = rows.at(i);
        if (row.endsWith(QLatin1Char('\r'))) row.chop(1);
        const QString trimmed = row.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')) || trimmed.startsWith(QLatin1String("//"))) continue;
        ++lines;
        const int column = row.indexOf(trimmed) + 1;
        all += checkRlvLine(name, i + 1, column, trimmed, o.mode, commands);
      }
    }
    const int errors = count(all, "error");
    const int warnings = count(all, "warning");
    const bool passed = errors == 0 && (!o.strict || warnings == 0);
    if (o.json)
    {
      QJsonArray list;
      for (const Finding& f : all) list.append(findingJson(f));
      printJson(QJsonObject{{"command", "rlv"}, {"level", LEVEL_SOURCE}, {"mode", Rlv::modeName(o.mode)}, {"passed", passed}, {"lines", lines}, {"commands", commands},
                            {"errors", errors}, {"warnings", warnings}, {"findings", list}});
    }
    else
    {
      for (const Finding& f : all) print(findingLine(f));
      print(QStringLiteral("RESULT rlv (%1): %2 (%3, %4 in %5) [%6]")
              .arg(Rlv::modeName(o.mode), passed ? "PASS" : "FAIL", plural(errors, "error"), plural(warnings, "warning"), plural(o.files.size(), "file"), LEVEL_SOURCE));
    }
    return passed ? 0 : 1;
  }

  // ---- run ----

  // one log entry as one line: "t=1.500 owner_say text="Ready""
  QString logLine(const QJsonObject& e)
  {
    QString out = QStringLiteral("LOG t=%1 %2").arg(e.value("t").toDouble(), 0, 'f', 3).arg(e.value("type").toString());
    for (auto it = e.begin(); it != e.end(); ++it)
    {
      if (it.key() == QLatin1String("t") || it.key() == QLatin1String("type")) continue;
      out += QStringLiteral(" %1=%2").arg(it.key(), compact(it.value()));
    }
    return out;
  }

  // why a test file's "file" may not be read, or empty (A9 of the 8 Dec 2026 code review). A test file someone else wrote must not
  // read any file of the computer (its text would show in compile errors and in what the script says): "file" must be a script
  // (.lsl, .luau, .slua or .lua, also after following a link) in the test file's folder, below it, or in the folder above it and
  // below that (so tests/ can sit next to the scripts).
  QString scriptFileProblem(const QString& rel, const QDir& base)
  {
    auto scriptName = [](const QString& name) {
      const QString suffix = QFileInfo(name).suffix().toLower();
      return suffix == QLatin1String("lsl") || suffix == QLatin1String("luau") || suffix == QLatin1String("slua") || suffix == QLatin1String("lua");
    };
    if (!scriptName(rel)) return QStringLiteral("\"file\" must be a script (.lsl, .luau, .slua or .lua).");
    const QFileInfo info(base.filePath(rel));
    if (!info.exists()) return QString();   // readText says the file is missing
    const QString real = info.canonicalFilePath();
    if (!scriptName(real)) return QStringLiteral("\"file\" is a link to a file that is not a script.");
    QDir root(base.canonicalPath().isEmpty() ? base.absolutePath() : base.canonicalPath());
    root.cdUp();
    const QString top = root.canonicalPath().isEmpty() ? root.absolutePath() : root.canonicalPath();
    const QString inside = QDir(top).relativeFilePath(real);
    if (inside.startsWith(QLatin1String("..")) || QDir::isAbsolutePath(inside))
      return QStringLiteral("\"file\" must be in the test file's folder or the folder above it, not elsewhere on the computer.");
    return QString();
  }

  // replaces "file" in objects[] and objects[].scripts[] by "source", read relative to the test file
  QString loadObjectFiles(QJsonObject& request, const QDir& base)
  {
    QJsonArray objects = request.value("objects").toArray();
    qint64 total = 0;
    auto load = [&](QJsonObject& o) -> QString {
      if (!o.contains("file")) return QString();
      if (o.contains("source")) return QStringLiteral("give either \"file\" or \"source\", not both.");
      const QString rel = o.value("file").toString();
      if (rel.isEmpty()) return QStringLiteral("\"file\" must be a file name.");
      // A9 of the 8 Dec code review: a test file from someone else must not read any file of the computer (its text would show in
      // the compile errors). "file" is a script, named relative to the test file: an absolute path, a drive letter, or a file that
      // is not .lsl, .luau, .slua or .lua (also after following a link) is refused.
      const QString problem0 = scriptFileProblem(rel, base);
      if (!problem0.isEmpty()) return rel + QStringLiteral(": ") + problem0;
      QString text;
      const QString problem = readText(base.filePath(rel), lsl::Lexer::MAX_SOURCE_CHARS * 4, text);
      if (!problem.isEmpty()) return rel + QStringLiteral(": ") + problem;
      total += text.size();
      if (total > lsl::Control::MAX_TOTAL_SOURCE_CHARS) return QStringLiteral("the scripts are too long together.");
      o.remove("file");
      o["source"] = text;
      // WP-20: a .luau or .slua file is an SLua script
      if (lsl::Slua::isSluaFileName(rel) && !o.contains("language")) o["language"] = QStringLiteral("slua");
      return QString();
    };
    // WP-09: the scripts of an object item ("inventory" entries with "scripts") can be files too
    auto loadItems = [&](QJsonArray& items, const QString& where) -> QString {
      for (int k = 0; k < items.size(); ++k)
      {
        QJsonObject item = items.at(k).toObject();
        if (!item.contains("scripts")) continue;
        QJsonArray scripts = item.value("scripts").toArray();
        for (int j = 0; j < scripts.size(); ++j)
        {
          QJsonObject s = scripts.at(j).toObject();
          const QString problem = load(s);
          if (!problem.isEmpty()) return QStringLiteral("%1inventory %2, scripts %3: %4").arg(where).arg(k + 1).arg(j + 1).arg(problem);
          scripts[j] = s;
        }
        item["scripts"] = scripts;
        items[k] = item;
      }
      return QString();
    };
    for (int i = 0; i < objects.size(); ++i)
    {
      QJsonObject o = objects.at(i).toObject();
      QString problem = load(o);
      if (!problem.isEmpty()) return QStringLiteral("objects %1: %2").arg(i + 1).arg(problem);
      if (o.contains("scripts"))
      {
        QJsonArray scripts = o.value("scripts").toArray();
        for (int j = 0; j < scripts.size(); ++j)
        {
          QJsonObject s = scripts.at(j).toObject();
          problem = load(s);
          if (!problem.isEmpty()) return QStringLiteral("objects %1, scripts %2: %3").arg(i + 1).arg(j + 1).arg(problem);
          scripts[j] = s;
        }
        o["scripts"] = scripts;
      }
      if (o.contains("inventory"))
      {
        QJsonArray items = o.value("inventory").toArray();
        problem = loadItems(items, QStringLiteral("objects %1, ").arg(i + 1));
        if (!problem.isEmpty()) return problem;
        o["inventory"] = items;
      }
      objects[i] = o;
    }
    if (request.contains("objects")) request["objects"] = objects;
    if (request.contains("inventory"))
    {
      QJsonArray items = request.value("inventory").toArray();
      const QString problem = loadItems(items, QString());
      if (!problem.isEmpty()) return problem;
      request["inventory"] = items;
    }
    return QString();
  }

  // 7 Dec 2026 (owner's script checker gap 4): "mode" in a test file ("rlva" or "rlv") picks the RLV dialect, as
  // --mode does; --mode on the command line wins. It becomes lsl_run's "rlv_mode". Empty when fine.
  QString takeTestMode(QJsonObject& request, const Options& o)
  {
    if (request.contains("mode"))
    {
      const QJsonValue v = request.take("mode");
      Rlv::Mode mode = Rlv::Mode::Rlva;
      if (!v.isString() || !Rlv::parseMode(v.toString(), mode))
        return QStringLiteral("\"mode\" must be \"rlva\" (RLVa as in Firestorm, the default) or \"rlv\" (the RLV specification and Kokua).");
      if (request.contains("rlv_mode")) return QStringLiteral("Give \"mode\" or \"rlv_mode\", not both.");
      request["rlv_mode"] = Rlv::modeName(mode);
    }
    if (o.modeGiven) request["rlv_mode"] = Rlv::modeName(o.mode);
    return QString();
  }

  int commandRun(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--test", "--seconds", "--mode", "--language", "--seed", "--chaos"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.size() > 1) return usageError(QStringLiteral("run takes one script; give several in the test file's \"objects\"."));
    if (o.files.isEmpty() && o.test.isEmpty()) return usageError(QStringLiteral("run needs a .lsl file, or --test with a test file that has \"objects\"."));

    QJsonObject request;
    QJsonArray expects;
    QSet<QString> logTypes;
    QString rlvShown = QStringLiteral("all");
    const QString testName = o.test.isEmpty() ? QString() : displayName(o.test);
    QVector<Finding> findings;
    auto finish = [&](const QJsonObject& answer, int passedExpects, bool ran) {
      const int errors = count(findings, "error");
      const bool passed = ran && errors == 0;
      if (o.json)
      {
        QJsonArray list;
        for (const Finding& f : findings) list.append(findingJson(f));
        QJsonObject out{{"command", "run"}, {"level", ran ? LEVEL_SIMULATED : LEVEL_SYNTAX}, {"passed", passed}, {"simulation", QString::fromLatin1(SIMULATION_NOTE)}, {"findings", list},
                        {"expects", expects.size()}, {"expects_passed", passedExpects}};
        if (!answer.isEmpty()) out["answer"] = answer;
        printJson(out);
      }
      else
      {
        for (const Finding& f : findings) print(findingLine(f));
        print(QStringLiteral("RESULT run: %1 (%2 of %3 expectations met, %4) [%5]")
                .arg(passed ? "PASS" : "FAIL").arg(passedExpects).arg(expects.size()).arg(plural(errors, "error"), ran ? LEVEL_SIMULATED : LEVEL_SYNTAX));
      }
      return passed ? 0 : 1;
    };

    if (!o.test.isEmpty())
    {
      QString text;
      const QString problem = readText(o.test, MAX_TEST_FILE_BYTES, text);
      if (!problem.isEmpty()) return usageError(testName + QStringLiteral(": ") + problem);
      QJsonParseError error;
      const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
      if (error.error != QJsonParseError::NoError || !doc.isObject())
      {
        int line = 1, column = 1;
        for (int i = 0; i < error.offset && i < text.size(); ++i)
        {
          if (text.at(i) == QLatin1Char('\n')) { ++line; column = 1; }
          else ++column;
        }
        findings.push_back({testName, line, column, "error", "test-file",
                            doc.isNull() ? QStringLiteral("Not valid JSON: %1.").arg(error.errorString()) : QStringLiteral("The test file must be one JSON object.")});
        return finish(QJsonObject(), 0, false);
      }
      request = doc.object();
      if (request.contains("expect") && !request.value("expect").isArray())
      {
        findings.push_back({testName, 0, 0, "error", "test-file", QStringLiteral("\"expect\" must be a list of expectations.")});
        return finish(QJsonObject(), 0, false);
      }
      expects = request.take("expect").toArray();
      // "log_types": the log lines that are printed (and kept in the JSON answer); the expectations and the findings
      // still read the whole log, so a short log never hides an error or breaks an expectation
      if (request.contains("log_types"))
      {
        const QJsonValue v = request.take("log_types");
        const QJsonArray list = v.toArray();
        QString why;
        if (!v.isArray() || list.isEmpty() || list.size() > 64)
          why = QStringLiteral("\"log_types\" must be a list of 1 to 64 log entry types, such as [\"owner_say\", \"dialog\", \"error\"].");
        for (const QJsonValue& t : list)
        {
          if (!t.isString() || t.toString().isEmpty() || t.toString().size() > 40)
            why = QStringLiteral("\"log_types\" must hold log entry types as text, such as \"owner_say\".");
          else logTypes.insert(t.toString());
        }
        if (!why.isEmpty())
        {
          findings.push_back({testName, 0, 0, "error", "test-file", why});
          return finish(QJsonObject(), 0, false);
        }
      }
      // issue 650: "rlv" as in lsl_run (CONTROL.md, "Smaller answers"): true (the whole block), false (left out) or
      // "used"; it only shortens the --json answer, the expectations and the "RLV held" line read the whole state
      if (request.contains("rlv"))
      {
        const QJsonValue v = request.take("rlv");
        if (v.isBool()) rlvShown = v.toBool() ? QStringLiteral("all") : QStringLiteral("none");
        else if (v.toString() == QLatin1String("used")) rlvShown = QStringLiteral("used");
        else
        {
          findings.push_back({testName, 0, 0, "error", "test-file",
                              QStringLiteral("\"rlv\" must be true (the whole rlv block, the default), false (left out) or \"used\" (only when a script sent an RLV line or something is held).")});
          return finish(QJsonObject(), 0, false);
        }
      }
      if (expects.size() > MAX_EXPECTS)
      {
        findings.push_back({testName, 0, 0, "error", "test-file", QStringLiteral("At most %1 expectations.").arg(MAX_EXPECTS)});
        return finish(QJsonObject(), 0, false);
      }
      request.remove("note");
      {
        const QString why = takeTestMode(request, o);
        if (!why.isEmpty())
        {
          findings.push_back({testName, 0, 0, "error", "test-file", why});
          return finish(QJsonObject(), 0, false);
        }
      }
      for (const char* key : {"command", "source"})
        if (request.contains(key))
        {
          findings.push_back({testName, 0, 0, "error", "test-file", QStringLiteral("The test file cannot give \"%1\"; the script comes from the command line or \"objects\".").arg(key)});
          return finish(QJsonObject(), 0, false);
        }
      if (request.contains("objects") && !o.files.isEmpty())
        return usageError(QStringLiteral("give either a .lsl file or a test file with \"objects\", not both."));
      if (request.contains("objects") || request.contains("inventory"))
      {
        const QString fileProblem = loadObjectFiles(request, QFileInfo(o.test == QLatin1String("-") ? QStringLiteral(".") : o.test).dir());
        if (!fileProblem.isEmpty())
        {
          findings.push_back({testName, 0, 0, "error", "test-file", fileProblem});
          return finish(QJsonObject(), 0, false);
        }
      }
      if (!request.contains("objects") && o.files.isEmpty()) return usageError(QStringLiteral("the test file has no \"objects\", so give the .lsl file to run."));
    }

    QString scriptName;
    if (!o.files.isEmpty())
    {
      scriptName = displayName(o.files.first());
      QString source;
      const QString problem = readText(o.files.first(), lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
      if (!problem.isEmpty())
      {
        findings.push_back({scriptName, 0, 0, "error", "file", problem});
        return finish(QJsonObject(), 0, false);
      }
      request["source"] = source;
      if (isSlua(o, o.files.first())) request["language"] = QStringLiteral("slua");
    }
    if (o.seconds >= 0) request["seconds"] = o.seconds;
    if (o.seedGiven)
    {
      request["order"] = QStringLiteral("shuffle");
      request["seed"] = double(o.seed);
    }
    if (o.chaosGiven)
    {
      // the test file's chaos with this seed, or chaos with every fault
      QJsonObject chaos = request.value("chaos").toObject();
      chaos["seed"] = double(o.chaos);
      request["chaos"] = chaos;
    }
    // the whole log, unless the test file asks for less (Pingle-Works report after WP-14: a long run lost its end)
    if (!request.contains("log_limit")) request["log_limit"] = lsl::World::MAX_LOG_LIMIT;
    request["command"] = QStringLiteral("lsl_run");

    RlvState rlv;
    rlv.setMode(o.mode);
    const QJsonObject ranAnswer = lsl::Control::run(request, &rlv, nullptr);
    // issue 648: refused test inputs that a "log" expectation asks for are marked, the others become findings
    const QJsonObject answer = lsl::Expect::markExpectedRejections(expects, ranAnswer);
    // the name a finding of the whole run is under: the script, or the test file when it has several objects or no
    // script was named (item 12 of the OpenCollar stress test: "memory-near-limit" was written with an empty name)
    const QString runFile = (scriptName.isEmpty() || answer.value("objects").toArray().size() > 1) ? testName : scriptName;
    if (!answer.value("ok").toBool())
    {
      const QJsonArray errors = answer.value("errors").toArray();
      if (errors.isEmpty())
        findings.push_back({testName.isEmpty() ? scriptName : testName, 0, 0, "error", "run", answer.value("error").toString()});
      for (const QJsonValue& v : errors)
      {
        const QJsonObject d = v.toObject();
        const QString file = d.contains("object") ? QStringLiteral("%1 (object %2%3)").arg(testName, d.value("object").toString(),
                                                     d.contains("script") ? QStringLiteral(", script ") + d.value("script").toString() : QString())
                                                  : scriptName;
        findings.push_back({file, d.value("line").toInt(), d.value("column").toInt(), "error", "compile", d.value("message").toString()});
      }
      return finish(answer, 0, false);
    }

    const QJsonArray log = answer.value("log").toArray();
    if (!o.json)
    {
      print(QString::fromLatin1(SIMULATION_NOTE));
      int leftOut = 0;
      for (const QJsonValue& v : log)
      {
        if (!logTypes.isEmpty() && !logTypes.contains(v.toObject().value("type").toString())) { ++leftOut; continue; }
        print(logLine(v.toObject()));
      }
      if (leftOut > 0) print(QStringLiteral("LOG (%1 entries of other types left out by log_types)").arg(leftOut));
      if (answer.value("log_truncated").toBool())
        print(QStringLiteral("LOG (cut after %1 entries, at t=%2: the log was too long)").arg(compact(answer.value("log_limit")), compact(answer.value("log_cut_after"))));
      QString end = QStringLiteral("END time=%1 stopped=%2").arg(answer.value("time").toDouble(), 0, 'f', 3).arg(compact(answer.value("stopped")));
      if (answer.contains("state")) end += QStringLiteral(" state=%1 timer=%2 listens=%3").arg(answer.value("state").toString(), compact(answer.value("timer")), compact(answer.value("open_listens")));
      if (answer.contains("stop_reason")) end += QStringLiteral(" stop_reason=") + compact(answer.value("stop_reason"));
      // 8 Dec 2026: the run stopped at its seconds with events still waiting (more seconds would run them)
      if (answer.contains("events_waiting")) end += QStringLiteral(" waiting=") + compact(answer.value("events_waiting"));
      print(end);
      // the sandbox's memory report (Script Lab shows the same numbers): code plus the most the values used, against the limit
      for (const QJsonValue& v : answer.value("memory").toArray())
      {
        const QJsonObject m = v.toObject();
        print(QStringLiteral("MEMORY %1%2 peak=%3 limit=%4 percent=%5 code=%6 values=%7 (an estimate, within 5 percentage points in the eight scripts measured in Second Life)")
                .arg(answer.value("objects").toArray().size() > 1 ? m.value("object").toString() + QLatin1Char('/') : QString(), m.value("script").toString(),
                     compact(m.value("memory_peak")), compact(m.value("limit")), compact(m.value("memory_percent")), compact(m.value("code")), compact(m.value("memory_peak_values"))));
      }
      // OpenCollar stress test, 6 Dec 2026 (new item 3): with several scripts, the one closest to its limit on one line
      if (answer.value("memory").toArray().size() > 1 && answer.contains("memory_highest"))
      {
        const QJsonObject h = answer.value("memory_highest").toObject();
        print(QStringLiteral("MEMORY highest %1%2 peak=%3 limit=%4 percent=%5").arg(answer.value("objects").toArray().size() > 1 ? h.value("object").toString() + QLatin1Char('/') : QString(),
                                                                                  h.value("script").toString(), compact(h.value("memory_peak")), compact(h.value("limit")), compact(h.value("memory_percent"))));
      }
      // 29 Dec 2026: the script count and the reserved memory of an object with several scripts
      for (const QJsonValue& v : answer.value("script_load").toArray())
      {
        const QJsonObject l = v.toObject();
        print(QStringLiteral("SCRIPTS %1 count=%2 reserved=%3 (each script reserves its whole limit; llSetMemoryLimit lowers it)")
                .arg(l.value("object").toString(), compact(l.value("scripts")), compact(l.value("reserved"))));
      }
      // the L$ balances when the run counts them ("balance" options; Pingle-Works report after WP-14)
      for (const QJsonValue& v : answer.value("balances").toArray())
        print(QStringLiteral("BALANCE %1 L$%2 (simulated)").arg(v.toObject().value("name").toString(), compact(v.toObject().value("balance"))));
      const QJsonArray held = answer.value("rlv").toObject().value("state").toObject().value("restrictions").toArray();
      if (!held.isEmpty())
      {
        QStringList names;
        for (const QJsonValue& r : held)
        {
          const QJsonObject ro = r.toObject();
          names << (ro.value("option").toString().isEmpty() ? ro.value("behaviour").toString() : ro.value("behaviour").toString() + ":" + ro.value("option").toString());
        }
        print(QStringLiteral("RLV held: ") + names.join(QStringLiteral(", ")));
      }
    }
    // a script stopped by an error, a limit or an unsupported function, with its line
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      // the stop entries of the interpreter (llDie and a script that removed itself are normal ends)
      const QString kind = e.value("type").toString();
      if (!e.contains("message") || (kind != QLatin1String("error") && kind != QLatin1String("limit") && kind != QLatin1String("unsupported"))) continue;
      QString file = scriptName;
      if (e.contains("object")) file = QStringLiteral("%1 (object %2%3)").arg(testName, e.value("object").toString(),
                                                                           e.contains("script") ? QStringLiteral(", script ") + e.value("script").toString() : QString());
      // a function the sandbox does not run yet is the sandbox's gap, not the script's error
      findings.push_back({file, e.value("line").toInt(), e.value("column").toInt(), kind == QLatin1String("unsupported") ? "warning" : "error", QStringLiteral("runtime-") + kind,
                          e.value("message").toString()});
    }
    // issue 648: a test input that never reached a script (a dialog answer with no dialog open, a wrong object name)
    // fails the run, so a test meant to press a button cannot pass when the press was lost
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      if (!lsl::Expect::isRejectedInput(e) || e.value("rejection_expected").toBool()) continue;
      findings.push_back({testName.isEmpty() ? scriptName : testName, 0, 0, "error", "input-rejected",
                          QStringLiteral("The %1 input at t=%2%3 was rejected: %4 If the test wants this, add the expectation {\"log\": {\"type\": \"input\", \"error\": \"...\"}}.")
                            .arg(e.value("input").toString(), compact(e.value("t")),
                                 e.contains("name") ? QStringLiteral(" for \"%1\"").arg(e.value("name").toString()) : QString(), e.value("error").toString())});
    }
    // job 1 of the 6 Dec script checker list: an error shown on the debug channel (llDialog with 13 buttons) is a
    // script error in Second Life, so it fails the run too
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      if (!lsl::Expect::isDebugError(e) || e.value("error_expected").toBool()) continue;
      QString file = scriptName;
      if (e.contains("object")) file = QStringLiteral("%1 (object %2%3)").arg(testName, e.value("object").toString(),
                                                                           e.contains("script") ? QStringLiteral(", script ") + e.value("script").toString() : QString());
      findings.push_back({file, e.value("line").toInt(), e.value("column").toInt(), "error", "runtime-debug",
                          QStringLiteral("At t=%1 the script showed an error on the debug channel: %2 If the test wants this, add the expectation {\"log\": {\"type\": \"debug\", \"text\": \"...\"}}.")
                            .arg(compact(e.value("t")), e.value("text").toString().endsWith('.') ? e.value("text").toString() : e.value("text").toString() + '.')});
    }
    // OpenCollar stress test, 6 Dec 2026, items 1 and 2: an RLV line the viewer refused, or one the sandbox's cap did not
    // run, is a finding (a warning; no_errors fails on it), unless a "log" expectation names that rlv_command entry
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      if (!lsl::Expect::isRefusedRlv(e) || e.value("refusal_expected").toBool()) continue;
      const QString& file = runFile;
      if (e.value("limit").toBool())
      {
        findings.push_back({file, 0, 0, "warning", "rlv-line-limit",
                            QStringLiteral("At t=%1 %2").arg(compact(e.value("t")), e.value("error").toString())});
        continue;
      }
      QStringList why;
      if (e.contains("error")) why << e.value("error").toString();
      for (const QJsonValue& r : e.value("results").toArray())
        if (r.toObject().value("result").toString() == QLatin1String("failed"))
          why << QStringLiteral("@%1: %2").arg(r.toObject().value("command").toString(), r.toObject().value("reason").toString());
      findings.push_back({file, 0, 0, "warning", "rlv-refused",
                          QStringLiteral("At t=%1 the viewer refused the RLV line \"%2\": %3. If the test wants this, add the expectation {\"log\": {\"type\": \"rlv_command\", \"text\": \"...\"}}.")
                            .arg(compact(e.value("t")), e.value("text").toString().left(120), why.join(QStringLiteral("; ")))});
    }
    for (const QJsonValue& v : answer.value("warnings").toArray())
    {
      const QJsonObject w = v.toObject();
      // WP-08 task 37: a broken contract comes as an error
      findings.push_back({w.contains("object") || scriptName.isEmpty() ? testName : scriptName, w.value("line").toInt(), w.value("column").toInt(),
                          w.value("severity").toString() == QLatin1String("error") ? "error" : "warning",
                          w.contains("code") ? w.value("code").toString() : QStringLiteral("not-simulated"), w.value("message").toString()});
    }
    for (const QJsonValue& v : answer.value("memory_warnings").toArray())
    {
      const QJsonObject m = v.toObject();
      findings.push_back({runFile, 0, 0, "warning", "memory-near-limit",
                          QStringLiteral("%1: %2.").arg(m.value("script").toString(), m.value("memory_warning").toString())});
    }
    int met = 0;
    for (int i = 0; i < expects.size(); ++i)
    {
      const QJsonObject e = expects.at(i).toObject();
      const QString label = QStringLiteral("expect %1 %2").arg(i + 1).arg(compact(expects.at(i)));
      if (!expects.at(i).isObject())
      {
        findings.push_back({testName, 0, 0, "error", "test-file", label + QStringLiteral(": must be an object.")});
        continue;
      }
      QString problem;
      const QString why = lsl::Expect::check(e, answer, problem);
      if (!problem.isEmpty()) findings.push_back({testName, 0, 0, "error", "test-file", label + QStringLiteral(": ") + problem});
      else if (!why.isEmpty()) findings.push_back({testName, 0, 0, "error", "expect-failed", label + QStringLiteral(": ") + why + QStringLiteral(".")});
      else
      {
        ++met;
        if (!o.json) print(QStringLiteral("EXPECT ok %1").arg(label));
      }
    }
    QJsonObject shown = answer;
    if (rlvShown != QLatin1String("all") && shown.value("rlv").isObject())
    {
      const QJsonObject r = shown.value("rlv").toObject();
      const bool used = !r.value("lines").toArray().isEmpty() || !r.value("refused").toArray().isEmpty() ||
                        !r.value("state").toObject().value("restrictions").toArray().isEmpty();
      if (rlvShown == QLatin1String("none") || !used) shown.remove("rlv");
    }
    if (!logTypes.isEmpty())
    {
      QJsonArray kept;
      for (const QJsonValue& v : log)
        if (logTypes.contains(v.toObject().value("type").toString())) kept.append(v);
      shown["log"] = kept;
      shown["log_left_out"] = int(log.size() - kept.size());
    }
    return finish(shown, met, true);
  }

  // ---- scenario (.rlvtest, the same as pinglymotion_rlvtest) ----

  LabFolder::Linkset idleObject(const QString& name)
  {
    LabFolder::Linkset ls;
    ls.name = name.left(LabFolder::MAX_NAME);
    ls.folder = QStringLiteral("/scenario/") + ls.name;
    ls.prims.push_back({1, QStringLiteral("Root"), QString(), QString()});
    ls.scripts.push_back({QStringLiteral("idle"), QStringLiteral("idle.lsl"), 1, QStringLiteral("default { state_entry() { } }")});
    return ls;
  }

  int commandScenario(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--objects", "--mode"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.isEmpty()) return usageError(QStringLiteral("scenario needs a .rlvtest file or a folder of them."));
    if (!o.objects.isEmpty() && !QFileInfo(o.objects).isDir()) return usageError(QStringLiteral("--objects needs a folder."));
    QStringList files;
    for (const QString& a : o.files)
    {
      const QFileInfo info(a);
      if (info.isDir())
        for (const QFileInfo& f : QDir(a).entryInfoList({QStringLiteral("*.rlvtest")}, QDir::Files, QDir::Name)) files << f.filePath();
      else if (info.isFile()) files << a;
      else return usageError(a + QStringLiteral(": there is no such file or folder."));
    }
    if (files.isEmpty()) return usageError(QStringLiteral("no .rlvtest file found."));
    QVector<Finding> findings;
    QJsonArray results;
    int passedCount = 0;
    for (const QString& path : files)
    {
      const QFileInfo info(path);
      const QString name = info.completeBaseName();
      QString text;
      const QString problem = readText(path, LabRecipe::MAX_FILE_BYTES, text);
      QJsonObject result{{"file", path}, {"name", name}};
      if (!problem.isEmpty())
      {
        findings.push_back({path, 0, 0, "error", "file", problem});
        result["passed"] = false;
        results.append(result);
        continue;
      }
      const LabRecipe::Result parsed = LabRecipe::parse(text);
      if (!parsed.ok())
      {
        // "Line 3: ..." gives the place
        int line = 0;
        if (parsed.error.startsWith(QLatin1String("Line ")))
          line = parsed.error.mid(5, parsed.error.indexOf(QLatin1Char(':')) - 5).toInt();
        findings.push_back({path, line, 1, "error", "scenario-file", parsed.error});
        result["passed"] = false;
        results.append(result);
        continue;
      }
      QDir folder(info.dir().filePath(name));
      if (!o.objects.isEmpty() && QFileInfo(QDir(o.objects).filePath(name)).isDir()) folder = QDir(QDir(o.objects).filePath(name));
      const LabFolder::Linkset object = folder.exists() ? LabFolder::open(folder.absolutePath(), true) : idleObject(name);
      const LabRecipe::Replay replay = LabRecipe::replay(object, QJsonObject(), *parsed.value, o.mode);
      bool ok = true;
      if (!replay.ran)
      {
        findings.push_back({path, 0, 0, "error", "scenario-not-run", QStringLiteral("The object did not run: ") + replay.error});
        ok = false;
      }
      else
      {
        for (const LabRecipe::Failure& f : replay.failures)
          findings.push_back({path, f.line, 1, "error", "expect-failed", f.text});
        for (const LabRecipe::Fact& f : replay.facts)
          if (f.key.startsWith(QLatin1String("step:"))) findings.push_back({path, 0, 0, "warning", "step-skipped", QStringLiteral("%1 is %2.").arg(f.subject, f.state)});
        if (!replay.passed()) ok = false;
        else if (replay.expects == 0)
        {
          findings.push_back({path, 0, 0, "error", "scenario-empty", QStringLiteral("The scenario has no expect line, so it tests nothing.")});
          ok = false;
        }
      }
      result["passed"] = ok;
      result["expects"] = replay.expects;
      results.append(result);
      if (ok) ++passedCount;
    }
    const bool passed = passedCount == files.size();
    if (o.json)
    {
      QJsonArray list;
      for (const Finding& f : findings) list.append(findingJson(f));
      printJson(QJsonObject{{"command", "scenario"}, {"level", LEVEL_SIMULATED}, {"passed", passed}, {"simulation", QString::fromLatin1(SIMULATION_NOTE)}, {"scenarios", results}, {"findings", list}});
    }
    else
    {
      print(QString::fromLatin1(SIMULATION_NOTE));
      for (const QJsonValue& v : results)
      {
        const QJsonObject r = v.toObject();
        print(QStringLiteral("%1 %2").arg(r.value("passed").toBool() ? "PASS" : "FAIL", r.value("file").toString()));
      }
      for (const Finding& f : findings) print(findingLine(f));
      print(QStringLiteral("RESULT scenario: %1 (%2 of %3 scenarios passed) [%4]").arg(passed ? "PASS" : "FAIL").arg(passedCount).arg(files.size()).arg(LEVEL_SIMULATED));
    }
    return passed ? 0 : 1;
  }

  // ---- crawl: press every button of every menu (WP-29, Pingle-Works issue 651) ----

  int commandVersion(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (!o.files.isEmpty()) return usageError(QStringLiteral("version takes no file."));
    if (o.json) printJson(versionInfo());
    else print(versionLines());
    return 0;
  }

  int help()
  {
    print(QStringLiteral(
      "Pingly LSL/RLV Script Checker (command: pinglyscript) - check and run Second Life scripts without a window (PinglyMotion's Script Lab core)\n"
      "\n"
      "IMPORTANT: \"run\" and \"scenario\" use a sandbox, a SIMULATION with a simulated clock. It is NOT\n"
      "Second Life. A script that passes here can still behave differently in Second Life: test it there too.\n"
      "\n"
      "Commands:\n"
      "  pinglyscript check <file.lsl|file.luau> ... [--strict] [--language lsl|slua] [--json]\n"
      "      Compiles each script as Second Life does and adds lint warnings, without running it.\n"
      "      .luau and .slua files are SLua (Second Life's Lua), compiled by Linden Lab's SLua engine.\n"
      "  pinglyscript run <file.lsl|file.luau> [--test <test.json>] [--seconds N] [--seed N] [--chaos N] [--mode rlva|rlv] [--language lsl|slua] [--json]\n"
      "  pinglyscript run --test <test.json> [--seconds N] [--seed N] [--chaos N] [--mode rlva|rlv] [--json]\n"
      "      Runs the script in the sandbox (default 10 simulated seconds) and prints the event log.\n"      "      --seed N runs the scripts in a shuffled order with that seed (order \"shuffle\" of the test file).\n"
      "      The test file is JSON: any lsl_run option (inputs, seconds, avatars, objects with \"file\", ...)\n"
      "      and \"expect\": a list such as [{\"said\":\"Ready\"}, {\"restriction\":\"detach\"}, {\"state\":\"locked\"}].\n"
      "      Expect keys: said, not_said (with exact), log, no_log, state, stopped, timer, listens,\n"
      "      restriction, no_restriction (with avatar), linkset_data (with object), dialog_buttons, no_errors,\n"
      "      max_memory (bytes: the most memory any script used), no_memory_warning, balance (with avatar),\n"
      "      owner (with object), inventory (with avatar or object).\n"
      "      log_types (in the test file): [\"owner_say\", \"dialog\"] prints only the log lines of those types;\n"
      "      the expectations and the error findings still read the whole log.\n"
      "      rlv (in the test file): false leaves the rlv block out of the --json answer, \"used\" keeps it only\n"
      "      when a script sent an RLV line or something is held.\n"
      "      A test input that is rejected (a dialog answer with no dialog open, a wrong object) is the error\n"
      "      input-rejected, unless an expectation {\"log\": {\"type\": \"input\", \"error\": \"...\"}} asks for it.\n"
      "  pinglyscript rlv <file> ... [--mode rlva|rlv] [--strict] [--json]\n"
      "      Checks RLV lines: a text file with one @ line per line (# and // lines are skipped),\n"
      "      or the llOwnerSay(\"@...\") text of a .lsl script. Mode rlva (Firestorm) is the default.\n"
      "  pinglyscript scenario <file.rlvtest|folder> ... [--objects <folder>] [--mode rlva|rlv] [--json]\n"
      "      Runs .rlvtest scenarios against a script folder (docs/SCRIPT_LAB.md).\n"
      "  pinglyscript crawl <file.lsl> [--test <test.json>] [--entry touch|touch:<object>|<input JSON>]\n"
      "                     [--textbox \"<part of the prompt>=<answer>\"] [--max-runs N] [--mode rlva|rlv] [--json]\n"
      "  pinglyscript crawl --test <test.json> [...]\n"
      "      Presses every button of every menu (llDialog) the script shows, each press in a fresh run,\n"
      "      starting from the entry input (default: a touch), and lists each DIALOG and these findings:\n"
      "      dialog-no-close, dialog-no-back, button-silent, blank-slot (warnings), input-rejected,\n"
      "      no-dialog and runtime-<kind> (errors), crawl-incomplete when a limit stopped it.\n"
      "  pinglyscript compare <old> <new> [--seconds N] [--mode rlva|rlv] [--json]\n"
      "      Runs two versions (two .lsl scripts or two test files) and shows them side by side:\n"
      "      start-up time, events, chat lines, link messages, RLV lines, dialogs, memory, findings.\n"
      "  pinglyscript suite [<folder>] [--changed] [--repeat N] [--chaos N] [--seed N] [--cover] [--mutate] [--junit <file>] [--store <folder>]\n"
      "                     [--no-store] [--strict] [--mode rlva|rlv] [--json]\n"
      "      Test Center: finds every script (.lsl, .luau, .slua), test file (<name>.pinglytest.json,\n"
      "      <name>.pinglycrawl.json) and scenario (.rlvtest) below the folder and runs check, rlv, run, crawl\n"
      "      and scenario on them. Keeps the results on this computer in <folder>/.pinglytest/ (one JSON per\n"
      "      run, last.junit.xml, a cache by file content). --changed runs only what changed since a run\n"
      "      before; --repeat N runs each test file N more times in shuffled script orders and fails a test\n"
      "      whose answer changes. --cover adds a coverage case, --mutate a mutation case. Optional\n"
      "      pinglysuite.json: exclude, expect_fail, objects, strict, mode, coverage (goals in percent).\n"
      "  pinglyscript cover [<file.lsl>] --test <test.json> [--test ...] [--min P] [--json]\n"
      "      Runs the tests and shows which lines, branches (an if true and false), event handlers, functions,\n"
      "      states and state changes of each LSL script they reached (NOT RUN, BRANCH, STATE lines).\n"
      "      --min P: exit 1 when fewer than P % of the lines ran.\n"
      "  pinglyscript mutate [<file.lsl>] --test <test.json> [--test ...] [--max N] [--min-score P] [--json]\n"
      "      Mutation test: makes small changes to the scripts (< to <=, + to -, TRUE to FALSE, a statement\n"
      "      removed, ...) on lines the tests run, runs the tests on each and lists the SURVIVED ones no test\n"
      "      noticed. --max N mutants (default 40); --min-score P: exit 1 below P % killed.\n"
      "  pinglyscript states <file.lsl> ... [--test <test.json>] [--dot] [--json]\n"
      "      The state graph: every state and \"state x;\" change, unreachable states; with --test how often\n"
      "      each change was taken. --dot writes Graphviz DOT.\n"
      "  pinglyscript capabilities [--json]\n"
      "      What this build can do: version, codes, expect keys, how many LSL functions run.\n"
      "  pinglyscript version [--json]     (also --version)\n"
      "      Which build this is: the full version, the commit, the build time and where it was built.\n"
      "  pinglyscript help\n"
      "\n"
      "A file name \"-\" reads standard input (check, run, rlv).\n"
      "\n"
      "Output: one finding per line, \"<file>:<line>:<column>: <error|warning> <code>: <message>\",\n"
      "then a last line \"RESULT <command>: PASS|FAIL (...) [level]\". run also prints LOG, END and EXPECT lines.\n"
      "The level says how sure the answer is: syntax-checked (check), source-checked (rlv: the RLVa source and\n"
      "the RLV specification), simulated (run, scenario). Only the answers listed by capabilities were compared with Second Life.\n"
      "Codes: compile, not-simulated, a lint id (unused-local, unreachable, ...), rlv-syntax, rlv-unknown,\n"
      "rlv-param, rlv-option, rlv-no-key, rlv-refused, rlv-line-limit, listen-growing, runtime-<kind>, expect-failed, test-file, scenario-file, file, and the crawl codes.\n"
      "With --json the answer is one JSON object with the same findings.\n"
      "Exit code: 0 passed, 1 errors or failed expectations, 2 the command line was wrong.\n"
      "--strict: warnings count as failures too.\n"
      "\n"
      "More: docs/SCRIPT_CLI.md"));
    return 0;
  }
} // namespace pscli

using namespace pscli;

int pinglyscriptRun(const QStringList& arguments, QString* output)
{
  // the sink is put back on every return, so a caller's text never stays in use after the call
  struct Sink
  {
    QString* before;
    explicit Sink(QString* to) : before(outputSink) { outputSink = to; }
    ~Sink() { outputSink = before; }
  } sink(output);
  QStringList args = arguments;
  if (args.isEmpty()) { help(); return 2; }
  const QString command = args.takeFirst();
  if (command == QLatin1String("help") || command == QLatin1String("--help") || command == QLatin1String("-h")) return help();
  if (command == QLatin1String("check")) return commandCheck(args);
  if (command == QLatin1String("run")) return commandRun(args);
  if (command == QLatin1String("rlv")) return commandRlv(args);
  if (command == QLatin1String("scenario")) return commandScenario(args);
  if (command == QLatin1String("crawl")) return commandCrawl(args);
  if (command == QLatin1String("compare")) return commandCompare(args);
  if (command == QLatin1String("suite")) return suite::run(args, [](const QString& line) { print(line); });
  if (command == QLatin1String("cover")) return pinglyscriptCover(args, outputSink);
  if (command == QLatin1String("mutate")) return pinglyscriptMutate(args, outputSink);
  if (command == QLatin1String("states")) return pinglyscriptStates(args, outputSink);
  if (command == QLatin1String("relay-check")) return pinglyscriptRelayCheck(args, outputSink);
  if (command == QLatin1String("stranger")) return pinglyscriptStranger(args, outputSink);
  if (command == QLatin1String("capabilities")) return commandCapabilities(args);
  if (command == QLatin1String("version") || command == QLatin1String("--version") || command == QLatin1String("-V")) return commandVersion(args);
  return usageError(QStringLiteral("unknown command \"%1\". Commands: check, run, rlv, scenario, crawl, compare, suite, cover, mutate, states, relay-check, stranger, capabilities, version, help.").arg(command.left(40)));
}

#ifndef PINGLYSCRIPT_NO_MAIN
int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  return pinglyscriptRun(app.arguments().mid(1));
}
#endif
