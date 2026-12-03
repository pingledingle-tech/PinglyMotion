/*
 * PinglyMotion - a pose taken back from the Aurora viewer (WP-13)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "aurorapose.h"

#include "animation.h"
#include "animexport.h"
#include "animfile.h"
#include "bvhnode.h"

#include <QCoreApplication>
#include <QHash>

#include <cmath>

namespace
{
  // the turn of one joint in one frame: channels in file order, each new axis
  // multiplied on the right (as the 3D view and BVH::bvhPoseNodeQuaternions)
  QQuaternion turnOf(const AnimFile::Animation& model,int joint,int frame)
  {
    const AnimFile::Joint& j=model.joints[joint];
    QQuaternion q;
    for(int k=0;k<j.channels.size();k++)
    {
      const float angle=model.value(frame,j.firstValue+k);
      switch(j.channels[k])
      {
        case AnimFile::Channel::XRotation: q=q*QQuaternion::fromAxisAndAngle(1,0,0,angle); break;
        case AnimFile::Channel::YRotation: q=q*QQuaternion::fromAxisAndAngle(0,1,0,angle); break;
        case AnimFile::Channel::ZRotation: q=q*QQuaternion::fromAxisAndAngle(0,0,1,angle); break;
        default: break;
      }
    }
    return q.normalized();
  }

  QQuaternion turnOf(BVHNode* node,int frame)
  {
    const QVector3D r=node->frameData(frame).rotation();
    QQuaternion q;
    for(int i=0;i<node->numChannels;i++)
    {
      const BVHChannelType type=node->channelType[i];
      if(type==BVH_XROT) q=q*QQuaternion::fromAxisAndAngle(1,0,0,r.x());
      else if(type==BVH_YROT) q=q*QQuaternion::fromAxisAndAngle(0,1,0,r.y());
      else if(type==BVH_ZROT) q=q*QQuaternion::fromAxisAndAngle(0,0,1,r.z());
    }
    return q.normalized();
  }

  // the same turn when the dot product says so (q and -q are one turn)
  bool sameTurn(const QQuaternion& a,const QQuaternion& b)
  {
    return std::fabs(QQuaternion::dotProduct(a,b))>0.99999f;
  }

  void collect(BVHNode* node,QHash<QString,BVHNode*>& bySlName)
  {
    if(!node) return;
    if(node->type!=BVH_END && node->numChannels>0) bySlName.insert(AnimExport::slJointName(node->name()),node);
    for(int i=0;i<node->numChildren();i++) collect(node->child(i),bySlName);
  }
}

namespace AuroraPose
{
  Pose fromBvh(const QByteArray& bvh)
  {
    Pose pose;
    const AnimFile::Result read=AnimFile::parseBvh(bvh);
    if(!read.ok())
    {
      pose.error=QCoreApplication::translate("AuroraPose","Aurora sent a pose PinglyMotion cannot read.");
      return pose;
    }
    const AnimFile::Animation& model=*read.animation;
    // a neutral frame and the pose: Aurora's Poser export has three frames
    if(model.frames<2)
    {
      pose.error=QCoreApplication::translate("AuroraPose","Aurora sent a pose PinglyMotion cannot read.");
      return pose;
    }
    for(int j=0;j<model.joints.size();j++)
    {
      if(model.joints[j].kind==AnimFile::JointKind::EndSite) continue;
      const QQuaternion turn=turnOf(model,j,0).conjugated()*turnOf(model,j,1);
      pose.joints.append({AnimExport::slJointName(model.joints[j].name),turn.normalized()});
    }
    // the hip's move: the root's position channels, frame 1 against frame 0
    const QVector3D moved=model.position(0,1)-model.position(0,0);
    for(const AnimFile::Channel c : model.joints[0].channels)
      if(c==AnimFile::Channel::XPosition || c==AnimFile::Channel::YPosition || c==AnimFile::Channel::ZPosition)
        pose.hasHipOffset=true;
    pose.hipOffset=moved;
    return pose;
  }

  QVector3D eulerFor(const QQuaternion& q,Rotation::Order order)
  {
    int axes[3];
    if(!Rotation::axesOf(order,axes)) return QVector3D();
    double angles[3];
    Rotation::eulerFromAxes(q,axes,angles);
    double xyz[3]={0.0,0.0,0.0};
    for(int i=0;i<3;i++) xyz[axes[i]]=angles[i];
    return QVector3D(float(xyz[0]),float(xyz[1]),float(xyz[2]));
  }

  Outcome apply(Animation* anim,const Pose& pose)
  {
    Outcome outcome;
    if(!anim || !pose.ok()) return outcome;
    const int frame=anim->getFrame();
    QHash<QString,BVHNode*> bySlName;
    collect(anim->getMotion(),bySlName);
    for(const Joint& joint : pose.joints)
    {
      BVHNode* node=bySlName.value(joint.slName,nullptr);
      if(!node)
      {
        outcome.unknown++;
        continue;
      }
      if(sameTurn(turnOf(node,frame),joint.rotation)) continue;
      const QVector3D rotation=eulerFor(joint.rotation,node->channelOrder);
      if(node->isKeyframe(frame)) node->setKeyframeRotation(frame,rotation);
      else node->addKeyframe(frame,node->frameData(frame).position(),rotation);
      emit anim->redrawTrack(anim->getPartIndex(node));
      outcome.changed++;
    }
    // the hip moved in Aurora: the Avatar Position follows, measured from frame 0
    BVHNode* position=anim->getNode(0);
    if(pose.hasHipOffset && position)
    {
      const QVector3D target=position->frameData(0).position()+pose.hipOffset;
      if((position->frameData(frame).position()-target).length()>0.001f)
      {
        if(position->isKeyframe(frame)) position->setKeyframePosition(frame,target);
        else position->addKeyframe(frame,target,position->frameData(frame).rotation());
        emit anim->redrawTrack(0);
        outcome.changed++;
      }
    }
    if(outcome.changed>0)
    {
      anim->setDirty(true);
      emit anim->frameChanged();
    }
    return outcome;
  }

  QString message(const Outcome& outcome)
  {
    if(outcome.changed==0)
      return QCoreApplication::translate("AuroraPose","The pose from Aurora is the same as this frame. Nothing changed.");
    return QCoreApplication::translate("AuroraPose","The pose from Aurora is on this frame: %n joint(s) changed. Undo takes it back.",nullptr,outcome.changed);
  }
}
