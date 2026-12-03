/*
 * PinglyMotion - the meshes that bend with the skeleton, read once (WP-10 A2)
 *
 * A mesh prop whose file holds a mesh bound to the Second Life skeleton can
 * be worn: it is then drawn bent with the figure (AvatarSkin::loadWorn,
 * src/wornmesh.h) in place of standing still. This keeps the bent mesh of
 * each file, so the view does not read the file again for every picture; a
 * file that changed on the disk since (another time or size) is read again.
 * A file that cannot be used is remembered too, with the reason.
 *
 * No widgets and no OpenGL: the view draws the skin, the window shows `error`.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef WORNMESHES_H
#define WORNMESHES_H

#include <QDateTime>
#include <QHash>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

class AvatarSkin;

class WornMeshes
{
  public:
    struct Loaded
    {
      QSharedPointer<AvatarSkin> skin;   // null when the file cannot bend with the skeleton
      QString error;                     // why not, for the user
      QStringList notes;                 // what was changed or left out, for the user
      bool ok() const { return !skin.isNull(); }
    };

    // dataPath: the program's data folder (with skin_joints.txt)
    explicit WornMeshes(const QString& dataPath = QString()) : m_dataPath(dataPath) {}
    void setDataPath(const QString& dataPath) { m_dataPath = dataPath; m_cache.clear(); }

    // the bent mesh of a file (an absolute path); an empty name gives an error
    Loaded load(const QString& fileName);
    // how many files are kept
    int count() const { return m_cache.size(); }
    void clear() { m_cache.clear(); }

  private:
    struct Entry
    {
      QDateTime changed;
      qint64 bytes = -1;
      Loaded loaded;
    };
    QString m_dataPath;
    QHash<QString, Entry> m_cache;
};

#endif
