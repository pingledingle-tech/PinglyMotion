/*
 * PinglyMotion - the hand hold of two figures on open animations (WP-19,
 * see figureholdopen.h)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "figureholdopen.h"

#include "animation.h"
#include "bvh.h"
#include "constants.h"
#include "footlockopen.h"

#include <QCoreApplication>
#include <QFile>

namespace FigureHoldOpen
{
namespace
{
  QString tr(const char* text)
  {
    return QCoreApplication::translate("FigureHoldOpen",text);
  }

  AnimFile::Animation readSkeleton(const QString& path)
  {
    QFile file(path);
    if(file.size()>AnimFile::MAX_FILE_BYTES || !file.open(QIODevice::ReadOnly)) return AnimFile::Animation();
    AnimFile::Result result=AnimFile::parseBvh(file.readAll());
    return result.ok() ? *result.animation : AnimFile::Animation();
  }
}

void useBoneLengths(AnimFile::Animation& model,const AnimFile::Animation& skeleton)
{
  for(AnimFile::Joint& joint : model.joints)
  {
    // the root's offset is where the hip starts; the position channels move it, keep the file's
    if(joint.parent<0 || joint.kind==AnimFile::JointKind::EndSite) continue;
    const int i=skeleton.findJoint(joint.name);
    if(i<0) continue;
    for(int k=0;k<3;k++) joint.offset[k]=skeleton.joints[i].offset[k];
  }
}

const AnimFile::Animation& programSkeleton(bool male)
{
  static const AnimFile::Animation maleSkeleton=readSkeleton(Constants::maleBvhPath());
  static const AnimFile::Animation femaleSkeleton=readSkeleton(Constants::femaleBvhPath());
  return male ? maleSkeleton : femaleSkeleton;
}

FigureHold::Placement placementOf(Animation* anim,float sideways,float extraLift)
{
  FigureHold::Placement p;
  p.sideways=sideways;
  if(!anim) return p;
  p.scale=anim->getAvatarScale();
  p.lift=anim->standingLift()+extraLift;
  return p;
}

Outcome apply(BVH& bvh,Animation* held,Animation* other,const FigureHold::Options& options)
{
  Outcome outcome;
  if(!held || !other || held==other)
  {
    outcome.error=tr("The scene needs two figures.");
    return outcome;
  }
  const AnimFile::Animation before=bvh.snapshot(held,AnimFile::Format::Bvh);
  if(before.frames<2)
  {
    outcome.error=tr("The animation is too short. It needs at least two frames.");
    return outcome;
  }
  AnimFile::Animation heldModel=before;
  AnimFile::Animation otherModel=bvh.snapshot(other,AnimFile::Format::Bvh);
  useBoneLengths(heldModel,programSkeleton(held->getFigureType()==Animation::FIGURE_MALE));
  useBoneLengths(otherModel,programSkeleton(other->getFigureType()==Animation::FIGURE_MALE));

  const FigureHold::Result result=FigureHold::hold(heldModel,otherModel,options);
  if(!result.ok())
  {
    outcome.error=result.error;
    return outcome;
  }
  outcome.held=result.held;
  outcome.outOfReach=result.outOfReach;
  // the merge compares turns only, so the changed bone lengths do not count as a change
  Animation::Snapshot state=held->snapshot();
  state.keys=FootLockOpen::mergeKeys(state.keys,before,*result.animation,&outcome.joints);
  if(!outcome.changed()) return outcome;
  held->restore(state);
  held->setDirty(true);
  return outcome;
}

QString message(const Outcome& outcome)
{
  if(!outcome.ok()) return tr("The hand could not be held: %1").arg(outcome.error);
  if(!outcome.changed()) return tr("The hand is already there. Nothing changed.");
  if(outcome.outOfReach>0)
    return QCoreApplication::translate("FigureHoldOpen",
                                       "The hand holds on in %n frame(s), but %1 are out of reach: move the figures closer. Undo takes it back.",
                                       nullptr,outcome.held).arg(outcome.outOfReach);
  return QCoreApplication::translate("FigureHoldOpen","The hand holds on in %n frame(s). Undo takes it back.",nullptr,outcome.held);
}
}
