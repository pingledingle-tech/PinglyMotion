/*
 * PinglyMotion - props of the scene and the animation file
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "propsinscene.h"

#include "propmanager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QSaveFile>

QList<PropRecord> PropsInScene::recordsOf(const PropManager& props)
{
  QList<PropRecord> records;
  for(int index=0;index<props.count();index++)
  {
    const Prop* prop=props.at(index);
    if(!prop) continue;
    PropRecord record;
    record.name=prop->name();
    record.type=int(prop->propType());
    for(int i=0;i<3;i++)
    {
      record.position[i]=prop->position()[i];
      record.scale[i]=prop->scale()[i];
      record.rotation[i]=prop->rotation()[i];
    }
    record.attachment=int(prop->isAttached());
    record.meshFile=prop->meshFile();
    record.worn=prop->worn();
    records << record;
  }
  return records;
}

Prop* PropsInScene::addRecord(PropManager& props, const PropRecord& record, const QSharedPointer<Mesh>& mesh)
{
  Prop* prop=props.addProp(static_cast<Prop::PropType>(record.type), mesh, record.attachment,
                           record.position[0], record.position[1], record.position[2],
                           record.scale[0], record.scale[1], record.scale[2],
                           record.rotation[0], record.rotation[1], record.rotation[2],
                           record.name);
  if(prop && record.type==PropFile::MESH_TYPE)
  {
    prop->setMeshFile(record.meshFile);
    prop->setWorn(record.worn);
  }
  return prop;
}

QString PropsInScene::storedMeshPath(const QString& meshFile, const QString& documentFile)
{
  if(meshFile.isEmpty() || documentFile.isEmpty()) return meshFile;
  const QString relative=QFileInfo(documentFile).absoluteDir().relativeFilePath(QFileInfo(meshFile).absoluteFilePath());
  // on another drive (Windows) there is no relative path: the absolute one stays
  return QDir::fromNativeSeparators(QFileInfo(relative).isAbsolute() ? meshFile : relative);
}

QString PropsInScene::resolvedMeshPath(const QString& storedPath, const QString& documentFile)
{
  if(storedPath.isEmpty() || QFileInfo(storedPath).isAbsolute() || documentFile.isEmpty()) return storedPath;
  return QDir::cleanPath(QFileInfo(documentFile).absoluteDir().absoluteFilePath(storedPath));
}

QList<PropRecord> PropsInScene::withStoredMeshPaths(QList<PropRecord> records, const QString& documentFile)
{
  for(PropRecord& record : records)
    if(record.type==PropFile::MESH_TYPE) record.meshFile=storedMeshPath(record.meshFile,documentFile);
  return records;
}

bool PropsInScene::isPropFileName(const QString& fileName)
{
  return QFileInfo(fileName).suffix().compare(QLatin1String("prp"), Qt::CaseInsensitive) == 0;
}

QString PropsInScene::withPrpEnding(const QString& fileName)
{
  return isPropFileName(fileName) ? fileName : fileName + QStringLiteral(".prp");
}

QString PropsInScene::writePropFile(const QString& fileName, const QList<PropRecord>& records)
{
  const QByteArray bytes = PropFile::write(records);
  QSaveFile file(fileName);
  if(!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
    return QObject::tr("The props could not be saved: %1\nPick another folder or free some disk space, then try again.").arg(file.errorString());
  return QString();
}

PropsInScene::OpenResult PropsInScene::readPropFile(const QString& fileName)
{
  OpenResult result;
  QFile file(fileName);
  if(!file.exists())
    result.error = QObject::tr("The file was not found.");
  else if(!file.open(QIODevice::ReadOnly))
    result.error = file.errorString();
  else if(file.size() > PropFile::MAX_FILE_BYTES)
    result.error = QObject::tr("The prop file is larger than %1 KB.").arg(PropFile::MAX_FILE_BYTES / 1024);
  else
  {
    const PropFile::Result parsed = PropFile::parse(file.readAll());
    if(parsed.ok()) result.props = *parsed.props;
    else result.error = parsed.error;
  }
  return result;
}
