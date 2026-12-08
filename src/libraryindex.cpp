/*
 * PinglyMotion - the reference library for the Library panel (see libraryindex.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "libraryindex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace
{
  // the bundled index is small (about 400 kB for 531 clips), but an own library set with
  // PINGLYMOTION_LIBRARY_FOLDER can be much bigger: about 6000 clips with measured descriptions
  // make a 16 MB index, so 64 MB leaves room for about 20000 clips; a larger file is not ours
  const qint64 MaxIndexBytes = 64 * 1024 * 1024;

  QStringList words(const QString& text)
  {
    static const QRegularExpression split(QStringLiteral("[^a-z0-9]+"));
    return text.toLower().split(split, Qt::SkipEmptyParts);
  }
}

bool LibraryIndex::load(const QString& folder)
{
  m_clips.clear();
  m_loaded = false;
  m_folder = folder;
  QFile file(QDir(folder).filePath(QStringLiteral("index.json")));
  if (folder.isEmpty() || file.size() > MaxIndexBytes || !file.open(QIODevice::ReadOnly)) return false;
  const QJsonDocument doc = QJsonDocument::fromJson(file.read(MaxIndexBytes));
  if (!doc.isObject()) return false;
  const QJsonObject root = doc.object();
  const QJsonObject sources = root.value(QStringLiteral("sources")).toObject();
  const QJsonArray clips = root.value(QStringLiteral("clips")).toArray();
  for (const QJsonValue& value : clips)
  {
    const QJsonObject o = value.toObject();
    LibraryClip c;
    c.id = o.value(QStringLiteral("id")).toString();
    c.file = o.value(QStringLiteral("file")).toString();
    if (c.id.isEmpty() || c.file.isEmpty()) continue;
    c.name = o.value(QStringLiteral("name")).toString(c.id);
    c.description = o.value(QStringLiteral("description")).toString();
    for (const QJsonValue& tag : o.value(QStringLiteral("tags")).toArray())
      if (tag.isString()) c.tags << tag.toString();
    c.source = o.value(QStringLiteral("source")).toString();
    c.sourceName = sources.value(c.source).toObject().value(QStringLiteral("name")).toString(c.source);
    c.licence = o.value(QStringLiteral("licence")).toString();
    c.frames = o.value(QStringLiteral("frames")).toInt();
    c.joints = o.value(QStringLiteral("joints")).toInt();
    c.seconds = o.value(QStringLiteral("duration_s")).toDouble();
    c.searchText = searchTextOf(c);
    m_clips << c;
  }
  m_loaded = !m_clips.isEmpty();
  return m_loaded;
}

const LibraryClip* LibraryIndex::find(const QString& id) const
{
  for (const LibraryClip& c : m_clips)
    if (c.id == id) return &c;
  return nullptr;
}

QString LibraryIndex::absolutePath(const LibraryClip& clip) const
{
  return QDir::cleanPath(QDir(m_folder).absoluteFilePath(clip.file));
}

const LibraryClip* LibraryIndex::findByPath(const QString& path) const
{
  if (path.isEmpty() || !m_loaded) return nullptr;
  const QString wanted = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
  for (const LibraryClip& c : m_clips)
    if (absolutePath(c) == wanted) return &c;
  return nullptr;
}

QString LibraryIndex::searchTextOf(const LibraryClip& clip)
{
  if (!clip.searchText.isEmpty()) return clip.searchText;
  QString text = QLatin1Char(' ') + (clip.id + QLatin1Char(' ') + clip.name + QLatin1Char(' ') + clip.description +
                                     QLatin1Char(' ') + clip.tags.join(QLatin1Char(' '))).toLower();
  for (QChar& ch : text)
  {
    const char16_t u = ch.unicode();
    if (!((u >= u'a' && u <= u'z') || (u >= u'0' && u <= u'9'))) ch = QLatin1Char(' ');
  }
  return text;
}

namespace
{
  // every wanted word is the start of one of the clip's words (the text has a space before each word)
  bool hasAll(const QString& text, const QStringList& wanted)
  {
    for (const QString& word : wanted)
      if (!text.contains(QLatin1Char(' ') + word)) return false;
    return true;
  }
}

bool LibraryIndex::matches(const LibraryClip& clip, const QString& text)
{
  const QStringList wanted = words(text);
  return wanted.isEmpty() || hasAll(searchTextOf(clip), wanted);
}

QList<int> LibraryIndex::search(const QString& text, const QString& kind) const
{
  QList<int> hits;
  const QStringList wanted = words(text);
  for (int i = 0; i < m_clips.size(); i++)
  {
    const LibraryClip& c = m_clips.at(i);
    if (!kind.isEmpty() && !c.tags.contains(kind)) continue;
    if (wanted.isEmpty() || hasAll(searchTextOf(c), wanted)) hits << i;
  }
  return hits;
}

int LibraryIndex::count(const QString& kind) const
{
  if (kind.isEmpty()) return size();
  int n = 0;
  for (const LibraryClip& c : m_clips)
    if (c.tags.contains(kind)) n++;
  return n;
}

QString LibraryIndex::rowLine(const LibraryClip& clip)
{
  return QString::number(clip.seconds, 'f', 1) + QStringLiteral(" s · ") + clip.tags.join(QStringLiteral(", "));
}

QString LibraryIndex::lengthText(const LibraryClip& clip)
{
  return LibrarySpec::tr(LibrarySpec::lengthValue).arg(QString::number(clip.seconds, 'f', 1)).arg(clip.frames);
}

QString LibraryIndex::skeletonText(const LibraryClip& clip)
{
  return LibrarySpec::tr(LibrarySpec::skeletonValue).arg(clip.joints);
}

QString LibraryIndex::fromText(const LibraryClip& clip)
{
  if (clip.source == QLatin1String("cmu")) return LibrarySpec::tr(LibrarySpec::cmuFrom);
  if (clip.source == QLatin1String("mesh2motion")) return LibrarySpec::tr(LibrarySpec::m2mFrom);
  return clip.sourceName;
}

QString LibraryIndex::licenceText(const LibraryClip& clip)
{
  if (clip.source == QLatin1String("cmu")) return LibrarySpec::tr(LibrarySpec::cmuLicence);
  if (clip.source == QLatin1String("mesh2motion"))
    return LibrarySpec::tr(LibrarySpec::m2mLicence);
  return clip.licence;
}

QString LibraryIndex::countText(int shown, int all)
{
  if (shown == all) return LibrarySpec::tr(LibrarySpec::countAll).arg(all);
  return LibrarySpec::tr(LibrarySpec::countSome).arg(shown).arg(all);
}
