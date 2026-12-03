/*
 * PinglyMotion - the meshes of mesh props, read once (WP-10 A1). See propmeshes.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "propmeshes.h"

#include <QFileInfo>
#include <QObject>

#include "mesh.h"
#include "meshfile.h"
#include "propedit.h"

PropMeshes::Loaded PropMeshes::load(const QString& fileName)
{
  Loaded loaded;
  if(fileName.trimmed().isEmpty())
  {
    loaded.error = QObject::tr("No mesh file was given.");
    return loaded;
  }
  const QFileInfo info(fileName);
  const QString key = info.absoluteFilePath();
  const QDateTime changed = info.lastModified();
  const qint64 bytes = info.exists() ? info.size() : -1;
  const auto found = m_cache.constFind(key);
  if(found != m_cache.constEnd() && found->changed == changed && found->bytes == bytes && found->loaded.ok())
    return found->loaded;

  const MeshFile::Result read = MeshFile::readFile(key);
  if(!read.ok())
  {
    loaded.error = read.error;
    m_cache.remove(key);
    return loaded;
  }
  loaded.mesh = QSharedPointer<Mesh>(new Mesh(read.shape->vertices, read.shape->normals));
  loaded.sizeMetres = read.shape->size;
  loaded.notes = read.shape->notes;
  m_cache.insert(key, Entry{changed, bytes, loaded});
  return loaded;
}

QVector3D PropMeshes::sizeInches(const QVector3D& metres)
{
  QVector3D inches;
  for(int axis = 0; axis < 3; axis++)
    inches[axis] = float(qMax(PropEdit::Units::minSize(), PropEdit::Units::inches(double(metres[axis]))));
  return inches;
}
