/*
 * PinglyMotion - the meshes that bend with the skeleton, read once (WP-10 A2). See wornmeshes.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "wornmeshes.h"

#include <QFile>
#include <QFileInfo>
#include <QObject>

#include "avatarskin.h"
#include "gltfimport.h"
#include "wornmesh.h"

WornMeshes::Loaded WornMeshes::load(const QString& fileName)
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
  if(found != m_cache.constEnd() && found->changed == changed && found->bytes == bytes)
    return found->loaded;

  auto remember = [&]() { m_cache.insert(key, Entry{changed, bytes, loaded}); return loaded; };
  if(key.endsWith(QLatin1String(".obj"), Qt::CaseInsensitive))
  {
    loaded.error = QObject::tr("An .obj file has no skeleton weights. Export the mesh from Blender as .glb.");
    return remember();
  }
  if(bytes < 0)
  {
    loaded.error = QObject::tr("The file does not exist.");
    return remember();
  }
  if(bytes > GltfImport::MAX_FILE_BYTES)
  {
    loaded.error = QObject::tr("The file is too big (more than %1 MB).").arg(GltfImport::MAX_FILE_BYTES / (1024 * 1024));
    return remember();
  }
  QFile file(key);
  if(!file.open(QIODevice::ReadOnly))
  {
    loaded.error = QObject::tr("The file cannot be opened: %1").arg(file.errorString());
    return remember();
  }
  const QByteArray data = file.read(GltfImport::MAX_FILE_BYTES + 1);
  const GltfImport::RiggedResult read = GltfImport::readRiggedMesh(data);
  if(!read.ok())
  {
    loaded.error = read.error;
    return remember();
  }
  QSharedPointer<AvatarSkin> skin(new AvatarSkin);
  const AvatarSkin::Result skeleton = skin->loadSkeleton(m_dataPath);
  if(!skeleton.ok())
  {
    loaded.error = skeleton.error;
    return remember();
  }
  const WornMesh::Result converted = WornMesh::fromRigged(*read.mesh, skin->jointNameLookup());
  if(!converted.ok())
  {
    loaded.error = converted.error;
    return remember();
  }
  const AvatarSkin::Result made = skin->addMesh(*converted.mesh);
  if(!made.ok())
  {
    loaded.error = made.error;
    return remember();
  }
  loaded.notes = converted.notes;
  loaded.skin = skin;
  return remember();
}
