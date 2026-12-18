/*
 * PinglyMotion - unsaved work kept in case the program stops (see recovery.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "recovery.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSettings>
#include <algorithm>

#include "constants.h"

namespace
{
  const QString LOCK = QStringLiteral("lock");
  const QString INDEX = QStringLiteral("index.json");
  const QString COPY_PREFIX = QStringLiteral("copy-");
  const QString COPY_SUFFIX = QStringLiteral(".dingle");

  bool isCopyName(const QString& name)
  {
    return name.startsWith(COPY_PREFIX) && name.endsWith(COPY_SUFFIX) && !name.contains(QLatin1Char('/'))
           && !name.contains(QLatin1Char('\\'));
  }

  // the entries of one folder's index; copies that are missing or outside the folder are left out
  QList<Recovery::Entry> readIndex(const QString& folder, QDateTime* saved)
  {
    QList<Recovery::Entry> entries;
    QFile file(QDir(folder).filePath(INDEX));
    if (file.size() > Recovery::MAX_INDEX_BYTES || !file.open(QIODevice::ReadOnly)) return entries;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    if (root.value(QStringLiteral("version")).toInt() != 1) return entries;
    if (saved) *saved = QDateTime::fromString(root.value(QStringLiteral("saved")).toString(), Qt::ISODate);
    for (const QJsonValue& value : root.value(QStringLiteral("entries")).toArray())
    {
      const QJsonObject entry = value.toObject();
      const QString copy = entry.value(QStringLiteral("copy")).toString();
      if (!isCopyName(copy)) continue;
      const QString path = QDir(folder).filePath(copy);
      if (!QFileInfo(path).isFile()) continue;
      entries.append({entry.value(QStringLiteral("name")).toString(), path});
    }
    return entries;
  }
}

Recovery::Recovery(const QString& root) : m_root(root.isEmpty() ? defaultRoot() : root)
{
}

Recovery::~Recovery() = default;

QString Recovery::defaultRoot()
{
  const QSettings settings(QSettings::IniFormat, QSettings::UserScope, Constants::organizationName(),
                           Constants::applicationName());
  return QFileInfo(settings.fileName()).absolutePath() + QStringLiteral("/recovery");
}

bool Recovery::start()
{
  if (m_lock) return true;
  // time and process, and a random part: two programs never share a folder
  const QString name = QStringLiteral("session-%1-%2-%3")
                         .arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss")))
                         .arg(QCoreApplication::applicationPid())
                         .arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0'));
  const QString folder = QDir(m_root).filePath(name);
  if (!QDir().mkpath(folder)) return false;
  auto lock = std::make_unique<QLockFile>(QDir(folder).filePath(LOCK));
  // only a lock whose process is gone counts as left behind, never one that is merely old
  lock->setStaleLockTime(0);
  if (!lock->tryLock(0))
  {
    QDir(folder).removeRecursively();
    return false;
  }
  m_folder = folder;
  m_lock = std::move(lock);
  return true;
}

QString Recovery::copyPath(int n) const
{
  return QDir(m_folder).filePath(COPY_PREFIX + QString::number(n) + COPY_SUFFIX);
}

QString Recovery::keep(const QList<Entry>& entries)
{
  if (!m_lock) return QCoreApplication::translate("Recovery", "The folder for unsaved work could not be made.");
  QJsonArray list;
  QStringList kept;
  for (const Entry& entry : entries)
  {
    const QString copy = QFileInfo(entry.copy).fileName();
    if (!isCopyName(copy) || QFileInfo(entry.copy).absolutePath() != QFileInfo(m_folder).absoluteFilePath()) continue;
    list.append(QJsonObject{{QStringLiteral("name"), entry.name}, {QStringLiteral("copy"), copy}});
    kept << copy;
  }
  QString error;
  if (list.isEmpty())
    QFile::remove(QDir(m_folder).filePath(INDEX));
  else
  {
    const QJsonObject root{{QStringLiteral("version"), 1},
                           {QStringLiteral("saved"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                           {QStringLiteral("entries"), list}};
    QSaveFile file(QDir(m_folder).filePath(INDEX));
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(root).toJson(QJsonDocument::Compact)) < 0 ||
        !file.commit())
      error = file.errorString();
  }
  // copies of animations that were saved or closed since the last time go away
  const QStringList filter{COPY_PREFIX + QLatin1Char('*') + COPY_SUFFIX};
  for (const QString& copy : QDir(m_folder).entryList(filter, QDir::Files))
    if (!kept.contains(copy)) QFile::remove(QDir(m_folder).filePath(copy));
  return error;
}

void Recovery::finish()
{
  if (!m_lock) return;
  const QString folder = m_folder;
  m_lock->unlock();
  m_lock.reset();
  m_folder.clear();
  QDir(folder).removeRecursively();
}

QList<Recovery::Session> Recovery::leftBehind() const
{
  QList<Session> sessions;
  const QDir root(m_root);
  for (const QString& name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
  {
    const QString folder = root.filePath(name);
    if (QFileInfo(folder).absoluteFilePath() == QFileInfo(m_folder).absoluteFilePath()) continue;
    QLockFile lock(QDir(folder).filePath(LOCK));
    lock.setStaleLockTime(0);
    // taken: the program that held it is gone (a lock of a process that still runs is never taken)
    if (!lock.tryLock(0)) continue;
    Session session;
    session.folder = folder;
    session.entries = readIndex(folder, &session.saved);
    lock.unlock();
    if (session.entries.isEmpty())
      QDir(folder).removeRecursively();
    else
    {
      if (!session.saved.isValid()) session.saved = QFileInfo(QDir(folder).filePath(INDEX)).lastModified();
      sessions.append(session);
    }
  }
  std::sort(sessions.begin(), sessions.end(),
            [](const Session& a, const Session& b) { return a.saved > b.saved; });
  return sessions;
}

bool Recovery::discard(const Session& session)
{
  if (session.folder.isEmpty()) return false;
  return QDir(session.folder).removeRecursively();
}
