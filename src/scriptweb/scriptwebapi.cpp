/*
 * PinglyMotion - Script Lab on the web (WP-15): the one entry the web page calls (scriptwebapi.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "scriptwebapi.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

#include "cli/pinglyscript.h"
#include "scriptlab/labsuggest.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/rlvsuggest.h"

namespace
{
  QString examplesDir = QStringLiteral("/examples");

  QJsonObject failure(const QString& message) { return QJsonObject{{"ok", false}, {"error", message}}; }

  // runs one pinglyscript command in a fresh folder that holds the given files, from inside that
  // folder, so the answers name the files as the page does ("script.lsl", not a temporary path)
  QJsonObject runCommand(QStringList args, const QList<QPair<QString, QByteArray>>& files)
  {
    QTemporaryDir dir;
    if (!dir.isValid()) return failure(QStringLiteral("No room for the script in the browser's memory."));
    for (const auto& f : files)
    {
      QFile out(dir.filePath(f.first));
      if (!out.open(QIODevice::WriteOnly) || out.write(f.second) != f.second.size())
        return failure(QStringLiteral("The script could not be put in the browser's memory."));
    }
    const QString before = QDir::currentPath();
    QDir::setCurrent(dir.path());
    args << QStringLiteral("--json");
    QString text;
    const int exitCode = pinglyscriptRun(args, &text);
    QDir::setCurrent(before);
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8(), &error);
    QJsonObject answer{{"ok", true}, {"exit", exitCode}};
    if (error.error == QJsonParseError::NoError && doc.isObject()) answer["result"] = doc.object();
    else answer["text"] = text.trimmed();
    return answer;
  }

  QString modeOf(const QJsonObject& request)
  {
    const QString mode = request.value("mode").toString(QStringLiteral("rlva"));
    return mode == QLatin1String("rlv") ? mode : QStringLiteral("rlva");
  }

  QJsonObject itemJson(const LabSuggest::Item& it)
  {
    QJsonObject o{{"name", it.name}, {"kind", LabSuggest::kindWord(it.kind)}, {"insert", it.insert}, {"plain", it.plain}, {"detail", it.detail}};
    if (it.cursorBack) o["cursorBack"] = it.cursorBack;
    if (it.callable) o["callable"] = true;
    if (it.replaceFrom >= 0) o["replaceFrom"] = it.replaceFrom;
    if (!it.mark.isEmpty()) o["mark"] = it.mark;
    if (!it.example.isEmpty()) o["example"] = it.example;
    return o;
  }

  QJsonObject suggest(const QJsonObject& request)
  {
    const QString source = request.value("source").toString();
    const int cursor = request.value("cursor").toInt(-1);
    if (cursor < 0 || cursor > source.size()) return failure(QStringLiteral("\"cursor\" must be a place in the script."));
    LabSuggest::Engine engine;
    auto rlv = std::make_shared<LabSuggest::RlvProvider>();
    rlv->setMode(modeOf(request) == QLatin1String("rlv") ? Rlv::Mode::Rlv : Rlv::Mode::Rlva);
    engine.addProvider(rlv);
    const LabSuggest::Context context = engine.context(source, cursor, request.value("requested").toBool());
    const QList<LabSuggest::Item> items = engine.suggest(context);
    QJsonArray list;
    for (const LabSuggest::Item& it : items) list.append(itemJson(it));
    // "from": where the typed part starts; an item with "replaceFrom" (an RLV line) replaces from there
    return QJsonObject{{"ok", true}, {"from", context.prefixStart}, {"items", list}};
  }

  QJsonObject help(const QJsonObject& request)
  {
    const QString name = request.value("name").toString().left(ScriptWeb::MAX_HELP_NAME_CHARS);
    const LabSuggest::Item it = LabSuggest::LslDefinitionsProvider::item(name);
    if (it.name.isEmpty()) return QJsonObject{{"ok", true}, {"found", false}};
    QJsonObject answer = itemJson(it);
    answer["ok"] = true;
    answer["found"] = true;
    return answer;
  }

  QJsonObject names()
  {
    QJsonObject byKind;
    for (const LabSuggest::Item& it : LabSuggest::LslDefinitionsProvider::all())
    {
      const QString kind = LabSuggest::kindWord(it.kind).toLower();
      QJsonArray list = byKind.value(kind).toArray();
      list.append(it.name);
      byKind[kind] = list;
    }
    return QJsonObject{{"ok", true}, {"names", byKind}};
  }

  QJsonObject examples()
  {
    QJsonArray list;
    const QFileInfoList files = QDir(examplesDir).entryInfoList({QStringLiteral("*.lsl")}, QDir::Files, QDir::Name);
    for (const QFileInfo& info : files)
    {
      QFile f(info.filePath());
      if (!f.open(QIODevice::ReadOnly)) continue;
      list.append(QJsonObject{{"name", info.fileName()}, {"source", QString::fromUtf8(f.readAll())}});
    }
    return QJsonObject{{"ok", true}, {"examples", list}};
  }

  QJsonObject scriptCommand(const QString& op, const QJsonObject& request)
  {
    if (!request.value("source").isString()) return failure(QStringLiteral("\"source\" must be the script as text."));
    const QString name = ScriptWeb::safeName(request.value("name").toString());
    QList<QPair<QString, QByteArray>> files{{name, request.value("source").toString().toUtf8()}};
    QStringList args{op};
    if (op == QLatin1String("check") || op == QLatin1String("rlv"))
    {
      if (request.value("strict").toBool()) args << QStringLiteral("--strict");
    }
    if (op == QLatin1String("rlv") || op == QLatin1String("run")) args << QStringLiteral("--mode") << modeOf(request);
    if (op == QLatin1String("run"))
    {
      if (request.contains("seconds"))
      {
        if (!request.value("seconds").isDouble()) return failure(QStringLiteral("\"seconds\" must be a number."));
        args << QStringLiteral("--seconds") << QString::number(request.value("seconds").toDouble());
      }
      if (request.contains("test"))
      {
        if (!request.value("test").isObject()) return failure(QStringLiteral("\"test\" must be a JSON object (a pinglyscript test file)."));
        files.append({QStringLiteral("test.json"), QJsonDocument(request.value("test").toObject()).toJson(QJsonDocument::Compact)});
        args << QStringLiteral("--test") << QStringLiteral("test.json");
      }
    }
    args << name;
    return runCommand(args, files);
  }
}

namespace ScriptWeb
{
  void setExamplesDir(const QString& dir) { examplesDir = dir; }

  QString safeName(const QString& name)
  {
    QString base = QFileInfo(name).fileName();
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]")), QStringLiteral("_"));
    while (base.startsWith(QLatin1Char('.'))) base.remove(0, 1);
    // WP-20 part 3: a name that ends in .luau or .slua keeps it, so pinglyscript checks and runs the script as SLua
    QString suffix = QStringLiteral(".lsl");
    for (const QString& lua : {QStringLiteral(".luau"), QStringLiteral(".slua")})
      if (base.endsWith(lua, Qt::CaseInsensitive)) suffix = lua;
    if (base.endsWith(suffix, Qt::CaseInsensitive)) base.chop(suffix.size());
    base = base.left(MAX_NAME_CHARS - suffix.size());
    if (base.isEmpty() || base == QLatin1String("test")) base = QStringLiteral("script");
    return base + suffix;
  }

  QJsonObject call(const QJsonObject& request)
  {
    const QString op = request.value("op").toString();
    if (op == QLatin1String("version")) return runCommand({QStringLiteral("version")}, {});
    if (op == QLatin1String("check") || op == QLatin1String("rlv") || op == QLatin1String("run")) return scriptCommand(op, request);
    if (op == QLatin1String("suggest")) return suggest(request);
    if (op == QLatin1String("help")) return help(request);
    if (op == QLatin1String("names")) return names();
    if (op == QLatin1String("examples")) return examples();
    return failure(QStringLiteral("Unknown \"op\". Known: version, check, rlv, run, suggest, help, names, examples."));
  }

  QByteArray call(const QByteArray& requestJson)
  {
    QJsonObject answer;
    if (requestJson.size() > MAX_REQUEST_BYTES) answer = failure(QStringLiteral("The request is too large."));
    else
    {
      QJsonParseError error;
      const QJsonDocument doc = QJsonDocument::fromJson(requestJson, &error);
      if (error.error != QJsonParseError::NoError || !doc.isObject()) answer = failure(QStringLiteral("The request is not a JSON object."));
      else answer = call(doc.object());
    }
    return QJsonDocument(answer).toJson(QJsonDocument::Compact);
  }
}
