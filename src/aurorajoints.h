/*
 * PinglyMotion - joints on and off for the live link to Aurora (WP-21)
 *
 * While the live link is on, each joint can be left out of what goes to
 * Aurora. A joint that is left out is moved by the animation that plays on
 * the avatar in Aurora (a dance, an AO pose), so you can work on one arm in
 * PinglyMotion while the rest of the body keeps playing.
 *
 * How a joint is left out depends on the message (docs/AURORA_LINK.md):
 *  - "pose": its rotation is not in the message. The Avatar Position (the
 *    track "position") off leaves out the hip offset ("positions").
 *  - "pose-bvh" and the whole animation of "anim": a BVH must name every
 *    joint, so the joint keeps the values of the first frame in every frame.
 *    A joint that never changes counts as not animated, as in Second Life.
 *
 * No window and no network here, so the tests can check it exactly. The
 * choice is not saved in the file and changes nothing in Save or Export.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef AURORAJOINTS_H
#define AURORAJOINTS_H

#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include "animfile.h"

class BVHNode;

namespace AuroraJoints
{
  // the name of the track that moves the whole figure (JointList::POSITION_TRACK)
  inline const QString positionTrack() { return QStringLiteral("position"); }

  // the "pose" message without the joints that are off: their rotations go,
  // and the hip offset goes when the Avatar Position is off
  QJsonObject leaveOut(const QJsonObject& pose,const QSet<QString>& off);

  // a BVH model (AnimFile::Format::Bvh, a value for every frame) in which the
  // joints that are off keep the values of frame 0 in every frame: their
  // rotation channels, and the position channels when the Avatar Position is off
  void holdStill(AnimFile::Animation& model,const QSet<QString>& off);

  // the joint and every joint below it, by their names in the file, in file
  // order (End Sites left out): "Only this limb". The Avatar Position gives itself.
  QStringList limb(BVHNode* node);
}

#endif
