/*
 * PinglyMotion - foot lock on the open animation (WP-12, Edit > Keep the feet still)
 *
 * The import window locks the feet of a file while it is imported
 * (src/importoptions.*). This runs the same lock (FootLock::lockFeet(),
 * src/footlock.h) on an animation that is already open: an imported clip, a
 * library clip or a saved .dingle file.
 *
 *  1. The animation is read as one pose per frame (BVH::snapshot()).
 *  2. FootLock::lockFeet() holds each planted foot and lifts a foot that
 *     glides flat along the floor into a low step, from frame 2 on: frame 1
 *     is the start pose that Second Life compares with and does not play.
 *     The control command keep_feet_still runs the same step.
 *  3. Only the joints whose turn changed (thighs, shins, feet) get new keys,
 *     and only between the key before the first changed frame and the key
 *     after the last one: there every frame becomes a key with the locked
 *     turn. Outside that stretch every key stays as it was, so the motion
 *     there does not change at all, easing included.
 *  4. The keys go in through Animation::restore() and the animation is marked
 *     as changed, so Undo takes the whole lock back in one step.
 *
 * mergeKeys() is step 3 on its own, with no animation object, for the tests.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef FOOTLOCKOPEN_H
#define FOOTLOCKOPEN_H

#include "animfile.h"
#include "bvhnode.h"
#include "footlock.h"

#include <QList>
#include <QMap>
#include <QString>

class Animation;
class BVH;

namespace FootLockOpen
{
  // a turn that moved less than this (degrees) counts as unchanged
  constexpr float SAME_DEGREES=1e-3f;

  struct Outcome
  {
    int contacts=0;        // planted stretches of both feet that were held
    int glides=0;          // stretches where a foot glided flat along the floor, lifted
    QList<int> joints;     // joints (index into the snapshot's joints) that got new keys
    QString error;         // empty when it worked

    bool ok() const { return error.isEmpty(); }
    bool changed() const { return !joints.isEmpty(); }
  };

  // the keys of every part after the lock. keys[i+1] are the keys of
  // before.joints[i] (keys[0] is the Avatar Position, as in
  // Animation::Snapshot); before and after are the same skeleton with the same
  // frames. changedJoints gets the joints that got new keys. Wrong sizes give
  // the keys back unchanged.
  QList<QMap<int,FrameData>> mergeKeys(const QList<QMap<int,FrameData>>& keys,
                                       const AnimFile::Animation& before,
                                       const AnimFile::Animation& after,
                                       QList<int>* changedJoints=nullptr);

  // the whole step on an open animation (see the top of this file). Nothing
  // changes when no foot stands still or when it fails.
  Outcome apply(BVH& bvh,Animation* anim,const FootLock::LimitTable& limits);

  // the line for the status bar after apply()
  QString message(const Outcome& outcome);
}

#endif
