/*
 * PinglyMotion - foot lock on the open animation (WP-12)
 *
 * See footlockopen.h.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "footlockopen.h"

#include "animation.h"
#include "bvh.h"

#include <QCoreApplication>

#include <cmath>

namespace FootLockOpen
{
namespace
{
  QString tr(const char* text)
  {
    return QCoreApplication::translate("FootLockOpen",text);
  }

  // the turn of a joint in one frame as the program keeps it: X, Y and Z
  // degrees whatever the order of the channels (BVH::snapshot() writes it so)
  QVector3D rotationOf(const AnimFile::Animation& anim,int joint,int frame)
  {
    const AnimFile::Joint& j=anim.joints[joint];
    float v[3]={0.0f,0.0f,0.0f};
    const size_t base=size_t(frame)*size_t(anim.valuesPerFrame)+size_t(j.firstValue);
    for(int k=0;k<j.channels.size();k++)
    {
      switch(j.channels[k])
      {
        case AnimFile::Channel::XRotation: v[0]=anim.values[base+size_t(k)]; break;
        case AnimFile::Channel::YRotation: v[1]=anim.values[base+size_t(k)]; break;
        case AnimFile::Channel::ZRotation: v[2]=anim.values[base+size_t(k)]; break;
        default: break;
      }
    }
    return QVector3D(v[0],v[1],v[2]);
  }

  bool differs(const QVector3D& a,const QVector3D& b)
  {
    for(int k=0;k<3;k++)
      if(std::fabs(a[k]-b[k])>SAME_DEGREES) return true;
    return false;
  }
}

QList<QMap<int,FrameData>> mergeKeys(const QList<QMap<int,FrameData>>& keys,
                                     const AnimFile::Animation& before,
                                     const AnimFile::Animation& after,
                                     QList<int>* changedJoints)
{
  if(changedJoints) changedJoints->clear();
  const int joints=int(before.joints.size());
  if(keys.size()!=joints+1 || after.joints.size()!=joints || before.frames!=after.frames || before.frames<1 ||
     before.valuesPerFrame!=after.valuesPerFrame ||
     before.values.size()!=size_t(before.frames)*size_t(before.valuesPerFrame) || after.values.size()!=before.values.size())
    return keys;

  QList<QMap<int,FrameData>> out=keys;
  for(int j=0;j<joints;j++)
  {
    if(before.joints[j].kind==AnimFile::JointKind::EndSite) continue;
    int first=-1;
    int last=-1;
    for(int f=0;f<before.frames;f++)
    {
      if(!differs(rotationOf(before,j,f),rotationOf(after,j,f))) continue;
      if(first<0) first=f;
      last=f;
    }
    if(first<0) continue;

    QMap<int,FrameData>& map=out[j+1];
    // the stretch from the key at or before the first change to the key at or
    // after the last change; with no key there, the start or the end
    int from=0;
    int to=before.frames-1;
    for(auto it=map.constBegin();it!=map.constEnd();++it)
    {
      if(it.key()<=first) from=qMax(from,it.key());
      if(it.key()>=last && it.key()<to) to=it.key();
    }
    const QVector3D position=map.contains(from) ? map.value(from).position() : QVector3D();
    for(int f=from;f<=to;f++)
    {
      const QVector3D rotation=rotationOf(after,j,f);
      auto it=map.find(f);
      if(it!=map.end()) it->setRotation(rotation);
      else map.insert(f,FrameData(f,position,rotation));
    }
    if(changedJoints) changedJoints->append(j);
  }
  return out;
}

Outcome apply(BVH& bvh,Animation* anim,const FootLock::LimitTable& limits)
{
  Outcome outcome;
  if(!anim)
  {
    outcome.error=tr("Open an animation first.");
    return outcome;
  }
  const AnimFile::Animation before=bvh.snapshot(anim,AnimFile::Format::Bvh);
  if(before.frames<3)
  {
    outcome.error=tr("The animation is too short. It needs at least three frames.");
    return outcome;
  }
  FootLock::Options options;
  options.limits=limits;
  options.firstFrame=1;   // frame 1 is the start pose
  const FootLock::Contacts contacts=FootLock::findContacts(before,options);
  if(!contacts.ok())
  {
    outcome.error=contacts.error;
    return outcome;
  }
  outcome.contacts=int(contacts.left.size()+contacts.right.size());
  if(outcome.contacts==0) return outcome;
  const FootLock::Glides glides=FootLock::findGlides(before,options);
  if(!glides.ok())
  {
    outcome.error=glides.error;
    return outcome;
  }
  outcome.glides=glides.count();

  const MotionCleanup::Result locked=FootLock::lockFeet(before,options);
  if(!locked.ok())
  {
    outcome.error=locked.error;
    return outcome;
  }
  Animation::Snapshot state=anim->snapshot();
  state.keys=mergeKeys(state.keys,before,*locked.animation,&outcome.joints);
  if(!outcome.changed()) return outcome;
  anim->restore(state);
  anim->setDirty(true);
  return outcome;
}

QString message(const Outcome& outcome)
{
  if(!outcome.ok()) return tr("The feet could not be kept still: %1").arg(outcome.error);
  if(outcome.contacts==0) return tr("No foot stands still on the floor here, so nothing changed.");
  if(!outcome.changed()) return tr("The feet already stand still. Nothing changed.");
  return QCoreApplication::translate("FootLockOpen","The feet stand still now in %n place(s). Undo takes it back.",nullptr,outcome.contacts);
}
}
