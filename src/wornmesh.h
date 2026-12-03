/*
 * PinglyMotion - a mesh that bends with the skeleton (WP-10 A2)
 *
 * Turns the skinned mesh of a .glb or .gltf file (GltfImport::readRiggedMesh)
 * into the program's own skinned mesh (PMMesh), so the avatar body's drawing
 * (AvatarSkin, SkinRenderer) bends it with the figure like the body itself.
 * This is what Second Life does with rigged clothes and bodies.
 *
 * Joints: each joint of the file is found by its name, as the Second Life
 * skeleton names it (mPelvis, mTorso, mHandIndex1Left ... as Avastar and
 * Bento Buddy name their bones), as the BVH files name it (hip, abdomen,
 * lShldr ...), or as a collision volume of fitted mesh (PELVIS, BELLY,
 * L_UPPER_ARM ...: it follows the joint it hangs on). Case does not matter.
 * A joint with another name follows the nearest joint above it in the file
 * that has a known name. A file where no joint has a known name is refused.
 *
 * Place and axes: the file is in metres with Y up (a Blender export). The
 * front is found from the skeleton: the left joints (hips, shoulders ...)
 * must be on the figure's left, so a file that faces another way is turned
 * a quarter, half or three quarters round its up axis. The mesh is then
 * moved so its pelvis joint is where the program's pelvis is (when the file
 * has one), because Second Life places rigged mesh by the skeleton, not by
 * the place the mesh had in Blender. Like Second Life without "joint
 * positions", the mesh follows the program's skeleton: a skeleton in the
 * file with other bone lengths is not used.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef WORNMESH_H
#define WORNMESH_H

#include <QHash>
#include <QString>
#include <QStringList>

#include <optional>

#include "gltfimport.h"
#include "pmmesh.h"

namespace WornMesh
{
  // where the program's pelvis is above the feet, metres (AvatarSkin uses the same)
  constexpr float PELVIS_HEIGHT=1.067015f;
  // vertices of one part of the result (PMMesh indices are 16 bit), a whole number of triangles
  constexpr int MAX_PART_VERTICES=65535;

  struct Result
  {
    std::optional<PMMesh> mesh;   // Second Life axes and metres, feet at 0, joints by SL name
    QString error;                // why the mesh cannot bend with the skeleton, for the user
    QStringList notes;            // what was changed or left out, for the user
    int quarterTurns=0;           // how far the file was turned round its up axis (0 to 3)

    bool ok() const { return mesh.has_value(); }
  };

  // the SL name of a collision volume (fitted mesh), or "" for any other name; upper case
  QString collisionVolumeJoint(const QString& name);

  // The SL name for a joint name from the file: known maps lower case names
  // (SL names and BVH names) to SL names. "" when the name is not known.
  QString slName(const QString& name,const QHash<QString,QString>& known);

  // the whole conversion; known as for slName()
  Result fromRigged(const GltfImport::RiggedMeshData& data,const QHash<QString,QString>& known);
}

#endif
