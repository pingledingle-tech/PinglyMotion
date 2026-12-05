/*
 * PinglyMotion - two figures held together (WP-19, see figurehold.h)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "figurehold.h"

#include "retarget.h"

#include <QCoreApplication>
#include <QQuaternion>

#include <algorithm>
#include <cmath>
#include <vector>

using AnimFile::Animation;

namespace FigureHold
{
namespace
{
  constexpr int MAX_PASSES=8;

  QString tr(const char* text)
  {
    return QCoreApplication::translate("FigureHold",text);
  }

  TwoBone::Limb findArm(const Animation& anim,Hand hand)
  {
    return TwoBone::findLimb(anim,armChain(hand,0),armChain(hand,1),armChain(hand,2));
  }

  bool placementOk(const Placement& p)
  {
    return std::isfinite(p.sideways) && std::isfinite(p.lift) && std::isfinite(p.scale) && p.scale>0.0f;
  }

  QString check(const Animation& held,const Animation& other,const Options& o)
  {
    if(held.format!=AnimFile::Format::Bvh || other.format!=AnimFile::Format::Bvh)
      return tr("Only motion with a pose in every frame (BVH) can be held.");
    const QString invalid=Retarget::validate(held,true);
    if(!invalid.isEmpty()) return invalid;
    if(other.frames<1 || other.joints.isEmpty() ||
       other.values.size()!=size_t(other.frames)*size_t(other.valuesPerFrame))
      return tr("The other figure has no frames.");
    if(!placementOk(o.held) || !placementOk(o.other)) return tr("A figure's place in the scene is not a number.");
    if(o.blendFrames<0 || o.blendFrames>MAX_BLEND_FRAMES)
      return tr("The hold's blend must be between 0 and %1 frames.").arg(MAX_BLEND_FRAMES);
    const int last=o.lastFrame<0 ? held.frames-1 : o.lastFrame;
    if(o.firstFrame<0 || o.firstFrame>=held.frames || last<o.firstFrame || last>=held.frames)
      return tr("The frames to hold are not part of the animation.");
    if(o.spot==Spot::WhereItIs && (o.spotFrame<0 || o.spotFrame>=held.frames))
      return tr("The frame the hand is measured in is not part of the animation.");
    if(!findArm(held,o.hand).found())
      return o.hand==Hand::Left ? tr("The left arm (upper arm, forearm and hand) was not found.")
                                : tr("The right arm (upper arm, forearm and hand) was not found.");
    if(findTarget(other,o.target)<0) return tr("The other figure has no joint called %1.").arg(o.target);
    return QString();
  }
}

QVector3D Placement::toScene(const QVector3D& file) const
{
  return QVector3D(sideways,0.0f,0.0f)+scale*(file+QVector3D(0.0f,lift,0.0f));
}

QVector3D Placement::toFile(const QVector3D& scene) const
{
  return (scene-QVector3D(sideways,0.0f,0.0f))/scale-QVector3D(0.0f,lift,0.0f);
}

QString armChain(Hand hand,int part)
{
  static const char* const parts[3]={"upperarm.","lowerarm.","hand."};
  return QString::fromLatin1(parts[std::clamp(part,0,2)])+(hand==Hand::Left ? "L" : "R");
}

int findTarget(const Animation& anim,const QString& target)
{
  if(target.isEmpty()) return -1;
  const int byName=anim.findJoint(target);
  if(byName>=0 && anim.joints[byName].kind!=AnimFile::JointKind::EndSite) return byName;
  for(int i=0;i<anim.joints.size();i++)
    if(anim.joints[i].kind!=AnimFile::JointKind::EndSite && Retarget::slChain(anim.joints[i].name)==target) return i;
  return -1;
}

QVector3D jointInScene(const Animation& anim,const Placement& placement,int joint,int frame)
{
  if(joint<0 || joint>=anim.joints.size() || frame<0 || frame>=anim.frames) return QVector3D();
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  TwoBone::forward(anim,frame,world,pos);
  return placement.toScene(pos[static_cast<size_t>(joint)]);
}

std::vector<QVector3D> spots(const Animation& held,const Animation& other,const Options& o)
{
  std::vector<QVector3D> out;
  if(!check(held,other,o).isEmpty()) return out;
  const int target=findTarget(other,o.target);
  const size_t t=static_cast<size_t>(target);
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;

  // Spot::WhereItIs: the hand's place in the joint's own frame, in units of the other figure
  QVector3D local;
  if(o.spot==Spot::WhereItIs)
  {
    const TwoBone::Limb arm=findArm(held,o.hand);
    TwoBone::forward(held,o.spotFrame,world,pos);
    const QVector3D wrist=o.held.toScene(pos[static_cast<size_t>(arm.end)]);
    TwoBone::forward(other,std::min(o.spotFrame,other.frames-1),world,pos);
    local=world[t].conjugated().rotatedVector((wrist-o.other.toScene(pos[t]))/o.other.scale);
  }

  out.reserve(static_cast<size_t>(held.frames));
  for(int f=0;f<held.frames;f++)
  {
    TwoBone::forward(other,std::min(f,other.frames-1),world,pos);
    QVector3D spot=o.other.toScene(pos[t]);
    if(o.spot==Spot::WhereItIs) spot+=o.other.scale*world[t].rotatedVector(local);
    out.push_back(spot);
  }
  return out;
}

Result hold(const Animation& held,const Animation& other,const Options& o)
{
  Result r;
  r.error=check(held,other,o);
  if(!r.error.isEmpty()) return r;
  const std::vector<QVector3D> wanted=spots(held,other,o);
  const TwoBone::Limb arm=findArm(held,o.hand);
  const size_t end=static_cast<size_t>(arm.end),middle=static_cast<size_t>(arm.middle);
  const int last=o.lastFrame<0 ? held.frames-1 : o.lastFrame;
  // the blend never reaches the start pose (frame 0) unless the stretch itself starts there
  const int from=o.firstFrame==0 ? 0 : std::max(1,o.firstFrame-o.blendFrames);
  const int to=std::min(held.frames-1,last+o.blendFrames);
  // a straight arm bends the forearm forward: about the elbow's Y axis, plus on the left, minus on the right
  const QVector3D straightLocal(0.0f,o.hand==Hand::Left ? 1.0f : -1.0f,0.0f);

  Animation out=held;
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  for(int f=from;f<=to;f++)
  {
    const int d=f<o.firstFrame ? o.firstFrame-f : f>last ? f-last : 0;
    const float weight=d==0 ? 1.0f : TwoBone::smoothstep(1.0f-float(d)/float(o.blendFrames+1));
    if(weight<=0.0f) continue;
    TwoBone::forward(held,f,world,pos);
    const QQuaternion handWorld=world[end];
    const QVector3D wrist=pos[end];
    const QVector3D spot=o.held.toFile(wanted[static_cast<size_t>(f)]);
    const QVector3D toSpot=spot-wrist;
    const QVector3D target=wrist+toSpot*TwoBone::reachable(arm,pos,toSpot,weight);
    r.held++;
    // one pass is exact; when a joint limit holds a joint back, the next passes
    // let the other joint of the arm make up for it
    for(int pass=0;pass<MAX_PASSES;pass++)
    {
      if(pass>0) TwoBone::forward(out,f,world,pos);
      if((pos[end]-target).length()<=REACHED) break;
      TwoBone::solve(out,held,arm,f,target,handWorld,world[middle].rotatedVector(straightLocal),world,pos,o.limits);
    }
    if(d==0)
    {
      TwoBone::forward(out,f,world,pos);
      if((pos[end]-spot).length()*o.held.scale>OUT_OF_REACH) r.outOfReach++;
    }
  }
  r.animation=std::move(out);
  return r;
}
}
