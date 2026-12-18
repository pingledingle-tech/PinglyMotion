/*
 * PinglyMotion - props of the scene and the animation file
 *
 * The props the user placed are saved with the animation in the .dingle file ("props",
 * docs/DINGLE_FORMAT.md) and put back when the file is opened. An old .prp file opens through
 * the same code. These functions have no window, so they can be tested.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PROPSINSCENE_H
#define PROPSINSCENE_H

#include <QByteArray>
#include <QList>
#include <QSharedPointer>
#include <QString>

#include "propfile.h"

class Mesh;
class Prop;
class PropManager;

namespace PropsInScene
{
  // the props of the scene as records, in the order of the scene (name, shape, place, size, turn,
  // attachment point). A colour a script gave a prop (Script Lab) is not kept.
  QList<PropRecord> recordsOf(const PropManager& props);

  // puts one record into the scene under its own name; a name that is empty or taken gives the
  // usual "Box 0", "Box 1", ... The mesh is the one of the record's shape. Returns the new prop.
  Prop* addRecord(PropManager& props, const PropRecord& record, const QSharedPointer<Mesh>& mesh);

  // A mesh prop's file in a .dingle file (WP-10 A1): relative to the folder of the .dingle file, with
  // "/" (so the animation and its meshes can move together); absolute only when there is no relative
  // way (another drive). An empty document file keeps the path as it is.
  QString storedMeshPath(const QString& meshFile, const QString& documentFile);
  // the other way: a relative path from the file becomes absolute next to the document file
  QString resolvedMeshPath(const QString& storedPath, const QString& documentFile);
  // every mesh prop of the records with storedMeshPath()
  QList<PropRecord> withStoredMeshPaths(QList<PropRecord> records, const QString& documentFile);

  // What File > Open does with a .prp file: the records of the file, or why it cannot be read
  struct OpenResult
  {
    QList<PropRecord> props;
    QString error;
    bool ok() const { return error.isEmpty(); }
  };
  OpenResult readPropFile(const QString& fileName);

  // true when File > Open should treat this file name as a prop file
  bool isPropFileName(const QString& fileName);

  // What File > Save Props does: the name with ".prp" at the end (kept when it is there in any case)
  QString withPrpEnding(const QString& fileName);
  // writes the records as a .prp file in one go (the old file stays whole when writing fails);
  // empty when it worked, otherwise why not, for the user
  QString writePropFile(const QString& fileName, const QList<PropRecord>& records);
}

#endif
