/*
 * PinglyMotion - pinglyscript: the protocol test of an RLV relay and the stranger test (protocol_cmd.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "cli/protocol_cmd.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "cli/pinglyscript_internal.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/relaycheck.h"

using namespace pscli;

namespace
{
  // the sink is put back on every return, so a caller's text never stays in use after the call
  struct Sink
  {
    QString* before;
    explicit Sink(QString* to) : before(outputSink) { if (to) outputSink = to; }
    ~Sink() { outputSink = before; }
  };

  // prints the findings of a check and its result line; answers the exit code
  int finish(const QString& command, const QString& file, const QJsonObject& answer, bool json, const QJsonArray& extraLines)
  {
    QJsonArray findings;
    int errors = 0, warnings = 0;
    if (!json)
      for (const QJsonValue& v : extraLines) print(v.toString());
    for (const QJsonValue& v : answer.value("findings").toArray())
    {
      const QJsonObject f = v.toObject();
      const Finding finding{file, 0, 0, f.value("severity").toString() == QLatin1String("error") ? "error" : "warning", f.value("code").toString(), f.value("message").toString()};
      (finding.severity == QLatin1String("error") ? errors : warnings)++;
      findings.append(findingJson(finding));
      if (!json) print(findingLine(finding));
    }
    const bool passed = answer.value("passed").toBool() && errors == 0;
    if (json)
    {
      QJsonObject out = answer;
      out.remove("ok");
      out["command"] = command;
      out["level"] = QString::fromLatin1(LEVEL_SIMULATED);
      out["simulation"] = QString::fromLatin1(SIMULATION_NOTE);
      out["findings"] = findings;
      out["passed"] = passed;
      printJson(out);
    }
    else
    {
      print(QStringLiteral("RESULT %1: %2 (%3, %4) [%5]").arg(command, passed ? "PASS" : "FAIL", plural(errors, "error"), plural(warnings, "warning"), LEVEL_SIMULATED));
    }
    return passed ? 0 : 1;
  }

  // a .lsl file or a test file as an lsl_run request, as "run" reads it (expectations and printing options left out)
  QString buildRequest(const Options& o, QJsonObject& request)
  {
    if (!o.test.isEmpty())
    {
      QString text;
      const QString problem = readText(o.test, MAX_TEST_FILE_BYTES, text);
      if (!problem.isEmpty()) return displayName(o.test) + QStringLiteral(": ") + problem;
      QJsonParseError error;
      const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
      if (error.error != QJsonParseError::NoError || !doc.isObject()) return displayName(o.test) + QStringLiteral(": not a valid test file (one JSON object).");
      request = doc.object();
      for (const char* key : {"expect", "log_types", "rlv", "note"}) request.remove(key);
      const QString mode = takeTestMode(request, o);
      if (!mode.isEmpty()) return displayName(o.test) + QStringLiteral(": ") + mode;
      if (request.contains("source") || request.contains("command")) return displayName(o.test) + QStringLiteral(": the test file cannot give \"source\" or \"command\".");
      if (request.contains("objects") && !o.files.isEmpty()) return QStringLiteral("give either a .lsl file or a test file with \"objects\", not both.");
      if (request.contains("objects") || request.contains("inventory"))
      {
        const QString fileProblem = loadObjectFiles(request, QFileInfo(o.test == QLatin1String("-") ? QStringLiteral(".") : o.test).dir());
        if (!fileProblem.isEmpty()) return displayName(o.test) + QStringLiteral(": ") + fileProblem;
      }
    }
    if (!o.files.isEmpty())
    {
      QString source;
      const QString problem = readText(o.files.first(), lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
      if (!problem.isEmpty()) return displayName(o.files.first()) + QStringLiteral(": ") + problem;
      request["source"] = source;
      if (isSlua(o, o.files.first())) request["language"] = QStringLiteral("slua");
    }
    if (!request.contains("objects") && !request.contains("source")) return QStringLiteral("give the script, or a test file with \"objects\".");
    if (o.seconds >= 0) request["seconds"] = o.seconds;
    return QString();
  }
}

int pinglyscriptRelayCheck(const QStringList& arguments, QString* output)
{
  Sink sink(output);
  // --start and --accept are this command's own; the rest goes through the shared option reader
  QStringList rest;
  QJsonObject request;
  for (int i = 0; i < arguments.size(); ++i)
  {
    const QString& a = arguments.at(i);
    if (a == QLatin1String("--start") || a == QLatin1String("--accept"))
    {
      if (i + 1 >= arguments.size()) return usageError(a + QStringLiteral(" needs a value."));
      const QString v = arguments.at(++i);
      if (a == QLatin1String("--accept")) request["accept"] = v;
      else
      {
        bool ok = false;
        const double s = v.toDouble(&ok);
        if (!ok) return usageError(QStringLiteral("--start must be a number of simulated seconds."));
        request["start"] = s;
      }
      continue;
    }
    rest << a;
  }
  const Options o = readOptions(rest, {"--json", "--mode", "--language"});
  if (!o.error.isEmpty()) return usageError(o.error);
  if (o.files.isEmpty()) return usageError(QStringLiteral("relay-check needs the relay's script (one or more files of one object)."));
  QJsonArray scripts;
  for (const QString& file : o.files)
  {
    QString source;
    const QString problem = readText(file, lsl::Lexer::MAX_SOURCE_CHARS * 4, source);
    if (!problem.isEmpty()) return usageError(displayName(file) + QStringLiteral(": ") + problem);
    QJsonObject s{{"name", QFileInfo(file).completeBaseName()}, {"source", source}};
    if (isSlua(o, file)) s["language"] = QStringLiteral("slua");
    scripts.append(s);
  }
  request["scripts"] = scripts;
  const QJsonObject answer = lsl::RelayCheck::check(request, o.mode);
  const QString file = displayName(o.files.first());
  if (!answer.value("ok").toBool())
  {
    // the relay did not compile, or an option was wrong
    QJsonArray findings;
    QString message = answer.value("error").toString();
    for (const QJsonValue& v : answer.value("errors").toArray())
      message += QStringLiteral(" Line %1: %2").arg(v.toObject().value("line").toInt()).arg(v.toObject().value("message").toString());
    findings.append(QJsonObject{{"code", answer.contains("errors") ? "compile" : "run"}, {"severity", "error"}, {"message", message}});
    return finish(QStringLiteral("relay-check"), file, QJsonObject{{"passed", false}, {"findings", findings}}, o.json, QJsonArray());
  }
  QJsonObject shown = answer;
  if (!o.json) print(QString::fromLatin1(SIMULATION_NOTE));
  QJsonArray lines;
  for (const QJsonValue& v : answer.value("checks").toArray())
  {
    const QJsonObject c = v.toObject();
    lines.append(QStringLiteral("CHECK %1 %2: %3 (sent \"%4\" at t=%5; answer: %6)")
                   .arg(c.value("passed").toBool() ? "ok  " : "FAIL", c.value("name").toString(), c.value("message").toString(), c.value("line").toString())
                   .arg(c.value("at").toDouble())
                   .arg(c.value("answer").toString().isEmpty() ? QStringLiteral("none") : c.value("answer").toString()));
  }
  if (!o.json) shown.remove("log");
  return finish(QStringLiteral("relay-check"), file, shown, o.json, lines);
}

int pinglyscriptStranger(const QStringList& arguments, QString* output)
{
  Sink sink(output);
  const Options o = readOptions(arguments, {"--json", "--test", "--seconds", "--mode", "--language"});
  if (!o.error.isEmpty()) return usageError(o.error);
  if (o.files.size() > 1) return usageError(QStringLiteral("stranger takes one script; give several in the test file's \"objects\"."));
  if (o.files.isEmpty() && o.test.isEmpty()) return usageError(QStringLiteral("stranger needs a .lsl file with --test, or a test file with \"objects\"."));
  QJsonObject request;
  const QString problem = buildRequest(o, request);
  if (!problem.isEmpty()) return usageError(problem);
  const QJsonObject answer = lsl::Stranger::check(request, o.mode);
  const QString file = o.test.isEmpty() ? displayName(o.files.first()) : displayName(o.test);
  if (!answer.value("ok").toBool())
    return finish(QStringLiteral("stranger"), file,
                  QJsonObject{{"passed", false}, {"findings", QJsonArray{QJsonObject{{"code", "run"}, {"severity", "error"}, {"message", answer.value("error").toString()}}}}}, o.json, QJsonArray());
  if (!o.json) print(QString::fromLatin1(SIMULATION_NOTE));
  QJsonArray lines;
  lines.append(QStringLiteral("STRANGER owner=%1 actions, stranger=%2 (%3 the same)").arg(answer.value("owner_actions").toInt()).arg(answer.value("stranger_actions").toInt()).arg(answer.value("shared_with_stranger").toInt()));
  if (answer.contains("name_actions"))
    lines.append(QStringLiteral("STRANGER object with the owner's name=%1 actions (%2 the same)").arg(answer.value("name_actions").toInt()).arg(answer.value("shared_with_name").toInt()));
  return finish(QStringLiteral("stranger"), file, answer, o.json, lines);
}
