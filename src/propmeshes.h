/*
 * PinglyMotion - the meshes of mesh props, read once (WP-10 A1)
 *
 * The window asks for the mesh of a file (an absolute path) whenever a prop
 * gets that shape: from the Mesh file button, the Shape choice Mesh, a .dingle
 * file or a Script Lab prim. The file is read with MeshFile::readFile and
 * kept, so ten props of the same chair share one mesh; a file that changed
 * on the disk since (another time or size) is read again.
 *
 * No widgets and no message boxes: the caller shows `error`.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PROPMESHES_H
#define PROPMESHES_H

#include <QDateTime>
#include <QHash>
#include <QSharedPointer>
#include <QString>
#include <QStringList>
#include <QVector3D>

class Mesh;

class PropMeshes
{
  public:
    struct Loaded
    {
      QSharedPointer<Mesh> mesh;  // null when the file cannot be used
      QVector3D sizeMetres;       // the mesh's real size (MeshFile::Shape::size)
      QString error;              // why the file cannot be used, for the user
      QStringList notes;          // what was skipped, for the user
      bool ok() const { return !mesh.isNull(); }
    };

    // the mesh of a file; an empty name gives an error
    Loaded load(const QString& fileName);
    // how many files are kept
    int count() const { return m_cache.size(); }
    void clear() { m_cache.clear(); }

    // a new prop's size in the program's inches, from a mesh's size in metres
    static QVector3D sizeInches(const QVector3D& metres);

  private:
    struct Entry
    {
      QDateTime changed;
      qint64 bytes = -1;
      Loaded loaded;
    };
    QHash<QString, Entry> m_cache;
};

#endif
