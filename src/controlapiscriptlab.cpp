/*
 * PinglyMotion control interface - the commands: the Script Lab (RLV sandbox, Live folder, scripts, results and replay)
 *
 * Part of the class ControlApi (controlapi.h); controlapi.cpp has the command table, the frame, pose, key and file commands.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QBuffer>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <QStandardPaths>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "animcompare.h"
#include "animcheck.h"
#include "animexport.h"
#include "animexportdialog.h"
#include "animlayer.h"
#include "animimport.h"
#include "bvh.h"
#include "bodydescribe.h"
#include "bvhnode.h"
#include "camera.h"
#include "flooropen.h"
#include "handmotion.h"
#include "jointpositions.h"
#include "librarycard.h"
#include "mathutil.h"
#include "motiondescribe.h"
#include "motionscript.h"
#include "motionsearch.h"
#include "posedescribe.h"
#include "scriptlab/rlvbehaviours.h"
#include "screenshotsheet.h"
#include "skeletonwalk.h"
#include "usersettings.h"

#include "controlapi.h"
#include "applog.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/crawl.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/rlvworld.h"
#include "scriptlab/labfolder.h"
#include "scriptlab/labimprove.h"
#include "scriptlab/labweight.h"

// ---- Script Lab: the RLV sandbox (issue 287) ----

QJsonObject ControlApi::rlvCommand(const QJsonObject& request)
{
  const QJsonValue objectValue = request.value("object");
  const QJsonValue textValue = request.value("text");
  if (!objectValue.isString()) return fail("rlv_command needs \"object\": an id for the sending object, e.g. \"collar\".");
  if (!textValue.isString()) return fail("rlv_command needs \"text\": the owner-say line, e.g. \"@detach=n\".");
  const QString object = objectValue.toString();
  const QString text = textValue.toString();

  const RlvState::ApplyResult result = m_rlv.apply(object, text);
  if (!result.ok()) return fail(result.error + ".");

  QJsonArray results;
  for (const RlvState::Outcome& outcome : result.outcomes)
  {
    QJsonObject entry;
    entry["command"] = outcome.command.text;
    entry["behaviour"] = outcome.command.behaviour;
    if (!outcome.command.option.isEmpty()) entry["option"] = outcome.command.option;
    entry["param"] = outcome.command.param;
    entry["type"] = Rlv::paramTypeName(outcome.command.type);
    entry["result"] = Rlv::resultName(outcome.result);
    if (!outcome.reason.isEmpty()) entry["reason"] = outcome.reason;
    results << entry;
  }
  QJsonArray replies;
  for (const RlvState::Reply& reply : result.replies)
    replies << QJsonObject{{"channel", reply.channel}, {"text", reply.text}};

  QJsonObject answer = ok();
  answer["object"] = object;
  answer["results"] = results;
  answer["replies"] = replies;
  answer["restrictions"] = static_cast<int>(m_rlv.restrictions().size());
  return answer;
}

QJsonObject ControlApi::rlvStateAnswer(const QJsonObject&)
{
  // one builder for this answer and for the rlv.state of lsl_run
  QJsonObject answer = lsl::RlvWorld::stateJson(m_rlv);
  answer["ok"] = true;
  return answer;
}

QJsonObject ControlApi::rlvReset(const QJsonObject& request)
{
  // optional mode: validated before anything changes
  Rlv::Mode mode = m_rlv.mode();
  if (request.contains("mode"))
  {
    const QJsonValue value = request.value("mode");
    if (!value.isString() || !Rlv::parseMode(value.toString(), mode))
      return fail("rlv_reset: \"mode\" must be \"rlv\" or \"rlva\".");
  }
  const int removed = static_cast<int>(m_rlv.restrictions().size());
  m_rlv.reset();
  m_rlv.setMode(mode);
  QJsonObject answer = ok();
  answer["removed"] = removed;
  answer["mode"] = Rlv::modeName(m_rlv.mode());
  return answer;
}

// --- Script Lab Live (issue 292): watch a folder, read the latest run

QJsonObject ControlApi::labWatch(const QJsonObject& request)
{
  static const QStringList known = {"command", "path", "seconds", "inputs", "keep_rlv", "linkset", "script_memory", "avatars", "transfers", "order", "seed", "permissions", "replies", "relay", "startup", "rlv_folders"};
  for (auto it = request.begin(); it != request.end(); ++it)
    if (!known.contains(it.key()))
      return fail("lab_watch: unknown option \"" + it.key().left(40) + "\". Options: " + known.mid(1).join(", ") + ".");
  if (!request.value("path").isString()) return fail("lab_watch needs \"path\": the whole path of the folder with the .lsl scripts.");
  // only the PinglyMotion folder and the folders the user added in the AI Assistant window (WP-03);
  // relative and network paths fall through to the watcher's own answers, which refuse them too
  const QString path = request.value("path").toString();
  if (QDir::isAbsolutePath(path) && !path.startsWith("\\\\") && !path.startsWith("//"))
    if (!insideAllowedFolder(path, QStringList{m_workFolder} + m_aiReadFolders)) return fail(notAllowedAnswer(path));
  // every option but path is a run option, given to every run (LabWatcher checks it as lsl_run does)
  QJsonObject options;
  for (const QString& key : known.mid(2))
    if (request.contains(key)) options[key] = request.value(key);
  const LabWatcher::Result result = m_lab.watch(request.value("path").toString(), options);
  if (!result.ok()) return fail("lab_watch: " + result.error);
  QJsonObject answer = ok();
  answer["folder"] = m_lab.folder();
  answer["scripts"] = QJsonArray::fromStringList(m_lab.scripts());
  answer["truncated"] = m_lab.scanTruncated();
  answer["linkset"] = m_lab.linkset();
  answer["runs"] = m_lab.runCount();
  const QJsonObject last = m_lab.lastResult();
  answer["result"] = last.isEmpty() ? QJsonValue() : QJsonValue(last);
  if (m_lab.scripts().isEmpty()) answer["note"] = "No .lsl file in the folder yet. Save one there and call lab_result.";
  return answer;
}

// WP-07: save_script writes a new .lsl file into the watched folder, only when that folder is one
// the user allows (the same list as lab_watch), and never replaces a file it did not make itself
ControlApi::PathResult ControlApi::cleanScriptPath(const QString& path)
{
  if (path.isEmpty()) return {QString(), "Give the script's file name, ending in .lsl."};
  if (path.size() > MAX_SCRIPT_PATH_CHARS)
    return {QString(), QString("The path is longer than %1 characters. Use a shorter name.").arg(MAX_SCRIPT_PATH_CHARS)};
  for (const QChar c : path)
    if (c.unicode() < 0x20 || c.unicode() == 0x7f || QStringLiteral("\\:*?\"<>|").contains(c))
      return {QString(), "The path may not hold \\ : * ? \" < > | or control characters. Use / between folders."};
  if (path.startsWith('/'))
    return {QString(), "Give a path under the watched folder, not a whole path."};
  static const QRegularExpression reserved("^(con|prn|aux|nul|com[0-9]|lpt[0-9])(\\..*)?$", QRegularExpression::CaseInsensitiveOption);
  const QStringList parts = path.split('/');
  for (const QString& part : parts)
  {
    if (part.isEmpty()) return {QString(), "The path has an empty folder name (two / in a row, or / at the end)."};
    if (part == QLatin1String(".") || part == QLatin1String(".."))
      return {QString(), "\"..\" and \".\" are not allowed in the path. Give a path under the watched folder."};
    if (part.startsWith('.')) return {QString(), "Names that start with a dot are hidden and are not watched. Choose another name."};
    if (part.endsWith(' ') || part.endsWith('.')) return {QString(), "A name may not end in a space or a dot."};
    if (reserved.match(part).hasMatch()) return {QString(), "\"" + part + "\" is a name Windows keeps for itself. Choose another name."};
  }
  if (parts.size() - 1 > LabWatcher::MAX_DEPTH)
    return {QString(), QString("The path has more than %1 folder levels; deeper scripts are not watched.").arg(LabWatcher::MAX_DEPTH)};
  if (QFileInfo(parts.last()).suffix().toLower() != QLatin1String("lsl"))
    return {QString(), "Only .lsl files can be saved. The name must end in .lsl."};
  return {path, QString()};
}

QJsonObject ControlApi::saveScript(const QJsonObject& request)
{
  static const QStringList known = {"command", "path", "text", "replace"};
  for (auto it = request.begin(); it != request.end(); ++it)
    if (!known.contains(it.key()))
      return fail("save_script: unknown option \"" + it.key().left(40) + "\". Options: " + known.mid(1).join(", ") + ".");
  if (!request.value("path").isString())
    return fail("save_script needs \"path\": the script's file name, or a path under the watched folder, ending in .lsl.");
  if (!request.value("text").isString()) return fail("save_script needs \"text\": the whole script.");
  if (request.contains("replace") && !request.value("replace").isBool())
    return fail("save_script: \"replace\" must be true or false.");
  const bool replace = request.value("replace").toBool(false);

  if (!m_lab.watching())
    return fail("save_script: no folder is watched, so nothing was written. Start with lab_watch and the folder's path.");
  // the panel may watch any folder (the user's choice); an AI only writes in an allowed one
  const QString folder = m_lab.folder();
  if (!insideAllowedFolder(folder, QStringList{m_workFolder} + m_aiReadFolders)) return fail(notAllowedMessage());

  const PathResult cleaned = cleanScriptPath(request.value("path").toString());
  if (!cleaned.ok()) return fail("save_script: " + cleaned.error);
  const QString relative = cleaned.path;
  const QByteArray bytes = request.value("text").toString().toUtf8();
  if (bytes.size() > LabWatcher::MAX_FILE_BYTES)
    return fail(QString("save_script: the script is %1 bytes; at most %2 bytes can be saved. Nothing was written.")
                .arg(bytes.size()).arg(LabWatcher::MAX_FILE_BYTES));

  const QString realFolder = QFileInfo(folder).canonicalFilePath();
  if (realFolder.isEmpty()) return fail("save_script: the watched folder cannot be found any more. Nothing was written.");
  auto inside = [&realFolder](const QString& candidate)
  {
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    return !candidate.isEmpty() && candidate.startsWith(realFolder + '/', cs);
  };
  const QString linkRefused = "save_script: the path goes through a link. Scripts are only saved in real folders inside the watched folder. Nothing was written.";

  // every folder on the way must be a real folder inside the watched one; missing ones are made
  const QStringList parts = relative.split('/');
  QString walk = realFolder;
  for (int i = 0; i + 1 < parts.size(); ++i)
  {
    walk += '/' + parts.at(i);
    QFileInfo info(walk);
    if (info.isSymLink()) return fail(linkRefused);
    if (info.exists() && !info.isDir()) return fail("save_script: \"" + parts.at(i) + "\" is a file, not a folder. Nothing was written.");
    if (!info.exists() && !QDir().mkdir(walk)) return fail("save_script: could not make the folder \"" + parts.at(i) + "\". Nothing was written.");
    if (!inside(QFileInfo(walk).canonicalFilePath())) return fail(linkRefused);
  }

  const QString target = realFolder + '/' + relative;
  const QFileInfo info(target);
  if (info.isSymLink()) return fail(linkRefused);
  const bool exists = info.exists();
  if (exists)
  {
    if (!replace)
      return fail("save_script: a file with this name already exists: " + relative + ". Nothing was written. Choose another name, or give \"replace\": true for a script you saved in this session.");
    if (!m_savedScripts.contains(target) || !info.isFile())
      return fail("save_script: " + relative + " was not saved by save_script since the program started, so it is not replaced. Choose another name.");
    // written to a new file first and then put in place, so a half-written script is never run. On Windows
    // the folder watch (or a virus scanner) may still hold the old file open for a moment after reading it,
    // and then putting the new one in place fails with "Access is denied": tried again a few times, a
    // little later each time (about a third of a second in all), as the Script Lab editor's own save does
    QString error;
    for (int attempt = 1; attempt <= 5; ++attempt)
    {
      QSaveFile out(target);
      if (out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit())
      {
        error.clear();
        break;
      }
      error = out.errorString();
      if (error.isEmpty()) error = QStringLiteral("the file could not be written");
      if (attempt < 5) QThread::msleep(20u << (attempt - 1));   // 20, 40, 80, 160 ms
    }
    if (!error.isEmpty()) return fail("save_script: could not write " + relative + ": " + error);
  }
  else
  {
    if (m_savedScripts.size() >= MAX_SAVED_SCRIPTS)
      return fail(QString("save_script: %1 new scripts were saved since the program started; that is the limit. Replace one with \"replace\": true, or ask the user to restart PinglyMotion.").arg(MAX_SAVED_SCRIPTS));
    // NewOnly: a file that appears between the check above and now is never replaced
    QFile out(target);
    if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly))
    {
      if (QFileInfo::exists(target))
        return fail("save_script: a file with this name already exists: " + relative + ". Nothing was written. Choose another name.");
      return fail("save_script: could not write " + relative + ": " + out.errorString());
    }
    const bool written = out.write(bytes) == bytes.size() && out.flush();
    out.close();
    if (!written)
    {
      QFile::remove(target);
      return fail("save_script: could not write " + relative + ". Nothing was kept.");
    }
    m_savedScripts.insert(target);
  }

  QJsonObject answer = ok();
  answer["file"] = relative;
  answer["folder"] = folder;
  answer["bytes"] = bytes.size();
  answer["replaced"] = exists;
  answer["runs"] = m_lab.runCount();
  answer["note"] = "Saved. The folder watch checks and runs it about 0.3 seconds after the write: call lab_result until runs goes up.";
  return answer;
}

QString ControlApi::loadRunFiles(QJsonObject& request)
{
  qint64 total = 0;
  const QStringList allowed = QStringList{m_workFolder} + m_aiReadFolders;
  // one entry: "file" becomes "source"; the name defaults to the file name without .lsl
  auto load = [&](QJsonObject& o, bool named) -> QString
  {
    if (!o.contains("file")) return QString();
    if (o.contains("source")) return QStringLiteral("give either \"file\" or \"source\", not both.");
    if (!o.value("file").isString() || o.value("file").toString().isEmpty())
      return QStringLiteral("\"file\" must be the path of a .lsl file: a whole path, or a path relative to the watched folder.");
    const QString given = o.value("file").toString();
    if (given.size() > 1024) return QStringLiteral("\"file\" is longer than 1024 characters.");
    if (!given.endsWith(QLatin1String(".lsl"), Qt::CaseInsensitive)) return given + QStringLiteral(": only .lsl files can be read.");
    if (given.startsWith(QLatin1String("\\\\")) || given.startsWith(QLatin1String("//")))
      return given + QStringLiteral(": network paths are not read.");
    QString full = given;
    if (!QDir::isAbsolutePath(given))
    {
      if (m_lab.folder().isEmpty())
        return given + QStringLiteral(": a relative path needs a watched folder (lab_watch). Give the whole path instead.");
      full = QDir(m_lab.folder()).filePath(given);
    }
    full = QDir::cleanPath(QDir::fromNativeSeparators(full));
    if (!insideAllowedFolder(full, allowed)) return given + QStringLiteral(": ") + notAllowedAnswer(full);
    QFile in(full);
    if (!in.open(QIODevice::ReadOnly)) return given + QStringLiteral(": there is no such file, or it cannot be read.");
    const QByteArray bytes = in.read(qint64(lsl::Lexer::MAX_SOURCE_CHARS) * 4 + 1);
    if (bytes.size() > qint64(lsl::Lexer::MAX_SOURCE_CHARS) * 4)
      return given + QString(": the script is too long (at most %1 characters).").arg(lsl::Lexer::MAX_SOURCE_CHARS);
    const QString text = QString::fromUtf8(bytes);
    if (text.size() > lsl::Lexer::MAX_SOURCE_CHARS)
      return given + QString(": the script is too long (at most %1 characters).").arg(lsl::Lexer::MAX_SOURCE_CHARS);
    total += text.size();
    if (total > lsl::Control::MAX_TOTAL_SOURCE_CHARS)
      return QString("the scripts are too long together (at most %1 characters).").arg(lsl::Control::MAX_TOTAL_SOURCE_CHARS);
    o.remove("file");
    o["source"] = text;
    if (named && !o.contains("name")) o["name"] = QFileInfo(full).completeBaseName().left(63);
    return QString();
  };
  QString problem = load(request, false);
  if (!problem.isEmpty()) return problem;
  if (!request.value("objects").isArray()) return QString();
  QJsonArray objects = request.value("objects").toArray();
  for (int i = 0; i < objects.size(); ++i)
  {
    if (!objects.at(i).isObject()) continue;   // Control::run says what is wrong
    QJsonObject o = objects.at(i).toObject();
    problem = load(o, true);
    if (!problem.isEmpty()) return QString("objects %1: %2").arg(i + 1).arg(problem);
    if (o.value("scripts").isArray())
    {
      QJsonArray scripts = o.value("scripts").toArray();
      for (int j = 0; j < scripts.size(); ++j)
      {
        if (!scripts.at(j).isObject()) continue;
        QJsonObject sc = scripts.at(j).toObject();
        problem = load(sc, true);
        if (!problem.isEmpty()) return QString("objects %1, scripts %2: %3").arg(i + 1).arg(j + 1).arg(problem);
        scripts[j] = sc;
      }
      o["scripts"] = scripts;
    }
    objects[i] = o;
  }
  request["objects"] = objects;
  return QString();
}

QString ControlApi::notAllowedAnswer(const QString& path) const
{
  // the folders themselves stay private (WP-03: no command reads the list); the count and the rules are enough to
  // see whether the path was written differently
  int folders = 0;
  for (const QString& f : QStringList{m_workFolder} + m_aiReadFolders)
    if (!f.isEmpty()) ++folders;
#ifdef Q_OS_WIN
  const QString caseNote = QStringLiteral("letter case ignored");
#else
  const QString caseNote = QStringLiteral("letter case counts");
#endif
  return notAllowedMessage() + " Compared: \"" + QDir::cleanPath(QDir::fromNativeSeparators(path)) + "\" with the " +
         QString::number(folders) + (folders == 1 ? " folder" : " folders") + " on the list (the PinglyMotion folder and the ones the user added; " +
         "\\ read as /, \"..\" resolved, links followed, " + caseNote + "). A folder added in the AI Assistant window counts at once; " +
         "while that window is open, commands such as lab_watch get the answer that a dialog is open.";
}

QString ControlApi::notAllowedMessage()
{
  return QStringLiteral("This folder is not on your list. Add it in the AI Assistant window, under \"Folders an AI may read scripts from\", and try again.");
}

bool ControlApi::insideAllowedFolder(const QString& path, const QStringList& allowed)
{
#ifdef Q_OS_WIN
  const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
  const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
  auto inside = [cs](const QString& folder, const QString& candidate)
  {
    if (folder.isEmpty() || candidate.isEmpty()) return false;
    const QString root = folder.endsWith('/') ? folder : folder + '/';
    return candidate.compare(folder, cs) == 0 || candidate.startsWith(root, cs);
  };
  if (path.isEmpty() || !QDir::isAbsolutePath(path)) return false;
  for (const QChar c : path)
    if (c.unicode() < 0x20 || c.unicode() == 0x7f) return false;
  // by the text alone first ("..", "." and separators made clean), so a path outside every
  // allowed folder is refused before the file system is asked anything (issue 244)
  const QString text = QDir::cleanPath(QDir::fromNativeSeparators(path));
  for (const QString& entry : allowed)
  {
    if (entry.isEmpty() || !QDir::isAbsolutePath(entry)) continue;
    const QString folder = QDir::cleanPath(QDir::fromNativeSeparators(entry));
    if (!inside(folder, text)) continue;
    // then with links resolved: a link inside the folder that leads out of it does not count
    const QString realPath = QFileInfo(text).canonicalFilePath();
    if (realPath.isEmpty()) return true;   // not there (yet): the watcher says so
    const QString realFolder = QFileInfo(folder).canonicalFilePath();
    if (inside(realFolder, realPath)) return true;
  }
  return false;
}

QJsonObject ControlApi::labUnwatch(const QJsonObject& request)
{
  for (auto it = request.begin(); it != request.end(); ++it)
    if (it.key() != QLatin1String("command")) return fail("lab_unwatch takes no options.");
  m_labExpect = QJsonArray();
  QJsonObject answer = ok();
  answer["was_watching"] = m_lab.unwatch();
  return answer;
}

QJsonObject ControlApi::labResult(const QJsonObject& request)
{
  for (auto it = request.begin(); it != request.end(); ++it)
    if (it.key() != QLatin1String("command") && it.key() != QLatin1String("file"))
      return fail("lab_result: unknown option \"" + it.key().left(40) + "\". Options: file.");
  if (request.contains("file") && !request.value("file").isString())
    return fail("lab_result: \"file\" must be a script path relative to the watched folder.");

  QJsonObject answer = ok();
  answer["watching"] = m_lab.watching();
  answer["folder"] = m_lab.folder();
  answer["scripts"] = QJsonArray::fromStringList(m_lab.scripts());
  answer["runs"] = m_lab.runCount();
  if (!m_lab.watching())
  {
    answer["result"] = QJsonValue();
    answer["note"] = "No folder is watched. Start with lab_watch and the folder's path.";
    return answer;
  }
  QJsonObject result = m_lab.lastResult();
  if (request.contains("file"))
  {
    const QString file = request.value("file").toString();
    if (m_lab.absolutePath(file).isEmpty())
      return fail("lab_result: \"" + file.left(200) + "\" is not a watched script. The scripts are listed in \"scripts\" of lab_result without file.");
    result = m_lab.result(file);
  }
  answer["result"] = result.isEmpty() ? QJsonValue() : QJsonValue(result);
  answer["linkset"] = m_lab.linkset();
  if (m_lab.linkset()) answer["folder_result"] = m_lab.folderResult().isEmpty() ? QJsonValue() : QJsonValue(m_lab.folderResult());
  if (m_lab.linkset())
  {
    // job A3: the recipe and its newest replay (the program replays it after every save)
    answer["recording"] = m_lab.recording();
    answer["recipe"] = m_lab.hasRecipe() ? QJsonValue(LabRecipe::recipeFile()) : QJsonValue();
    answer["replay"] = m_lab.lastReplay().isEmpty() ? QJsonValue() : QJsonValue(m_lab.lastReplay());
    answer["improve"] = improveAnswer();
  }
  return answer;
}

// job 23: what the Script Lab page Improve a setup shows, as data: the same weight, comparison, suggestions and reports
QJsonObject ControlApi::improveAnswer()
{
  const QJsonObject folder = m_lab.folderResult();
  const bool ran = folder.value("ok").toBool();
  const LabWeight::Weight weight = m_lab.weight();
  const QString key = m_lab.folder() + QLatin1Char('\n') + QString::number(folder.value("run").toInt()) + QLatin1Char('\n') + QString::number(m_lab.runCount());
  if (key != m_improveKey)
  {
    m_improveKey = key;
    const LabFolder::Linkset linkset = LabFolder::open(m_lab.folder(), m_lab.sluaFiles());
    const QVector<LabImprove::Suggestion> suggestions = ran ? LabImprove::suggest(linkset, weight) : QVector<LabImprove::Suggestion>();
    m_improveCache = LabImprove::toJson(suggestions, LabImprove::canRun(linkset, folder));
  }
  QJsonObject out = m_improveCache;
  out["ran"] = ran;
  if (!ran) out["not_run"] = folder.value("error").toString();
  out["weight"] = LabWeight::toJson(weight);
  const QJsonObject replay = m_lab.lastReplay();
  out["replayed"] = !replay.isEmpty() && replay.value("ran").toBool();
  out["compared"] = replay.value("weight_compared").toBool();
  out["weight_changes"] = replay.value("weight_changes").toArray();
  out["log_full"] = folder.value("result").toObject().value("log_truncated").toBool();
  return out;
}

QJsonObject ControlApi::labReplay(const QJsonObject& request)
{
  for (auto it = request.begin(); it != request.end(); ++it)
    if (it.key() != QLatin1String("command")) return fail("lab_replay takes no options.");
  if (!m_lab.watching() || !m_lab.linkset())
    return fail("lab_replay: no folder is watched as one object. Start with lab_watch, the folder's path and \"linkset\": true.");
  const LabWatcher::Result result = m_lab.replayRecipe();
  if (!result.ok()) return fail("lab_replay: " + result.error);
  QJsonObject answer = ok();
  const QJsonObject replay = m_lab.lastReplay();
  for (auto it = replay.begin(); it != replay.end(); ++it) answer[it.key()] = it.value();
  return answer;
}
