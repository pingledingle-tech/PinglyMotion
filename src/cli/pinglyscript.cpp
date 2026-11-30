/*
 * PinglyMotion - pinglyscript, a command-line tool without a window for LSL scripts and RLV lines
 *
 *   pinglyscript check <file.lsl> ...            errors and warnings, without running
 *   pinglyscript run <file.lsl> [--test <t.json>] run one script in the sandbox, with inputs and expectations
 *   pinglyscript rlv <file> ...                   check RLV lines (a text file of @ lines, or the @ text of a .lsl)
 *   pinglyscript scenario <file.rlvtest|folder>   run .rlvtest scenarios (as pinglymotion_rlvtest)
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

#include "scriptlab/labfolder.h"
#include "scriptlab/labrecipe.h"
#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/lint.h"
#include "scriptlab/lsl/parser.h"
#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvcommand.h"
#include "scriptlab/rlvstate.h"

namespace
{
  const char* const SIMULATION_NOTE =
    "Simulation: a sandbox with a simulated clock, not Second Life. Test the final script in Second Life too.";
  // How sure an answer is (job 4 of the plan, docs/SCRIPT_CLI.md, "How sure an answer is"). Nothing is
  // "live-verified" yet: no LSL or RLV answer of this tool has been compared with real Second Life.
  const char* const LEVEL_SYNTAX = "syntax-checked";   // the compiler rules, from Linden Lab's definitions
  const char* const LEVEL_SOURCE = "source-checked";   // the RLV table, compared with RLVa's source and the RLV specification
  const char* const LEVEL_SIMULATED = "simulated";     // a run in the sandbox
  const qint64 MAX_TEST_FILE_BYTES = 1048576;
  const qint64 MAX_RLV_FILE_BYTES = 1048576;
  const int MAX_EXPECTS = 200;

  void print(const QString& text)
  {
    std::fputs(text.toUtf8().constData(), stdout);
    std::fputc('\n', stdout);
  }

  void printJson(const QJsonObject& object)
  {
    print(QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented)).trimmed());
  }

  QString compact(const QJsonValue& value)
  {
    if (value.isString()) return QString::fromUtf8(QJsonDocument(QJsonArray{value}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
    if (value.isArray()) return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    if (value.isObject()) return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    if (value.isBool()) return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isDouble())
    {
      const double d = value.toDouble();
      if (std::isfinite(d) && d == std::floor(d) && std::fabs(d) < 1e15) return QString::number(qint64(d));
      return QString::number(d, 'g', 10);
    }
    return QStringLiteral("null");
  }

  // ---- one finding ----

  struct Finding
  {
    QString file;
    int line = 0;       // 0: the whole file
    int column = 0;
    QString severity;   // "error" or "warning"
    QString code;       // stable, for example "compile", "unused-local", "rlv-unknown"
    QString message;
  };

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

  struct Options
  {
    bool json = false;
    bool strict = false;
    QString test;
    QString objects;
    double seconds = -1.0;
    Rlv::Mode mode = Rlv::Mode::Rlva;
    QStringList files;
    QString error;
  };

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
      }
      else o.files << a;
    }
    return o;
  }

  int usageError(const QString& message)
  {
    print(QStringLiteral("usage error: ") + message);
    print(QStringLiteral("Run \"pinglyscript help\" for the commands."));
    return 2;
  }

  // ---- check ----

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
    const Options o = readOptions(args, {"--json", "--strict"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.isEmpty()) return usageError(QStringLiteral("check needs at least one .lsl file (or - for standard input)."));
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
      else found = checkSource(name, source, &states);
      const int errors = count(found, "error");
      QJsonArray list;
      for (const Finding& f : found) list.append(findingJson(f));
      files.append(QJsonObject{{"file", name}, {"valid", errors == 0}, {"errors", errors}, {"warnings", count(found, "warning")}, {"states", states}, {"findings", list}});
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
          if (w.id.startsWith(QLatin1String("rlv-"))) all.push_back({name, w.line, w.column, "error", w.id, w.message});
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

  const QStringList& chatTypes()
  {
    static const QStringList types = {"owner_say", "say", "whisper", "shout", "region_say", "region_say_to", "instant_message"};
    return types;
  }

  // a value in the log matches the wanted one: text contains it (any case), numbers and true/false are equal,
  // a list holds every wanted item, an object has every wanted field
  bool matches(const QJsonValue& have, const QJsonValue& want)
  {
    if (want.isString()) return have.isString() && have.toString().contains(want.toString(), Qt::CaseInsensitive);
    if (want.isDouble()) return have.isDouble() && std::fabs(have.toDouble() - want.toDouble()) < 1e-6;
    if (want.isBool()) return have.isBool() && have.toBool() == want.toBool();
    if (want.isArray())
    {
      if (!have.isArray()) return false;
      for (const QJsonValue& w : want.toArray())
      {
        bool found = false;
        for (const QJsonValue& h : have.toArray())
          if (matches(h, w)) { found = true; break; }
        if (!found) return false;
      }
      return true;
    }
    if (want.isObject())
    {
      if (!have.isObject()) return false;
      const QJsonObject h = have.toObject();
      const QJsonObject w = want.toObject();
      for (auto it = w.begin(); it != w.end(); ++it)
        if (!h.contains(it.key()) || !matches(h.value(it.key()), it.value())) return false;
      return true;
    }
    return have.isNull();
  }

  bool logHas(const QJsonArray& log, const QJsonObject& want)
  {
    for (const QJsonValue& e : log)
      if (matches(e, want)) return true;
    return false;
  }

  bool said(const QJsonArray& log, const QString& text, bool exact)
  {
    for (const QJsonValue& v : log)
    {
      const QJsonObject e = v.toObject();
      if (!chatTypes().contains(e.value("type").toString())) continue;
      const QString t = e.value("text").toString();
      if (exact ? t == text : t.contains(text, Qt::CaseInsensitive)) return true;
    }
    return false;
  }

  bool holds(const QJsonObject& answer, const QString& wanted)
  {
    const QJsonArray list = answer.value("rlv").toObject().value("state").toObject().value("restrictions").toArray();
    for (const QJsonValue& v : list)
    {
      const QJsonObject r = v.toObject();
      const QString option = r.value("option").toString();
      const QString key = option.isEmpty() ? r.value("behaviour").toString() : r.value("behaviour").toString() + ":" + option;
      if (key.compare(wanted, Qt::CaseInsensitive) == 0) return true;
    }
    return false;
  }

  // linkset data of the first object (or of the named one)
  QJsonObject linksetData(const QJsonObject& answer, const QString& object)
  {
    for (const QJsonValue& v : answer.value("objects").toArray())
    {
      const QJsonObject o = v.toObject();
      if (object.isEmpty() || o.value("name").toString() == object) return o.value("linkset_data").toObject().value("pairs").toObject();
    }
    return QJsonObject();
  }

  const QStringList& expectKeys()
  {
    static const QStringList keys = {"said", "not_said", "exact", "log", "no_log", "state", "stopped", "timer", "listens",
                                     "restriction", "no_restriction", "linkset_data", "object", "dialog_buttons", "no_errors", "note"};
    return keys;
  }

  // Field names a log entry can have (the table in docs/CONTROL.md, "lsl_run"). A name outside it, and not in this
  // run's log either, is almost always a typo, and for no_log it would make the expectation pass for nothing.
  const QSet<QString>& logFields()
  {
    static const QSet<QString> fields = {
    "accept", "action", "address", "agent_rot", "allow", "allow_drop", "alpha", "amount", "animation",
    "animation_override", "animation_start", "answer", "applied", "arc", "args", "at", "at_root", "avatar",
    "bad_value", "body", "break", "break_all", "brush", "buttons", "by", "bytes", "canned", "channel", "clear",
    "close", "closed", "color", "column", "command", "controls", "create", "damage", "data", "dataserver",
    "dataserver_request", "debug", "degrees", "delay", "delete", "delete_found", "deleted", "denied", "description",
    "dest", "die", "email", "email_check", "email_sent", "enabled", "error", "event", "event_dropped", "face",
    "folder", "forward", "found", "frames", "fullbright", "function", "get", "give_inventory", "give_inventory_list",
    "give_money", "given", "glow", "granted", "handle", "headers", "hold", "http_request", "http_server_response",
    "id", "idata", "input", "instant_message", "inventory", "item", "items", "keyframed", "kind", "land_edit", "left",
    "limit", "linden_dollars", "line", "link", "linked", "linkset_data", "listen", "loaded", "loop", "mask",
    "material", "message", "message_linked", "method", "mimetype", "missing", "mode", "money", "name", "name_exists",
    "names", "new", "no_media", "no_reply", "no_source", "none", "not_found", "not_owner", "note", "notecard", "num",
    "object", "object_animation", "objects", "offset", "ok", "online", "op", "open", "other_owner_attachment",
    "owner_say", "param", "params", "parent", "pass_on", "pattern", "pause", "permissions", "phantom", "physics",
    "ping_pong", "play", "position", "prim", "prim_media", "prims", "query", "range", "rate", "recorded",
    "recorded_only", "refused", "release", "released", "remote_data", "remote_load", "remote_pin", "remove",
    "removed", "replaced", "replies", "reply", "reply_delayed", "reply_lost", "request", "reset", "reset_other",
    "restrictions", "result", "results", "reverse", "rez", "rlv_command", "root", "rotation", "running", "say",
    "script", "script_state", "scripts", "sdata", "seconds", "secure", "send", "sense", "sensor", "sensor_remove",
    "sensor_set", "sent", "separated", "set", "set_region", "sit_target", "sit_text", "size", "size_m", "sleep",
    "start", "state", "status", "stop", "subject", "t", "take", "target", "temp_on_rez", "text", "texture",
    "throttled", "timed_out", "timer_set", "to", "too_far", "too_long", "too_many_scripts", "transaction",
    "transfers", "truncated_at", "type", "unknown_channel", "unknown_message", "unknown_request", "unknown_target",
    "unsit", "unsupported", "url", "url_release", "url_request", "used", "value", "velocity", "write", "wrong_pin"
    };
    return fields;
  }

  // the first field of a log expectation that no log entry can have, or an empty string
  QString unknownLogField(const QJsonArray& log, const QJsonObject& want)
  {
    for (auto it = want.begin(); it != want.end(); ++it)
    {
      if (logFields().contains(it.key())) continue;
      bool seen = false;
      for (const QJsonValue& v : log)
        if (v.toObject().contains(it.key())) { seen = true; break; }
      if (!seen) return it.key();
    }
    return QString();
  }

  // checks one expectation against the run's answer; empty when met, otherwise why not.
  // 'problem' is set instead when the expectation itself is wrong.
  QString checkExpect(const QJsonObject& e, const QJsonObject& answer, QString& problem)
  {
    for (auto it = e.begin(); it != e.end(); ++it)
      if (!expectKeys().contains(it.key()))
      {
        problem = QStringLiteral("unknown key \"%1\". Keys: %2.").arg(it.key().left(40), expectKeys().join(QStringLiteral(", ")));
        return QString();
      }
    const QJsonArray log = answer.value("log").toArray();
    const bool exact = e.value("exact").toBool(false);
    QStringList failed;
    bool any = false;
    if (e.contains("said"))
    {
      any = true;
      if (!e.value("said").isString()) { problem = "\"said\" must be text."; return QString(); }
      if (!said(log, e.value("said").toString(), exact)) failed << QStringLiteral("no chat line %1 \"%2\"").arg(exact ? "equal to" : "containing", e.value("said").toString());
    }
    if (e.contains("not_said"))
    {
      any = true;
      if (!e.value("not_said").isString()) { problem = "\"not_said\" must be text."; return QString(); }
      if (said(log, e.value("not_said").toString(), exact)) failed << QStringLiteral("a chat line %1 \"%2\" was said").arg(exact ? "equal to" : "containing", e.value("not_said").toString());
    }
    if (e.contains("log"))
    {
      any = true;
      if (!e.value("log").isObject()) { problem = "\"log\" must be an object, for example {\"type\":\"dialog\"}."; return QString(); }
      { const QString bad = unknownLogField(log, e.value("log").toObject());
        if (!bad.isEmpty()) { problem = QStringLiteral("\"log\" names the field \"%1\", which no log entry has (a typo? see the log table in CONTROL.md).").arg(bad.left(40)); return QString(); } }
      if (!logHas(log, e.value("log").toObject())) failed << QStringLiteral("no log entry matching %1").arg(compact(e.value("log")));
    }
    if (e.contains("no_log"))
    {
      any = true;
      if (!e.value("no_log").isObject()) { problem = "\"no_log\" must be an object, for example {\"type\":\"error\"}."; return QString(); }
      { const QString bad = unknownLogField(log, e.value("no_log").toObject());
        if (!bad.isEmpty()) { problem = QStringLiteral("\"no_log\" names the field \"%1\", which no log entry has (a typo? see the log table in CONTROL.md).").arg(bad.left(40)); return QString(); } }
      if (logHas(log, e.value("no_log").toObject())) failed << QStringLiteral("a log entry matches %1").arg(compact(e.value("no_log")));
    }
    if (e.contains("no_errors"))
    {
      any = true;
      bool stoppedBadly = false;
      for (const QJsonValue& v : log)
      {
        const QJsonObject entry = v.toObject();
        const QString kind = entry.value("type").toString();
        if (entry.contains("message") && (kind == QLatin1String("error") || kind == QLatin1String("limit"))) stoppedBadly = true;
      }
      if (e.value("no_errors").toBool(true) && stoppedBadly) failed << QStringLiteral("the script stopped with an error");
    }
    if (e.contains("state"))
    {
      any = true;
      if (!answer.contains("state")) { problem = "\"state\" only works with one script (not with \"objects\")."; return QString(); }
      if (answer.value("state").toString() != e.value("state").toString())
        failed << QStringLiteral("the state is \"%1\", not \"%2\"").arg(answer.value("state").toString(), e.value("state").toString());
    }
    if (e.contains("stopped"))
    {
      any = true;
      if (answer.value("stopped").toBool() != e.value("stopped").toBool())
        failed << QStringLiteral("stopped is %1").arg(compact(answer.value("stopped")));
    }
    if (e.contains("timer"))
    {
      any = true;
      if (!answer.contains("timer")) { problem = "\"timer\" only works with one script (not with \"objects\")."; return QString(); }
      if (!matches(answer.value("timer"), e.value("timer"))) failed << QStringLiteral("the timer is %1").arg(compact(answer.value("timer")));
    }
    if (e.contains("listens"))
    {
      any = true;
      if (!answer.contains("open_listens")) { problem = "\"listens\" only works with one script (not with \"objects\")."; return QString(); }
      if (!matches(answer.value("open_listens"), e.value("listens"))) failed << QStringLiteral("%1 listens are open").arg(compact(answer.value("open_listens")));
    }
    if (e.contains("restriction"))
    {
      any = true;
      if (!holds(answer, e.value("restriction").toString())) failed << QStringLiteral("the RLV restriction %1 is not held at the end").arg(e.value("restriction").toString());
    }
    if (e.contains("no_restriction"))
    {
      any = true;
      if (holds(answer, e.value("no_restriction").toString())) failed << QStringLiteral("the RLV restriction %1 is still held at the end").arg(e.value("no_restriction").toString());
    }
    if (e.contains("linkset_data"))
    {
      any = true;
      if (!e.value("linkset_data").isObject()) { problem = "\"linkset_data\" must be an object of keys and values."; return QString(); }
      const QJsonObject data = linksetData(answer, e.value("object").toString());
      const QJsonObject want = e.value("linkset_data").toObject();
      for (auto it = want.begin(); it != want.end(); ++it)
        if (!data.contains(it.key()) || data.value(it.key()).toString() != it.value().toString())
          failed << QStringLiteral("linkset data \"%1\" is %2").arg(it.key(), data.contains(it.key()) ? compact(data.value(it.key())) : QStringLiteral("not set"));
    }
    if (e.contains("dialog_buttons"))
    {
      any = true;
      const QJsonArray buttons = answer.value("dialog").toObject().value("buttons").toArray();
      const QJsonArray want = e.value("dialog_buttons").toArray();
      bool same = buttons.size() == want.size();
      for (int i = 0; same && i < want.size(); ++i) same = buttons.at(i).toString() == want.at(i).toString();
      if (!same) failed << QStringLiteral("the last dialog's buttons are %1").arg(compact(buttons));
    }
    if (!any) problem = QStringLiteral("it checks nothing. Keys: %1.").arg(expectKeys().join(QStringLiteral(", ")));
    return failed.join(QStringLiteral("; "));
  }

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
      QString text;
      const QString problem = readText(base.filePath(rel), lsl::Lexer::MAX_SOURCE_CHARS * 4, text);
      if (!problem.isEmpty()) return rel + QStringLiteral(": ") + problem;
      total += text.size();
      if (total > lsl::Control::MAX_TOTAL_SOURCE_CHARS) return QStringLiteral("the scripts are too long together.");
      o.remove("file");
      o["source"] = text;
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
      objects[i] = o;
    }
    request["objects"] = objects;
    return QString();
  }

  int commandRun(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json", "--test", "--seconds", "--mode"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (o.files.size() > 1) return usageError(QStringLiteral("run takes one script; give several in the test file's \"objects\"."));
    if (o.files.isEmpty() && o.test.isEmpty()) return usageError(QStringLiteral("run needs a .lsl file, or --test with a test file that has \"objects\"."));

    QJsonObject request;
    QJsonArray expects;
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
      if (expects.size() > MAX_EXPECTS)
      {
        findings.push_back({testName, 0, 0, "error", "test-file", QStringLiteral("At most %1 expectations.").arg(MAX_EXPECTS)});
        return finish(QJsonObject(), 0, false);
      }
      request.remove("note");
      for (const char* key : {"command", "source"})
        if (request.contains(key))
        {
          findings.push_back({testName, 0, 0, "error", "test-file", QStringLiteral("The test file cannot give \"%1\"; the script comes from the command line or \"objects\".").arg(key)});
          return finish(QJsonObject(), 0, false);
        }
      if (request.contains("objects"))
      {
        if (!o.files.isEmpty()) return usageError(QStringLiteral("give either a .lsl file or a test file with \"objects\", not both."));
        const QString fileProblem = loadObjectFiles(request, QFileInfo(o.test == QLatin1String("-") ? QStringLiteral(".") : o.test).dir());
        if (!fileProblem.isEmpty())
        {
          findings.push_back({testName, 0, 0, "error", "test-file", fileProblem});
          return finish(QJsonObject(), 0, false);
        }
      }
      else if (o.files.isEmpty()) return usageError(QStringLiteral("the test file has no \"objects\", so give the .lsl file to run."));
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
    }
    if (o.seconds >= 0) request["seconds"] = o.seconds;
    request["command"] = QStringLiteral("lsl_run");

    RlvState rlv;
    rlv.setMode(o.mode);
    const QJsonObject answer = lsl::Control::run(request, &rlv, nullptr);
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
      for (const QJsonValue& v : log) print(logLine(v.toObject()));
      if (answer.value("log_truncated").toBool()) print(QStringLiteral("LOG (cut: the log was too long)"));
      QString end = QStringLiteral("END time=%1 stopped=%2").arg(answer.value("time").toDouble(), 0, 'f', 3).arg(compact(answer.value("stopped")));
      if (answer.contains("state")) end += QStringLiteral(" state=%1 timer=%2 listens=%3").arg(answer.value("state").toString(), compact(answer.value("timer")), compact(answer.value("open_listens")));
      if (answer.contains("stop_reason")) end += QStringLiteral(" stop_reason=") + compact(answer.value("stop_reason"));
      print(end);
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
    for (const QJsonValue& v : answer.value("warnings").toArray())
    {
      const QJsonObject w = v.toObject();
      findings.push_back({w.contains("object") ? testName : scriptName, w.value("line").toInt(), w.value("column").toInt(), "warning", "not-simulated", w.value("message").toString()});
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
      const QString why = checkExpect(e, answer, problem);
      if (!problem.isEmpty()) findings.push_back({testName, 0, 0, "error", "test-file", label + QStringLiteral(": ") + problem});
      else if (!why.isEmpty()) findings.push_back({testName, 0, 0, "error", "expect-failed", label + QStringLiteral(": ") + why + QStringLiteral(".")});
      else
      {
        ++met;
        if (!o.json) print(QStringLiteral("EXPECT ok %1").arg(label));
      }
    }
    return finish(answer, met, true);
  }

  // ---- scenario (.rlvtest, the same as pinglymotion_rlvtest) ----

  LabFolder::Linkset idleObject(const QString& name)
  {
    LabFolder::Linkset ls;
    ls.name = name.left(LabFolder::MAX_NAME);
    ls.folder = QStringLiteral("/scenario/") + ls.name;
    ls.prims.push_back({1, QStringLiteral("Root"), QString()});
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
      const LabFolder::Linkset object = folder.exists() ? LabFolder::open(folder.absolutePath()) : idleObject(name);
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

  // ---- capabilities: what this build can do, for a tool that calls it (job 2 of the plan) ----

  int commandCapabilities(const QStringList& args)
  {
    const Options o = readOptions(args, {"--json"});
    if (!o.error.isEmpty()) return usageError(o.error);
    if (!o.files.isEmpty()) return usageError(QStringLiteral("capabilities takes no file."));
    const int total = lsl::Builtins::functionCount();
    const int running = lsl::Builtins::supportedFunctions().size();
    const QStringList codes = {"compile", "not-simulated", "rlv-syntax", "rlv-unknown", "rlv-param", "rlv-option", "runtime-error",
                               "runtime-limit", "runtime-unsupported", "expect-failed", "test-file", "scenario-file",
                               "scenario-empty", "scenario-not-run", "step-skipped", "file", "run"};
    QStringList keys = expectKeys();
    keys.removeAll(QStringLiteral("note"));
    const QJsonObject answer{
      {"tool", "pinglyscript"},
      {"version", QStringLiteral(PINGLYSCRIPT_VERSION)},
      {"simulation", QString::fromLatin1(SIMULATION_NOTE)},
      {"commands", QJsonArray{"check", "run", "rlv", "scenario", "capabilities", "help"}},
      {"codes", QJsonArray::fromStringList(codes)},
      {"lint_ids", QJsonArray::fromStringList(lsl::Lint::ids())},
      {"expect_keys", QJsonArray::fromStringList(keys)},
      {"rlv_modes", QJsonArray{"rlva", "rlv"}},
      {"levels", QJsonArray{LEVEL_SYNTAX, LEVEL_SOURCE, LEVEL_SIMULATED}},
      {"live_verified", false},
      {"lsl_functions", QJsonObject{{"total", total}, {"run_in_sandbox", running}, {"not_yet", total - running}}},
      {"lsl_events", lsl::Builtins::eventCount()},
      {"slua", false},
    };
    if (o.json) printJson(answer);
    else
    {
      print(QStringLiteral("pinglyscript %1").arg(answer.value("version").toString()));
      print(QString::fromLatin1(SIMULATION_NOTE));
      print(QStringLiteral("LSL functions: %1 of %2 run in the sandbox; the others stop a run with runtime-unsupported.").arg(running).arg(total));
      print(QStringLiteral("Levels: %1 (check), %2 (rlv), %3 (run, scenario). Nothing is verified in Second Life yet.").arg(LEVEL_SYNTAX, LEVEL_SOURCE, LEVEL_SIMULATED));
      print(QStringLiteral("Codes: ") + codes.join(QStringLiteral(", ")) + QStringLiteral(", and the lint ids: ") + lsl::Lint::ids().join(QStringLiteral(", ")) + QStringLiteral("."));
      print(QStringLiteral("Expect keys: ") + keys.join(QStringLiteral(", ")) + QStringLiteral("."));
      print(QStringLiteral("SLua: not run."));
    }
    return 0;
  }

  int help()
  {
    print(QStringLiteral(
      "pinglyscript - check and run Second Life scripts without a window (PinglyMotion's Script Lab core)\n"
      "\n"
      "IMPORTANT: \"run\" and \"scenario\" use a sandbox, a SIMULATION with a simulated clock. It is NOT\n"
      "Second Life. A script that passes here can still behave differently in Second Life: test it there too.\n"
      "\n"
      "Commands:\n"
      "  pinglyscript check <file.lsl> ... [--strict] [--json]\n"
      "      Compiles each script as Second Life does and adds lint warnings, without running it.\n"
      "  pinglyscript run <file.lsl> [--test <test.json>] [--seconds N] [--mode rlva|rlv] [--json]\n"
      "  pinglyscript run --test <test.json> [--seconds N] [--mode rlva|rlv] [--json]\n"
      "      Runs the script in the sandbox (default 10 simulated seconds) and prints the event log.\n"
      "      The test file is JSON: any lsl_run option (inputs, seconds, avatars, objects with \"file\", ...)\n"
      "      and \"expect\": a list such as [{\"said\":\"Ready\"}, {\"restriction\":\"detach\"}, {\"state\":\"locked\"}].\n"
      "      Expect keys: said, not_said (with exact), log, no_log, state, stopped, timer, listens,\n"
      "      restriction, no_restriction, linkset_data (with object), dialog_buttons, no_errors.\n"
      "  pinglyscript rlv <file> ... [--mode rlva|rlv] [--strict] [--json]\n"
      "      Checks RLV lines: a text file with one @ line per line (# and // lines are skipped),\n"
      "      or the llOwnerSay(\"@...\") text of a .lsl script. Mode rlva (Firestorm) is the default.\n"
      "  pinglyscript scenario <file.rlvtest|folder> ... [--objects <folder>] [--mode rlva|rlv] [--json]\n"
      "      Runs .rlvtest scenarios against a script folder (docs/SCRIPT_LAB.md).\n"
      "  pinglyscript capabilities [--json]\n"
      "      What this build can do: version, codes, expect keys, how many LSL functions run.\n"
      "  pinglyscript help\n"
      "\n"
      "A file name \"-\" reads standard input (check, run, rlv).\n"
      "\n"
      "Output: one finding per line, \"<file>:<line>:<column>: <error|warning> <code>: <message>\",\n"
      "then a last line \"RESULT <command>: PASS|FAIL (...) [level]\". run also prints LOG, END and EXPECT lines.\n"
      "The level says how sure the answer is: syntax-checked (check), source-checked (rlv: the RLVa source and\n"
      "the RLV specification), simulated (run, scenario). Nothing is verified in Second Life yet.\n"
      "Codes: compile, not-simulated, a lint id (unused-local, unreachable, ...), rlv-syntax, rlv-unknown,\n"
      "rlv-param, rlv-option, runtime-<kind>, expect-failed, test-file, scenario-file, file.\n"
      "With --json the answer is one JSON object with the same findings.\n"
      "Exit code: 0 passed, 1 errors or failed expectations, 2 the command line was wrong.\n"
      "--strict: warnings count as failures too.\n"
      "\n"
      "More: docs/SCRIPT_CLI.md"));
    return 0;
  }
}

int main(int argc, char** argv)
{
  QCoreApplication app(argc, argv);
  QStringList args = app.arguments().mid(1);
  if (args.isEmpty()) { help(); return 2; }
  const QString command = args.takeFirst();
  if (command == QLatin1String("help") || command == QLatin1String("--help") || command == QLatin1String("-h")) return help();
  if (command == QLatin1String("check")) return commandCheck(args);
  if (command == QLatin1String("run")) return commandRun(args);
  if (command == QLatin1String("rlv")) return commandRlv(args);
  if (command == QLatin1String("scenario")) return commandScenario(args);
  if (command == QLatin1String("capabilities")) return commandCapabilities(args);
  return usageError(QStringLiteral("unknown command \"%1\". Commands: check, run, rlv, scenario, capabilities, help.").arg(command.left(40)));
}
