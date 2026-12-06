/*
 * PinglyMotion - put the body on the floor of the open animation
 * (control command put_on_floor)
 *
 * The import puts the body on the floor by itself (src/floorfit.h). This
 * does the same for an animation that is already open, for example a clip
 * of a library converted before that step existed, or one that floats after
 * editing:
 *
 *  1. The animation is read as one pose per frame (BVH::snapshot()).
 *  2. FloorFit::measure() finds how far the lowest point of the body over
 *     frames 2 to the last is from the floor of frame 1.
 *  3. Every key of the hip position (the Avatar Position track) from frame 2
 *     on goes up or down by that amount; when that track has no key after
 *     frame 1, one is made at frame 2. Turns are not touched.
 *  4. The keys go in through Animation::restore() and the animation is
 *     marked as changed, so Undo takes it back in one step.
 *
 * A clip already within FloorFit::TOLERANCE of the floor is left as it is.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef FLOOROPEN_H
#define FLOOROPEN_H

#include "bvhnode.h"

#include <QList>
#include <QMap>
#include <QString>

class Animation;
class BVH;

namespace FloorOpen
{
  struct Outcome
  {
    double gap=0.0;       // how far the lowest point was above the floor (inches; negative: under it)
    double shift=0.0;     // how far the hip moved (inches, + is up); 0 when nothing changed
    QString lowestPart;   // the body part that touches the floor
    int lowestFrame=-1;   // and the frame, counted from 1
    QString error;        // empty when it worked

    bool ok() const { return error.isEmpty(); }
    bool changed() const { return shift!=0.0; }
  };

  // the Avatar Position keys (keys[0] of Animation::Snapshot) with every key
  // from frame 1 (0-based) on moved up by shift; a key at frame 1 is made from
  // the position of frame 0 when there is none after it. For the tests.
  QMap<int,FrameData> shiftPositions(const QMap<int,FrameData>& positions,double shift);

  // the whole step on an open animation (see the top of this file)
  Outcome apply(BVH& bvh,Animation* anim);
}

#endif
