/*
 * PinglyMotion - a pose taken back from the Aurora viewer (WP-13)
 *
 * Aurora (our own fork, Aurora-Viewer-Fork) answers the live link's
 * "pose-get" with the pose the user made in its Poser, as the Poser's own BVH
 * export writes it: a neutral frame, then the pose twice, joint names in
 * Second Life's style ("hip", "mTorso", ...). This file reads that BVH and
 * puts the pose on the current frame of the open animation as keys.
 *
 * Kept free of the window so that tests/aurorapose can check it exactly.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef AURORAPOSE_H
#define AURORAPOSE_H

#include <QByteArray>
#include <QQuaternion>
#include <QString>
#include <QVector>
#include <QVector3D>

#include "rotation.h"

class Animation;

namespace AuroraPose
{
  struct Joint
  {
    // the Second Life name (mPelvis, mTorso, mHandIndex1Left, ...)
    QString slName;
    // the joint's turn in BVH axes, relative to the neutral frame
    QQuaternion rotation;
  };

  struct Pose
  {
    QVector<Joint> joints;
    // how far the hip moved from the neutral frame, in inches (BVH axes)
    QVector3D hipOffset;
    bool hasHipOffset=false;
    // why the text is not a pose, for the status line; empty when it is one
    QString error;
    bool ok() const { return error.isEmpty(); }
  };

  // reads the BVH text Aurora sent: frame 1 against frame 0
  Pose fromBvh(const QByteArray& bvh);

  // Euler angles (degrees, per axis: x, y, z) for a joint whose rotation
  // channels come in this order
  QVector3D eulerFor(const QQuaternion& q,Rotation::Order order);

  struct Outcome
  {
    int changed=0;     // joints that got a new key
    int unknown=0;     // joints of the pose this figure does not have
  };

  // keys on the current frame of anim for every joint whose turn differs
  // from what the frame shows now, and the hip's move; no mirror, no IK.
  // The caller records Undo before and repaints after.
  Outcome apply(Animation* anim,const Pose& pose);

  // the status line after a pose came back
  QString message(const Outcome& outcome);
}

#endif
