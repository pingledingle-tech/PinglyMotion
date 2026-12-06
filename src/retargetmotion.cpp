/*
 * PinglyMotion – retargeting core (issue #16, step 1), part 3: maths and the transfer; see retarget.h
 *
 * The design follows Mesh2Motion's retargeting pipeline
 * (https://github.com/Mesh2Motion/mesh2motion-app, MIT licence). No code was
 * copied; it is written from the idea, with Qt maths and Second Life slots.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */


// Part 3 of the retargeting core (maths and the transfer of the motion); retarget.cpp has parts 1 and 2.

#include "retarget.h"
#include "mathutil.h"
#include "rotation.h"
#include "retarget_internal.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QVector3D>

#include <algorithm>
#include <cmath>

namespace Retarget
{

using AnimFile::Animation;
using AnimFile::Channel;
using AnimFile::Joint;
using AnimFile::JointKind;
using AnimFile::RotationOrder;

// -------------------------------------------------------------------------
// part 3: maths
// -------------------------------------------------------------------------

namespace
{
  using Rotation::axesOf;

  QVector3D axisVector(int axis)
  {
    return QVector3D(axis==0 ? 1.0f : 0.0f,axis==1 ? 1.0f : 0.0f,axis==2 ? 1.0f : 0.0f);
  }

  QQuaternion axisTurn(int axis,float degrees)
  {
    return QQuaternion::fromAxisAndAngle(axisVector(axis),degrees);
  }

  void eulerFromAxes(const QQuaternion& q,const int axes[3],float angles[3])
  {
    double degrees[3];
    Rotation::eulerFromAxes(q,axes,degrees);
    for(int i=0;i<3;i++) angles[i]=float(degrees[i]);
  }

  // the rotation axes of a joint in channel order; false unless 0 or 3 different ones
  bool rotationAxes(const Joint& joint,QVector<int>& axes)
  {
    axes.clear();
    for(Channel c : joint.channels)
    {
      if(c==Channel::XRotation) axes << 0;
      else if(c==Channel::YRotation) axes << 1;
      else if(c==Channel::ZRotation) axes << 2;
    }
    if(axes.isEmpty()) return true;
    return axes.size()==3 && axes[0]!=axes[1] && axes[1]!=axes[2] && axes[0]!=axes[2];
  }

  // the local turn and translation of a joint in one frame, channels in file order
  void localTransform(const Animation& anim,int joint,int frame,QQuaternion& rot,QVector3D& pos)
  {
    const Joint& j=anim.joints[joint];
    rot=QQuaternion();
    pos=QVector3D(float(j.offset[0]),float(j.offset[1]),float(j.offset[2]));
    if(frame<0 || frame>=anim.frames) return;
    for(int c=0;c<j.channels.size();c++)
    {
      const float v=anim.value(frame,j.firstValue+c);
      switch(j.channels[c])
      {
        case Channel::XPosition: pos[0]+=v; break;
        case Channel::YPosition: pos[1]+=v; break;
        case Channel::ZPosition: pos[2]+=v; break;
        case Channel::XRotation: rot=rot*axisTurn(0,v); break;
        case Channel::YRotation: rot=rot*axisTurn(1,v); break;
        case Channel::ZRotation: rot=rot*axisTurn(2,v); break;
      }
    }
  }

  // world turns and positions of all joints; frame -1 is the header rest pose
  void forward(const Animation& anim,int frame,bool withPositions,
               std::vector<QQuaternion>& world,std::vector<QVector3D>& pos)
  {
    const int n=anim.joints.size();
    world.resize(static_cast<size_t>(n));
    pos.resize(static_cast<size_t>(n));
    for(int i=0;i<n;i++)
    {
      QQuaternion r;
      QVector3D t;
      localTransform(anim,i,frame,r,t);
      if(!withPositions && i>0)
      {
        // the rest pose positions come from the offsets only
        const Joint& j=anim.joints[i];
        t=QVector3D(float(j.offset[0]),float(j.offset[1]),float(j.offset[2]));
      }
      const int p=anim.joints[i].parent;
      if(p<0)
      {
        world[0]=r.normalized();
        pos[0]=withPositions ? t : QVector3D();
      }
      else
      {
        world[i]=(world[p]*r).normalized();
        pos[i]=pos[p]+world[p].rotatedVector(t);
      }
    }
  }

  using MathUtil::finite;

  // body axes from the rest pose: left, up and forward (left × up), as matrix columns
  bool bodyBasis(const QVector3D& pelvis,const QVector3D& head,const QVector3D& leftHip,
                 const QVector3D& rightHip,QVector3D basis[3])
  {
    QVector3D up=head-pelvis;
    if(!finite(up) || up.length()<1e-5f) return false;
    up.normalize();
    QVector3D left=leftHip-rightHip;
    left-=QVector3D::dotProduct(left,up)*up;
    if(!finite(left) || left.length()<1e-5f) return false;
    left.normalize();
    basis[0]=left;
    basis[1]=up;
    basis[2]=QVector3D::crossProduct(left,up);
    return true;
  }

  // the turn from source world axes to target world axes, snapped to whole
  // quarter turns when the skeletons are only a little off (a leaning neck)
  QQuaternion axisChange(const QVector3D src[3],const QVector3D dst[3])
  {
    // A = Bt * Bs^T
    float a[3][3];
    for(int r=0;r<3;r++)
      for(int c=0;c<3;c++)
      {
        float v=0.0f;
        for(int k=0;k<3;k++) v+=dst[k][r]*src[k][c];
        a[r][c]=v;
      }
    float snapped[3][3]={{0,0,0},{0,0,0},{0,0,0}};
    bool rowUsed[3]={false,false,false};
    bool snap=true;
    for(int c=0;c<3 && snap;c++)
    {
      int best=0;
      for(int r=1;r<3;r++) if(std::fabs(a[r][c])>std::fabs(a[best][c])) best=r;
      if(std::fabs(a[best][c])<0.9f || rowUsed[best]) snap=false;
      else
      {
        rowUsed[best]=true;
        snapped[best][c]=a[best][c]>0 ? 1.0f : -1.0f;
      }
    }
    if(snap)
    {
      const float det=snapped[0][0]*(snapped[1][1]*snapped[2][2]-snapped[1][2]*snapped[2][1])
                     -snapped[0][1]*(snapped[1][0]*snapped[2][2]-snapped[1][2]*snapped[2][0])
                     +snapped[0][2]*(snapped[1][0]*snapped[2][1]-snapped[1][1]*snapped[2][0]);
      if(det>0.5f)
        for(int r=0;r<3;r++) for(int c=0;c<3;c++) a[r][c]=snapped[r][c];
    }
    QMatrix3x3 m;
    for(int r=0;r<3;r++) for(int c=0;c<3;c++) m(r,c)=a[r][c];
    return QQuaternion::fromRotationMatrix(m).normalized();
  }

  // swing-twist rest pose correction: the turn that takes the target bone
  // direction onto the source bone direction (swing), then rolls it about the
  // bone so that a body axis (forward, or up for bones that point forward)
  // keeps its place (twist)
  QQuaternion restCorrection(QVector3D t,QVector3D s,const QVector3D& forward,const QVector3D& up)
  {
    t.normalize();
    s.normalize();
    const QQuaternion swing=QQuaternion::rotationTo(t,s);
    const float along=std::max(std::fabs(QVector3D::dotProduct(t,forward)),
                               std::fabs(QVector3D::dotProduct(s,forward)));
    const QVector3D pole=along>0.7f ? up : forward;
    QVector3D pt=pole-QVector3D::dotProduct(pole,t)*t;
    QVector3D ps=pole-QVector3D::dotProduct(pole,s)*s;
    if(pt.length()<1e-4f || ps.length()<1e-4f) return swing;
    pt=swing.rotatedVector(pt.normalized());
    ps.normalize();
    const float angle=std::atan2(QVector3D::dotProduct(QVector3D::crossProduct(pt,ps),s),
                                 QVector3D::dotProduct(pt,ps));
    if(!std::isfinite(angle)) return swing;
    return (QQuaternion::fromAxisAndAngle(s,float(angle*180.0/PI))*swing).normalized();
  }

  QString checkMapping(const Mapping& mapping,const Animation& source,const Animation& target)
  {
    if(mapping.pairs.isEmpty()) return QObject::tr("No joint of the animation matches the target skeleton.");
    if(mapping.pairs.size()>MAX_PAIRS) return QObject::tr("The joint mapping has too many rows.");
    QVector<char> s(source.joints.size(),0);
    QVector<char> t(target.joints.size(),0);
    for(const auto& p : mapping.pairs)
    {
      if(p.first<0 || p.first>=source.joints.size() || p.second<0 || p.second>=target.joints.size())
        return QObject::tr("The joint mapping names a joint that does not exist.");
      if(source.joints[p.first].kind==JointKind::EndSite || target.joints[p.second].kind==JointKind::EndSite)
        return QObject::tr("The joint mapping uses an End Site.");
      if(s[p.first]++ || t[p.second]++)
        return QObject::tr("The joint mapping uses a joint twice.");
    }
    return QString();
  }
}

QQuaternion eulerToQuaternion(const float angles[3],RotationOrder order)
{
  int axes[3];
  if(!axesOf(order,axes)) return QQuaternion();
  return (axisTurn(axes[0],angles[0])*axisTurn(axes[1],angles[1])*axisTurn(axes[2],angles[2])).normalized();
}

void quaternionToEuler(const QQuaternion& q,RotationOrder order,float angles[3])
{
  int axes[3];
  if(!axesOf(order,axes)) { angles[0]=angles[1]=angles[2]=0.0f; return; }
  eulerFromAxes(q,axes,angles);
}

QString validate(const Animation& anim,bool needFrames)
{
  const int n=anim.joints.size();
  if(n<1) return QObject::tr("It has no joints.");
  if(n>AnimFile::MAX_JOINTS) return QObject::tr("It has more than %1 joints.").arg(AnimFile::MAX_JOINTS);
  int values=0;
  for(int i=0;i<n;i++)
  {
    const Joint& j=anim.joints[i];
    if(i==0)
    {
      if(j.parent!=-1 || j.depth!=0 || j.kind==JointKind::EndSite) return QObject::tr("The first joint is not a root.");
    }
    else
    {
      if(j.parent<0 || j.parent>=i || j.kind==JointKind::Root) return QObject::tr("The joint tree is broken.");
      if(anim.joints[j.parent].kind==JointKind::EndSite) return QObject::tr("An End Site has children.");
      if(j.depth!=anim.joints[j.parent].depth+1) return QObject::tr("The joint tree is broken.");
    }
    if(j.depth>AnimFile::MAX_DEPTH) return QObject::tr("The joints are nested too deeply.");
    if(j.channels.size()>AnimFile::MAX_CHANNELS) return QObject::tr("A joint has too many channels.");
    if(j.kind==JointKind::EndSite && !j.channels.isEmpty()) return QObject::tr("An End Site has channels.");
    int seen=0;
    for(Channel c : j.channels)
    {
      const int bit=1<<int(c);
      if(seen & bit) return QObject::tr("A joint has the same channel twice.");
      seen|=bit;
    }
    if(j.firstValue!=values) return QObject::tr("The channels of the joints do not add up.");
    values+=j.channels.size();
    for(double o : j.offset)
      if(!std::isfinite(o) || std::fabs(o)>1.0e6) return QObject::tr("A joint offset is not a usable number.");
  }
  if(anim.valuesPerFrame!=values) return QObject::tr("The channels of the joints do not add up.");
  if(anim.frames<0 || anim.frames>AnimFile::MAX_FRAMES)
    return QObject::tr("It has more than %1 frames.").arg(AnimFile::MAX_FRAMES);
  if(needFrames)
  {
    if(anim.frames<1) return QObject::tr("It has no frames.");
    if(!std::isfinite(anim.frameTime) || anim.frameTime<AnimFile::MIN_FRAME_TIME || anim.frameTime>AnimFile::MAX_FRAME_TIME)
      return QObject::tr("The frame time must be from 0.001 to 10 seconds.");
  }
  if(anim.values.size()!=static_cast<size_t>(anim.frames)*static_cast<size_t>(anim.valuesPerFrame))
    return QObject::tr("The number of motion values is wrong.");
  for(float v : anim.values)
    if(!std::isfinite(v) || std::fabs(v)>1.0e7f) return QObject::tr("A motion value is not a usable number.");
  return QString();
}

Result retarget(const Animation& source,const Animation& target,const Options& options)
{
  QString error=validate(source,true);
  if(!error.isEmpty())
  {
    Result r;
    r.error=QObject::tr("The animation cannot be used: %1").arg(error);
    return r;
  }
  error=validate(target,false);
  if(!error.isEmpty())
  {
    Result r;
    r.error=QObject::tr("The target skeleton cannot be used: %1").arg(error);
    return r;
  }
  return retarget(source,target,mapSkeletons(source,target),options);
}

Result retarget(const Animation& source,const Animation& target,const Mapping& mapping,const Options& options)
{
  Result r;
  r.mapping=mapping;

  QString error=validate(source,true);
  if(!error.isEmpty()) { r.error=QObject::tr("The animation cannot be used: %1").arg(error); return r; }
  error=validate(target,false);
  if(!error.isEmpty()) { r.error=QObject::tr("The target skeleton cannot be used: %1").arg(error); return r; }
  if(!mapping.missingTarget.isEmpty())
  {
    r.error=QObject::tr("The target skeleton has no joints for: %1.").arg(mapping.missingTarget.join(", "));
    return r;
  }
  if(!mapping.missingRequired.isEmpty())
  {
    r.error=QObject::tr("The animation has no bones for: %1.").arg(mapping.missingRequired.join(", "));
    return r;
  }
  error=checkMapping(mapping,source,target);
  if(!error.isEmpty()) { r.error=error; return r; }

  const int ns=source.joints.size();
  const int nt=target.joints.size();

  QVector<int> sourceOf(nt,-1);
  for(const auto& p : mapping.pairs) sourceOf[p.second]=p.first;

  // the target joints must have three rotation channels (or none if not paired)
  QVector<QVector<int>> targetAxes(nt);
  for(int t=0;t<nt;t++)
  {
    if(!rotationAxes(target.joints[t],targetAxes[t]))
    {
      if(sourceOf[t]>=0)
        return Result{std::nullopt,QObject::tr("The target joint %1 does not have three rotation channels.")
                                     .arg(target.joints[t].name),mapping,1.0f};
      targetAxes[t].clear();
    }
    else if(targetAxes[t].isEmpty() && sourceOf[t]>=0 && target.joints[t].kind!=JointKind::EndSite)
      return Result{std::nullopt,QObject::tr("The target joint %1 has no rotation channels.")
                                   .arg(target.joints[t].name),mapping,1.0f};
  }

  // the target joint for each SL chain (its first joint)
  auto targetFor=[&](const QString& chain)
  {
    for(int t=0;t<nt;t++)
      if(target.joints[t].kind!=JointKind::EndSite && slChain(target.joints[t].name)==chain) return t;
    return -1;
  };
  const int tPelvis=targetFor("pelvis");
  const int tHead=targetFor("head");
  const int tThighL=targetFor("thigh.L");
  const int tThighR=targetFor("thigh.R");
  const int tFootL=targetFor("foot.L");
  const int tFootR=targetFor("foot.R");
  for(int t : {tPelvis,tHead,tThighL,tThighR,tFootL,tFootR})
  {
    if(t<0 || sourceOf[t]<0)
    {
      r.error=QObject::tr("The pelvis, head, thighs and feet must be matched.");
      return r;
    }
  }

  // rest poses
  std::vector<QQuaternion> srcRestWorld,tgtRestWorld;
  std::vector<QVector3D> srcRestPos,tgtRestPos;
  forward(source,options.firstFrameAsRest ? 0 : -1,false,srcRestWorld,srcRestPos);
  forward(target,-1,false,tgtRestWorld,tgtRestPos);

  QVector3D srcBasis[3],tgtBasis[3];
  if(!bodyBasis(srcRestPos[sourceOf[tPelvis]],srcRestPos[sourceOf[tHead]],
                srcRestPos[sourceOf[tThighL]],srcRestPos[sourceOf[tThighR]],srcBasis))
  {
    r.error=QObject::tr("The animation's skeleton has no clear up and side direction "
                        "(the head is on the pelvis or the hips are in one place).");
    return r;
  }
  if(!bodyBasis(tgtRestPos[tPelvis],tgtRestPos[tHead],tgtRestPos[tThighL],tgtRestPos[tThighR],tgtBasis))
  {
    r.error=QObject::tr("The target skeleton has no clear up and side direction.");
    return r;
  }
  const QQuaternion A=axisChange(srcBasis,tgtBasis);
  const QQuaternion Ainv=A.conjugated();

  // hip movement is scaled by leg length (hip joint to ankle), which also fixes units
  const float srcLeg=0.5f*((srcRestPos[sourceOf[tThighL]]-srcRestPos[sourceOf[tFootL]]).length()+
                           (srcRestPos[sourceOf[tThighR]]-srcRestPos[sourceOf[tFootR]]).length());
  const float tgtLeg=0.5f*((tgtRestPos[tThighL]-tgtRestPos[tFootL]).length()+
                           (tgtRestPos[tThighR]-tgtRestPos[tFootR]).length());
  if(!std::isfinite(srcLeg) || srcLeg<1e-4f)
  {
    r.error=QObject::tr("The legs of the animation's skeleton have no length.");
    return r;
  }
  if(!std::isfinite(tgtLeg) || tgtLeg<1e-4f)
  {
    r.error=QObject::tr("The legs of the target skeleton have no length.");
    return r;
  }
  r.legScale=tgtLeg/srcLeg;
  if(!std::isfinite(r.legScale) || r.legScale>1.0e4f || r.legScale<1.0e-4f)
  {
    r.error=QObject::tr("The animation's skeleton is far too big or too small.");
    return r;
  }

  // rest pose correction per paired target joint
  QHash<QString,int> targetByName;
  for(int t=0;t<nt;t++)
  {
    const int i=slIndex(target.joints[t].name);
    if(i>=0 && !targetByName.contains(slTable()[i].name)) targetByName.insert(slTable()[i].name,t);
  }
  std::vector<QQuaternion> correction(static_cast<size_t>(nt));
  std::vector<char> hasCorrection(static_cast<size_t>(nt),0);
  for(int t=0;t<nt;t++)
  {
    const int s=sourceOf[t];
    if(s<0) continue;
    const int i=slIndex(target.joints[t].name);
    if(i<0) continue;
    // follow the aim links until a paired joint below this one
    QString next=slTable()[i].aim;
    int guard=0;
    while(!next.isEmpty() && guard++<8)
    {
      const int tn=targetByName.value(next,-1);
      const int sn=tn>=0 ? sourceOf[tn] : -1;
      if(tn>=0 && sn>=0 && isAncestor(target,t,tn) && isAncestor(source,s,sn) && sn!=s)
      {
        const QVector3D tDir=tgtRestPos[tn]-tgtRestPos[t];
        const QVector3D sDir=A.rotatedVector(srcRestPos[sn]-srcRestPos[s]);
        if(tDir.length()>1e-4f && sDir.length()>1e-4f && finite(sDir))
        {
          correction[t]=restCorrection(tDir,sDir,tgtBasis[2],tgtBasis[1]);
          hasCorrection[t]=1;
        }
        break;
      }
      const int ni=slIndex(next);
      next=ni>=0 ? slTable()[ni].aim : QString();
    }
  }
  // bones without a direction of their own (hands, head, toes, last finger
  // segments) keep the correction of the nearest paired bone above them
  for(int t=0;t<nt;t++)
  {
    if(sourceOf[t]<0 || hasCorrection[t]) continue;
    int p=target.joints[t].parent;
    while(p>=0 && !(sourceOf[p]>=0 && hasCorrection[p])) p=target.joints[p].parent;
    if(p>=0) correction[t]=correction[p];
    hasCorrection[t]=1;
  }

  // the source pelvis position in the first frame, and the target start position
  const int sPelvis=sourceOf[tPelvis];
  std::vector<QQuaternion> srcWorld,tgtWorld(static_cast<size_t>(nt));
  std::vector<QVector3D> srcPos;
  forward(source,0,true,srcWorld,srcPos);
  const QVector3D srcPelvis0=srcPos[sPelvis];
  QVector3D targetStart;
  if(target.frames>0)
  {
    for(int c=0;c<target.joints[0].channels.size();c++)
    {
      const float v=target.value(0,target.joints[0].firstValue+c);
      switch(target.joints[0].channels[c])
      {
        case Channel::XPosition: targetStart[0]=v; break;
        case Channel::YPosition: targetStart[1]=v; break;
        case Channel::ZPosition: targetStart[2]=v; break;
        default: break;
      }
    }
  }

  std::vector<QQuaternion> srcRestInv(static_cast<size_t>(ns));
  for(int s=0;s<ns;s++) srcRestInv[s]=srcRestWorld[s].conjugated();

  Animation out;
  out.format=AnimFile::Format::Bvh;
  out.joints=target.joints;
  for(Joint& j : out.joints) j.keys.clear();
  out.frames=source.frames;
  out.frameTime=source.frameTime;
  out.valuesPerFrame=target.valuesPerFrame;
  out.loopOut=source.frames;
  out.values.assign(static_cast<size_t>(out.frames)*static_cast<size_t>(out.valuesPerFrame),0.0f);

  for(int f=0;f<source.frames;f++)
  {
    forward(source,f,true,srcWorld,srcPos);
    float* row=out.values.data()+static_cast<size_t>(f)*static_cast<size_t>(out.valuesPerFrame);
    for(int t=0;t<nt;t++)
    {
      const int p=target.joints[t].parent;
      const int s=sourceOf[t];
      if(s>=0)
      {
        const QQuaternion delta=srcWorld[s]*srcRestInv[s];
        tgtWorld[t]=(A*delta*Ainv*correction[t]).normalized();
      }
      else tgtWorld[t]=p>=0 ? tgtWorld[p] : QQuaternion();

      const Joint& j=target.joints[t];
      if(j.channels.isEmpty()) continue;
      const QQuaternion local=p>=0 ? (tgtWorld[p].conjugated()*tgtWorld[t]).normalized() : tgtWorld[t];
      float angles[3]={0.0f,0.0f,0.0f};
      if(targetAxes[t].size()==3)
      {
        const int axes[3]={targetAxes[t][0],targetAxes[t][1],targetAxes[t][2]};
        eulerFromAxes(local,axes,angles);
      }
      QVector3D move;
      if(t==0) move=targetStart+A.rotatedVector(srcPos[sPelvis]-srcPelvis0)*r.legScale;
      int rot=0;
      for(int c=0;c<j.channels.size();c++)
      {
        float v=0.0f;
        switch(j.channels[c])
        {
          case Channel::XPosition: v=move.x(); break;
          case Channel::YPosition: v=move.y(); break;
          case Channel::ZPosition: v=move.z(); break;
          default: v=(rot<3) ? angles[rot] : 0.0f; rot++; break;
        }
        row[j.firstValue+c]=v;
      }
    }
  }

  error=validate(out,true);
  if(!error.isEmpty())
  {
    r.error=QObject::tr("The retargeted animation is not usable: %1").arg(error);
    return r;
  }
  r.animation=std::move(out);
  return r;
}

}
