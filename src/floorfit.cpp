/*
 * PinglyMotion - put the feet on the floor (floor fit), see floorfit.h
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "floorfit.h"

#include "twobone.h"

#include <QObject>
#include <QVector3D>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using AnimFile::Animation;
using AnimFile::Channel;

namespace
{
  // a body point that can rest on the floor, and how far its joint centre is
  // above the floor when it does (inches, Second Life proportions): the soles
  // and toe tips touch it, the ankle stays about 2 inches up on the heel, the
  // knee joint about 2 inches (the contact height of check_animation), the
  // wrist of a flat hand about 1.2, the elbow 1.5, the hip joint of a figure
  // sitting on the floor about 3.5, the chest of a figure lying on its back
  // or front 4 and the head 3.5
  struct Part
  {
    const char* names[2];   // classic name, Bento name
    double clearance;
    const char* group;
  };
  const Part PARTS[]={
    {{"lFoot","mAnkleLeft"},2.0,"ankle"},   {{"rFoot","mAnkleRight"},2.0,"ankle"},
    {{"lShin","mKneeLeft"},2.0,"knee"},     {{"rShin","mKneeRight"},2.0,"knee"},
    {{"lHand","mWristLeft"},1.2,"hand"},    {{"rHand","mWristRight"},1.2,"hand"},
    {{"lForeArm","mElbowLeft"},1.5,"elbow"},{{"rForeArm","mElbowRight"},1.5,"elbow"},
    {{"hip","mPelvis"},3.5,"hip"},
    {{"chest","mChest"},4.0,"chest"},
    {{"head","mHead"},3.5,"head"}};

  int findJoint(const Animation& anim,const char* const names[2])
  {
    for(int n=0;n<2;n++)
      for(int i=0;i<anim.joints.size();i++)
        if(anim.joints[i].kind!=AnimFile::JointKind::EndSite && anim.joints[i].name==QLatin1String(names[n])) return i;
    return -1;
  }

  bool below(const Animation& anim,int joint,int ancestor)
  {
    for(int p=joint;p>=0;p=anim.joints[p].parent)
      if(p==ancestor) return true;
    return false;
  }

  struct Setup
  {
    int rootY=-1;                // value index of the root's Y position
    double floor=0.0;            // the floor of frame 1 (world Y, inches)
    std::vector<int> joints;     // body points
    std::vector<double> clearance;
    std::vector<const char*> group;
    QString error;
  };

  Setup setup(const Animation& anim,int firstFrame)
  {
    Setup s;
    if(anim.format!=AnimFile::Format::Bvh)
    {
      s.error=QObject::tr("Only motion with a pose in every frame (BVH) can be put on the floor.");
      return s;
    }
    if(anim.joints.isEmpty() || anim.frames<1 || anim.valuesPerFrame<=0 ||
       anim.values.size()!=static_cast<size_t>(anim.frames)*static_cast<size_t>(anim.valuesPerFrame))
    {
      s.error=QObject::tr("The animation has no frames.");
      return s;
    }
    for(float v : anim.values)
      if(!std::isfinite(v))
      {
        s.error=QObject::tr("The animation holds a number that is not valid.");
        return s;
      }
    if(firstFrame<1 || firstFrame>=anim.frames)
    {
      s.error=QObject::tr("The animation needs frame 1 and at least one frame after it.");
      return s;
    }
    const AnimFile::Joint& root=anim.joints[0];
    for(int c=0;c<root.channels.size();c++)
      if(root.channels[c]==Channel::YPosition) s.rootY=root.firstValue+c;
    if(s.rootY<0)
    {
      s.error=QObject::tr("The hip has no height channel.");
      return s;
    }

    // the floor of frame 1: the hip of frame 1, the left leg straight down to
    // the ankle (as check_animation), then down to the lowest point of the
    // foot in its rest pose (the sole and the toe tips)
    static const char* const thighNames[2]={"lThigh","mHipLeft"};
    static const char* const shinNames[2]={"lShin","mKneeLeft"};
    static const char* const footNames[2]={"lFoot","mAnkleLeft"};
    const int thigh=findJoint(anim,thighNames),shin=findJoint(anim,shinNames),foot=findJoint(anim,footNames);
    if(thigh<0 || shin<0 || foot<0 || anim.joints[shin].parent!=thigh || anim.joints[foot].parent!=shin)
    {
      s.error=QObject::tr("The legs (thigh, shin and foot by their Second Life names) were not found.");
      return s;
    }
    const double legDrop=-(anim.joints[thigh].offset[1]+anim.joints[shin].offset[1]+anim.joints[foot].offset[1]);
    // rest offsets of the joints below the foot, from the ankle
    std::vector<double> restY(static_cast<size_t>(anim.joints.size()),0.0);
    double sole=0.0;
    for(int i=foot+1;i<anim.joints.size();i++)
    {
      if(!below(anim,i,foot)) continue;
      restY[i]=restY[anim.joints[i].parent]+anim.joints[i].offset[1];
      sole=std::min(sole,restY[i]);
    }
    s.floor=anim.value(0,s.rootY)-legDrop+sole;

    // the body points: the parts above, and every joint and tip below the feet (on the floor at 0)
    for(const Part& part : PARTS)
    {
      const int j=findJoint(anim,part.names);
      if(j<0) continue;
      s.joints.push_back(j);
      s.clearance.push_back(part.clearance);
      s.group.push_back(part.group);
    }
    static const char* const rightFoot[2]={"rFoot","mAnkleRight"};
    for(int f : {foot,findJoint(anim,rightFoot)})
    {
      if(f<0) continue;
      for(int i=f+1;i<anim.joints.size();i++)
        if(below(anim,i,f))
        {
          s.joints.push_back(i);
          s.clearance.push_back(0.0);
          s.group.push_back("feet");
        }
    }
    return s;
  }
}

namespace FloorFit
{

Measure measure(const Animation& anim,int firstFrame)
{
  Measure m;
  const Setup s=setup(anim,firstFrame);
  if(!s.error.isEmpty())
  {
    m.error=s.error;
    return m;
  }
  // the lowest point of each played frame, above the floor
  std::vector<double> low;
  std::vector<const char*> part;
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  for(int f=firstFrame;f<anim.frames;f++)
  {
    TwoBone::forward(anim,f,world,pos);
    double lowest=std::numeric_limits<double>::max();
    const char* which="";
    for(size_t i=0;i<s.joints.size();i++)
    {
      const double h=double(pos[static_cast<size_t>(s.joints[i])].y())-s.clearance[i]-s.floor;
      if(h<lowest) { lowest=h; which=s.group[i]; }
    }
    low.push_back(lowest);
    part.push_back(which);
  }
  // the floor is the deepest dip that lasts MIN_DIP_FRAMES frames: the
  // highest of the lowest points over each such run of frames
  const int n=int(low.size());
  const int run=std::min(MIN_DIP_FRAMES,n);
  double best=std::numeric_limits<double>::max();
  int bestFrame=0;
  for(int i=0;i+run<=n;i++)
  {
    double top=low[i];
    int at=i;
    for(int k=1;k<run;k++)
      if(low[i+k]>top) { top=low[i+k]; at=i+k; }
    if(top<best) { best=top; bestFrame=at; }
  }
  m.gap=best;
  m.lowestFrame=firstFrame+bestFrame;
  m.lowestPart=QString::fromLatin1(part[bestFrame]);
  return m;
}

MotionCleanup::Result fit(const Animation& anim,int firstFrame,double* shift)
{
  MotionCleanup::Result r;
  const Measure m=measure(anim,firstFrame);
  if(!m.ok())
  {
    r.error=m.error;
    return r;
  }
  const Setup s=setup(anim,firstFrame);
  Animation out=anim;
  const float delta=float(-m.gap);
  for(int f=firstFrame;f<out.frames;f++)
    out.values[static_cast<size_t>(f)*static_cast<size_t>(out.valuesPerFrame)+static_cast<size_t>(s.rootY)]+=delta;
  if(shift) *shift=-m.gap;
  r.animation=std::move(out);
  return r;
}

}
