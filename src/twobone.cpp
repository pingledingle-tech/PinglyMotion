/*
 * PinglyMotion - the exact two-bone limb solve (see twobone.h)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "twobone.h"

#include "retarget.h"

#include <algorithm>
#include <cmath>

using AnimFile::Animation;
using AnimFile::Channel;

namespace TwoBone
{
namespace
{
  QQuaternion axisTurn(int axis,float degrees)
  {
    const QVector3D v(axis==0 ? 1.0f : 0.0f,axis==1 ? 1.0f : 0.0f,axis==2 ? 1.0f : 0.0f);
    return QQuaternion::fromAxisAndAngle(v,degrees);
  }

  float angleDegrees(const QVector3D& u,const QVector3D& v)
  {
    const double c=QVector3D::dotProduct(u,v);
    const double s=QVector3D::crossProduct(u,v).length();
    return float(std::atan2(s,c)*180.0/PI);
  }
}

bool rotationChannels(const AnimFile::Joint& j,int index[3],int axis[3])
{
  int n=0;
  int seen=0;
  for(int c=0;c<j.channels.size();c++)
  {
    if(!AnimFile::isRotation(j.channels[c])) continue;
    const int a=int(j.channels[c])-int(Channel::XRotation);
    if(n>=3 || (seen & (1<<a))) return false;
    seen|=1<<a;
    index[n]=j.firstValue+c;
    axis[n++]=a;
  }
  return n==3;
}

Limb findLimb(const Animation& anim,const QString& top,const QString& middle,const QString& end)
{
  Limb limb;
  for(int i=0;i<anim.joints.size();i++)
  {
    if(Retarget::slChain(anim.joints[i].name)!=end) continue;
    const int mid=anim.joints[i].parent;
    if(mid<0 || Retarget::slChain(anim.joints[mid].name)!=middle) continue;
    const int upper=anim.joints[mid].parent;
    if(upper<0 || anim.joints[upper].parent<0 || Retarget::slChain(anim.joints[upper].name)!=top) continue;
    int index[3],axis[3];
    if(!rotationChannels(anim.joints[upper],index,axis) || !rotationChannels(anim.joints[mid],index,axis) ||
       !rotationChannels(anim.joints[i],index,axis)) continue;
    limb.top=upper;
    limb.middle=mid;
    limb.end=i;
    return limb;
  }
  return limb;
}

void forward(const Animation& anim,int frame,std::vector<QQuaternion>& world,std::vector<QVector3D>& pos)
{
  const int n=anim.joints.size();
  world.assign(static_cast<size_t>(n),QQuaternion());
  pos.assign(static_cast<size_t>(n),QVector3D());
  for(int i=0;i<n;i++)
  {
    const AnimFile::Joint& j=anim.joints[i];
    QQuaternion r;
    QVector3D t(float(j.offset[0]),float(j.offset[1]),float(j.offset[2]));
    for(int c=0;c<j.channels.size();c++)
    {
      const float v=anim.value(frame,j.firstValue+c);
      switch(j.channels[c])
      {
        case Channel::XPosition: t[0]+=v; break;
        case Channel::YPosition: t[1]+=v; break;
        case Channel::ZPosition: t[2]+=v; break;
        case Channel::XRotation: r=r*axisTurn(0,v); break;
        case Channel::YRotation: r=r*axisTurn(1,v); break;
        case Channel::ZRotation: r=r*axisTurn(2,v); break;
      }
    }
    const size_t s=static_cast<size_t>(i);
    if(j.parent<0)
    {
      world[s]=r.normalized();
      pos[s]=t;
    }
    else
    {
      const size_t p=static_cast<size_t>(j.parent);
      world[s]=(world[p]*r).normalized();
      pos[s]=pos[p]+world[p].rotatedVector(t);
    }
  }
}

void writeTurn(Animation& out,const Animation& anim,int joint,int frame,const QQuaternion& q,const LimitTable& limits)
{
  const AnimFile::Joint& j=anim.joints[joint];
  int index[3],axis[3];
  if(!rotationChannels(j,index,axis)) return;
  float angles[3];
  Retarget::quaternionToEuler(q.normalized(),j.rotationOrder(),angles);
  const auto limit=limits.constFind(j.name);
  float* values=out.values.data()+static_cast<size_t>(frame)*out.valuesPerFrame;
  for(int i=0;i<3;i++)
  {
    const float old=anim.value(frame,index[i]);
    float v=angles[i];
    v+=360.0f*std::round((old-v)/360.0f);
    if(limit!=limits.constEnd())
    {
      // a clip that is already outside its limits may stay there, not go further
      const float lo=std::min(limit->minimum[axis[i]],old);
      const float hi=std::max(limit->maximum[axis[i]],old);
      v=std::clamp(v,lo,hi);
    }
    values[index[i]]=v;
  }
}

void solve(Animation& out,const Animation& anim,const Limb& limb,int frame,const QVector3D& target,
           const QQuaternion& endWorld,const QVector3D& straightAxis,const std::vector<QQuaternion>& world,
           const std::vector<QVector3D>& pos,const LimitTable& limits)
{
  const size_t tp=static_cast<size_t>(limb.top),md=static_cast<size_t>(limb.middle);
  const size_t parent=static_cast<size_t>(anim.joints[limb.top].parent);
  const QVector3D H=pos[tp],K=pos[md],A=pos[static_cast<size_t>(limb.end)];
  const QVector3D toTop=H-K,toEnd=A-K;
  const float a=toTop.length(),b=toEnd.length();
  if(a<1e-6f || b<1e-6f) return;

  // 1. bend the middle joint in its own plane so that top to end has the right length
  const float reach=(target-H).length();
  const float d=std::clamp(reach,std::fabs(a-b)+1e-4f,a+b-1e-4f);
  const double cosine=std::clamp((double(a)*a+double(b)*b-double(d)*d)/(2.0*a*b),-1.0,1.0);
  const float wanted=float(std::acos(cosine)*180.0/PI);
  QVector3D normal=QVector3D::crossProduct(toTop,toEnd);
  if(normal.length()<1e-4f*a*b) normal=straightAxis;
  if(normal.length()<1e-6f) return;
  const QQuaternion bend=QQuaternion::fromAxisAndAngle(normal.normalized(),wanted-angleDegrees(toTop,toEnd));
  const QVector3D bentEnd=K+bend.rotatedVector(toEnd);

  // 2. swing the whole limb about the top joint onto the target
  const QQuaternion swing=QQuaternion::rotationTo(bentEnd-H,target-H);

  const QQuaternion topWorld=(swing*world[tp]).normalized();
  const QQuaternion middleWorld=(swing*bend*world[md]).normalized();
  writeTurn(out,anim,limb.top,frame,world[parent].conjugated()*topWorld,limits);
  writeTurn(out,anim,limb.middle,frame,topWorld.conjugated()*middleWorld,limits);
  writeTurn(out,anim,limb.end,frame,middleWorld.conjugated()*endWorld,limits);
}

float reachable(const Limb& limb,const std::vector<QVector3D>& pos,const QVector3D& toTarget,float weight)
{
  const QVector3D H=pos[static_cast<size_t>(limb.top)];
  const QVector3D K=pos[static_cast<size_t>(limb.middle)];
  const QVector3D A=pos[static_cast<size_t>(limb.end)];
  const double reach=REACH_SHARE*((K-H).length()+(A-K).length());
  const QVector3D d=A-H;
  if((d+toTarget*weight).length()<=reach) return weight;
  const double dd=QVector3D::dotProduct(d,d),de=QVector3D::dotProduct(d,toTarget),ee=QVector3D::dotProduct(toTarget,toTarget);
  if(dd>=reach*reach || ee<1e-12) return 0.0f;
  const double t=(-de+std::sqrt(de*de-ee*(dd-reach*reach)))/ee;
  return float(std::clamp(t,0.0,double(weight)));
}

float smoothstep(float x)
{
  x=std::clamp(x,0.0f,1.0f);
  return x*x*(3.0f-2.0f*x);
}
}
