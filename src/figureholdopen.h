/*
 * PinglyMotion - the hand hold of two figures on open animations (WP-19)
 *
 * FigureHold::hold() (src/figurehold.h) works on the plain data model. This
 * runs it on the two figures of the scene:
 *
 *  1. both animations are read as one pose per frame (BVH::snapshot()), with
 *     the bone lengths of the program's own skeleton for each figure's body
 *     (data/SLFemale.bvh or data/SLMale.bvh, as the 3D view draws them; a
 *     joint the skeleton does not have keeps the file's own);
 *  2. FigureHold::hold() moves the arm of the held hand, with the figures'
 *     places in the scene (placementOf());
 *  3. only the arm's joints get new keys, and only between the key before the
 *     first changed frame and the key after the last one (the merge of Edit >
 *     Keep the feet still, FootLockOpen::mergeKeys());
 *  4. the keys go in through Animation::restore() and the animation is marked
 *     as changed, so Undo takes the whole hold back in one step. The other
 *     figure is never changed.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef FIGUREHOLDOPEN_H
#define FIGUREHOLDOPEN_H

#include "animfile.h"
#include "figurehold.h"

#include <QList>
#include <QString>

class Animation;
class BVH;

namespace FigureHoldOpen
{
  struct Outcome
  {
    int held=0;            // frames whose hand was moved toward the spot
    int outOfReach=0;      // frames of the stretch the hand could not reach
    QList<int> joints;     // joints (index into the snapshot's joints) that got new keys
    QString error;         // empty when it worked

    bool ok() const { return error.isEmpty(); }
    bool changed() const { return !joints.isEmpty(); }
  };

  // the bone lengths of a skeleton put into a model, joint by joint by name;
  // joints the skeleton does not have stay as they are
  void useBoneLengths(AnimFile::Animation& model,const AnimFile::Animation& skeleton);

  // the program's skeleton for a body (data/SLMale.bvh or data/SLFemale.bvh),
  // read once; empty (no joints) when the file cannot be read
  const AnimFile::Animation& programSkeleton(bool male);

  // where an open figure stands: its sideways place (FigureSpec::placeOffset()),
  // its avatar scale and the lift of its start pose (Animation::standingLift());
  // extraLift is added to the lift (the 3D view's foot drop of the body)
  FigureHold::Placement placementOf(Animation* anim,float sideways,float extraLift=0.0f);

  // the whole step: hold the hand of figure held on figure other. options
  // give hand, target, spot and frames; held and other in options are the
  // figures' places (placementOf()). Nothing changes when it fails.
  Outcome apply(BVH& bvh,Animation* held,Animation* other,const FigureHold::Options& options);

  // the line for the status bar after apply()
  QString message(const Outcome& outcome);
}

#endif
