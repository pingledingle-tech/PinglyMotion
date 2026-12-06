/*
 * PinglyMotion - glTF import: what gltfimport.cpp and gltfsource.cpp share
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_GLTFIMPORT_INTERNAL_H
#define PINGLYMOTION_GLTFIMPORT_INTERNAL_H

#include <QMatrix4x4>
#include <QQuaternion>
#include <QStringList>
#include <QVector3D>

namespace GltfImport
{
namespace detail
{
  // at most this many notes, each only once
  constexpr int MAX_NOTES=20;
  // adds a note for the user (gltfimport.cpp)
  void addNote(QStringList& notes,const QString& note);
  // translation, rotation and scale as one matrix (gltfsource.cpp)
  QMatrix4x4 trs(const QVector3D& t,const QQuaternion& r,const QVector3D& s);
}
}

#endif
