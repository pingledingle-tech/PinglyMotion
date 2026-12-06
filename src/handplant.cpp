/*
 * PinglyMotion - hands on the floor for a crawl (plant hands)
 *
 * See handplant.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "handplant.h"

#include "retarget.h"

#include <QObject>
#include <QQuaternion>
#include <QVector3D>

#include <algorithm>
#include <cmath>
#include <vector>

using AnimFile::Animation;

namespace HandPlant
{
namespace
{
  constexpr int MAX_PASSES=8;
  constexpr float REACHED=1e-3f;
  constexpr float MISS=0.5f;                // inches: a hand this far from its spot after the limits is solved again
  constexpr double ARM_SHARE=0.99;          // the back bends until the arm needs no more than this share of its length
  // shares of the bend: the hip (with the thighs turned back, so the legs stay
  // as they were), the abdomen and the chest; a low pivot lowers the
  // shoulders most
  constexpr double HIP_SHARE=0.5;
  constexpr double ABDOMEN_SHARE=0.35;
  constexpr double CHEST_SHARE=0.15;
  constexpr double NECK_SHARE=1.0;          // the neck turns back by this share so the head looks ahead
  constexpr double AHEAD_OK=1.0;            // inches a resting hand may be ahead of its shoulder
  constexpr double BEND_STEP=1.0;           // degrees, the search step of the bend
  // a low hand of a crawl made by a text-to-motion tool slides on its own
  // (about 9 inches a second measured); a hand that is low and slower than
  // this counts as resting and is pinned, so the slide goes away
  constexpr double REST_SPEED_MAX=30.0;

  struct Rest
  {
    int first=0,last=0;                     // played-frame indices (0 = firstFrame)
    QVector3D pin;
  };

  struct Setup
  {
    QString error;
    int abdomen=-1,chest=-1,neck=-1;
    int thigh[2]={-1,-1};
    TwoBone::Limb arm[2];
    double floor=0.0;                       // world Y of the floor (inches)
    double standing=0.0;                    // hip height above the floor when standing
    int frames=0;                           // played frames
    std::vector<float> weight;              // on all fours, 0 to 1, per played frame
    std::vector<QVector3D> wrist[2];        // source wrist per played frame
    std::vector<QQuaternion> handWorld[2];
    std::vector<QVector3D> heading;         // horizontal forward of the hip
    double ground[2]={0.0,0.0};             // the low point of each hand's path (world Y)
    double ahead[2]={0.0,0.0};              // how far each hand is ahead of its shoulder (median, inches)
    bool used[2]={false,false};
    std::vector<Rest> rests[2];
  };

  int findJoint(const Animation& anim,const char* classic,const char* bento)
  {
    for(const char* name : {classic,bento})
      for(int i=0;i<anim.joints.size();i++)
        if(anim.joints[i].kind!=AnimFile::JointKind::EndSite && anim.joints[i].name==QLatin1String(name)) return i;
    return -1;
  }

  double percentile(std::vector<double> v,double share)
  {
    if(v.empty()) return 0.0;
    const size_t k=std::min(v.size()-1,static_cast<size_t>(share*double(v.size()-1)+0.5));
    std::nth_element(v.begin(),v.begin()+static_cast<std::ptrdiff_t>(k),v.end());
    return v[k];
  }

  // horizontal speed of a path at one index (inches a second)
  double speedAt(const std::vector<QVector3D>& p,int i,double frameTime)
  {
    const int n=int(p.size());
    const int i0=std::max(i-1,0),i1=std::min(i+1,n-1);
    if(i1<=i0 || frameTime<=0.0) return 0.0;
    QVector3D d=p[static_cast<size_t>(i1)]-p[static_cast<size_t>(i0)];
    d.setY(0.0f);
    return double(d.length())/((i1-i0)*frameTime);
  }

  Setup analyse(const Animation& anim,int firstFrame)
  {
    Setup s;
    if(anim.format!=AnimFile::Format::Bvh)
    {
      s.error=QObject::tr("Only motion with a pose in every frame (BVH) can have its hands put on the floor.");
      return s;
    }
    const QString invalid=Retarget::validate(anim,true);
    if(!invalid.isEmpty()) { s.error=invalid; return s; }
    if(firstFrame<0 || firstFrame>=anim.frames)
    {
      s.error=QObject::tr("The first frame is not part of the animation.");
      return s;
    }
    s.abdomen=findJoint(anim,"abdomen","mTorso");
    s.chest=findJoint(anim,"chest","mChest");
    s.neck=findJoint(anim,"neck","mNeck");
    s.arm[0]=TwoBone::findLimb(anim,"upperarm.L","lowerarm.L","hand.L");
    s.arm[1]=TwoBone::findLimb(anim,"upperarm.R","lowerarm.R","hand.R");
    const int thigh=findJoint(anim,"lThigh","mHipLeft"),shin=findJoint(anim,"lShin","mKneeLeft"),foot=findJoint(anim,"lFoot","mAnkleLeft");
    s.thigh[0]=thigh;
    s.thigh[1]=findJoint(anim,"rThigh","mHipRight");
    const int shinL=shin,shinR=findJoint(anim,"rShin","mKneeRight");
    if(s.abdomen<0 || s.chest<0 || s.neck<0 || !s.arm[0].found() || !s.arm[1].found() || thigh<0 || shin<0 || foot<0 ||
       anim.joints[shin].parent!=thigh || anim.joints[foot].parent!=shin ||
       s.thigh[1]<0 || shinR<0 || anim.joints[thigh].parent!=0 || anim.joints[s.thigh[1]].parent!=0)
    {
      s.error=QObject::tr("The back, the arms or the legs (by their Second Life names) were not found.");
      return s;
    }

    // the floor as src/floorfit.cpp has it: the hip of frame 0 with the left
    // leg straight down to the lowest point of the foot in its rest pose
    std::vector<QQuaternion> world;
    std::vector<QVector3D> pos;
    TwoBone::forward(anim,0,world,pos);
    double sole=0.0;
    std::vector<double> restY(static_cast<size_t>(anim.joints.size()),0.0);
    for(int i=foot+1;i<anim.joints.size();i++)
    {
      int p=i;
      while(p>=0 && p!=foot) p=anim.joints[p].parent;
      if(p!=foot) continue;
      restY[static_cast<size_t>(i)]=restY[static_cast<size_t>(anim.joints[i].parent)]+anim.joints[i].offset[1];
      sole=std::min(sole,restY[static_cast<size_t>(i)]);
    }
    const double legDrop=-(anim.joints[thigh].offset[1]+anim.joints[shin].offset[1]+anim.joints[foot].offset[1]);
    s.floor=double(pos[0].y())-legDrop+sole;
    s.standing=legDrop-sole;
    if(!(s.standing>1.0))
    {
      s.error=QObject::tr("The legs are too short to measure.");
      return s;
    }

    s.frames=anim.frames-firstFrame;
    std::vector<float> raw(static_cast<size_t>(s.frames),0.0f);
    for(int k=0;k<2;k++) { s.wrist[k].resize(static_cast<size_t>(s.frames)); s.handWorld[k].resize(static_cast<size_t>(s.frames)); }
    s.heading.resize(static_cast<size_t>(s.frames));
    std::vector<double> aheadOf[2];
    for(int i=0;i<s.frames;i++)
    {
      TwoBone::forward(anim,firstFrame+i,world,pos);
      const QVector3D back=pos[static_cast<size_t>(s.neck)]-pos[0];
      const double lean=back.length()>1e-4f ? std::acos(std::clamp(double(back.y())/back.length(),-1.0,1.0))*180.0/TwoBone::PI : 0.0;
      const double hipShare=(double(pos[0].y())-s.floor)/s.standing;
      const float wLean=TwoBone::smoothstep(float((lean-(ALL_FOURS_LEAN-10.0))/20.0));
      // not lying or sitting on the floor either
      const float wHip=TwoBone::smoothstep(float((ALL_FOURS_HIP+0.05-hipShare)/0.10))*
                       TwoBone::smoothstep(float((hipShare-(LOWEST_HIP-0.05))/0.10));
      // a knee on the floor (its joint KNEE_HEIGHT up at most)
      const double knee=std::min(double(pos[static_cast<size_t>(shinL)].y()),double(pos[static_cast<size_t>(shinR)].y()))-s.floor;
      const float wKnee=TwoBone::smoothstep(float((KNEE_HEIGHT+2.0-knee)/2.0));
      // both arms reach down, not working in front of the chest
      double drop=1e9;
      for(int k=0;k<2;k++)
        drop=std::min(drop,double(pos[static_cast<size_t>(s.arm[k].top)].y()-pos[static_cast<size_t>(s.arm[k].end)].y()));
      const float wArms=TwoBone::smoothstep(float((drop-(ARMS_DOWN-2.0))/4.0));
      raw[static_cast<size_t>(i)]=wLean*wHip*wKnee*wArms;
      QVector3D h=world[0].rotatedVector(QVector3D(0.0f,0.0f,1.0f));
      h.setY(0.0f);
      s.heading[static_cast<size_t>(i)]=h.length()>1e-4f ? h.normalized() : QVector3D(0.0f,0.0f,1.0f);
      for(int k=0;k<2;k++)
      {
        s.wrist[k][static_cast<size_t>(i)]=pos[static_cast<size_t>(s.arm[k].end)];
        s.handWorld[k][static_cast<size_t>(i)]=world[static_cast<size_t>(s.arm[k].end)];
        aheadOf[k].push_back(double(QVector3D::dotProduct(pos[static_cast<size_t>(s.arm[k].end)]-pos[static_cast<size_t>(s.arm[k].top)],
                                                          s.heading[static_cast<size_t>(i)])));
      }
    }
    // a soft edge in time
    s.weight.assign(static_cast<size_t>(s.frames),0.0f);
    for(int i=0;i<s.frames;i++)
    {
      float sum=0.0f;
      int n=0;
      for(int d=-BLEND_FRAMES;d<=BLEND_FRAMES;d++)
      {
        const int j=std::clamp(i+d,0,s.frames-1);
        sum+=raw[static_cast<size_t>(j)];
        n++;
      }
      s.weight[static_cast<size_t>(i)]=sum/float(n);
    }

    for(int k=0;k<2;k++)
    {
      std::vector<double> low,ahead;
      for(int i=0;i<s.frames;i++)
        if(s.weight[static_cast<size_t>(i)]>0.5f)
        {
          low.push_back(s.wrist[k][static_cast<size_t>(i)].y());
          ahead.push_back(aheadOf[k][static_cast<size_t>(i)]);
        }
      if(low.empty()) continue;
      s.used[k]=true;
      s.ground[k]=percentile(low,0.10);
      s.ahead[k]=percentile(ahead,0.5);
      // where the hand rests: low on its own path, slow, on all fours
      std::vector<char> down(static_cast<size_t>(s.frames),0);
      for(int i=0;i<s.frames;i++)
        down[static_cast<size_t>(i)]=s.weight[static_cast<size_t>(i)]>0.5f &&
                                     double(s.wrist[k][static_cast<size_t>(i)].y())-s.ground[k]<REST_HEIGHT &&
                                     speedAt(s.wrist[k],i,anim.frameTime)<REST_SPEED_MAX;
      for(int i=0;i<s.frames;)
      {
        if(!down[static_cast<size_t>(i)]) { i++; continue; }
        int e=i;
        while(e+1<s.frames && down[static_cast<size_t>(e+1)]) e++;
        if(e-i+1>=MIN_REST_FRAMES)
        {
          Rest r;
          r.first=i;
          r.last=e;
          QVector3D sum;
          for(int j=i;j<=e;j++) sum+=s.wrist[k][static_cast<size_t>(j)];
          r.pin=sum/float(e-i+1);
          s.rests[k].push_back(r);
        }
        i=e+1;
      }
    }
    return s;
  }

  // the weight of a rest in a played frame (1 inside, easing out over the blend)
  int restFor(const std::vector<Rest>& rests,int i,float& weight)
  {
    weight=0.0f;
    int best=-1;
    for(size_t c=0;c<rests.size();c++)
    {
      const Rest& r=rests[c];
      int d=0;
      if(i<r.first) d=r.first-i;
      else if(i>r.last) d=i-r.last;
      if(d>BLEND_FRAMES) continue;
      const float w=d==0 ? 1.0f : TwoBone::smoothstep(1.0f-float(d)/float(BLEND_FRAMES+1));
      if(w>weight) { weight=w; best=int(c); }
    }
    return best;
  }

  // palm down, fingers along the heading (the rest pose has the palms down,
  // the left fingers along +X and the right along -X)
  QQuaternion flatHand(int side,const QVector3D& h)
  {
    const double angle=side==0 ? std::atan2(-double(h.z()),double(h.x())) : std::atan2(double(h.z()),-double(h.x()));
    return QQuaternion::fromAxisAndAngle(QVector3D(0.0f,1.0f,0.0f),float(angle*180.0/TwoBone::PI));
  }

  // the line from the right hip joint of the legs to the left one, pointing the same way as side
  QVector3D thighAxis(const std::vector<QVector3D>& pos,const Setup& s,const QVector3D& side)
  {
    QVector3D a=pos[static_cast<size_t>(s.thigh[0])]-pos[static_cast<size_t>(s.thigh[1])];
    if(a.length()<1e-4f) return side;
    a.normalize();
    return QVector3D::dotProduct(a,side)<0.0f ? -a : a;
  }

  QVector3D turnAbout(const QVector3D& p,const QVector3D& pivot,const QQuaternion& q)
  {
    return pivot+q.rotatedVector(p-pivot);
  }
}

Measure measure(const Animation& anim,int firstFrame)
{
  Measure m;
  const Setup s=analyse(anim,firstFrame);
  if(!s.error.isEmpty()) { m.error=s.error; return m; }
  m.frames=s.frames;
  std::vector<double> gaps,slides;
  for(int i=0;i<s.frames;i++)
  {
    if(s.weight[static_cast<size_t>(i)]<=0.5f) continue;
    m.allFoursFrames++;
    for(int k=0;k<2;k++)
    {
      const double gap=double(s.wrist[k][static_cast<size_t>(i)].y())-s.floor-WRIST_CLEARANCE;
      gaps.push_back(gap);
      if(double(s.wrist[k][static_cast<size_t>(i)].y())-s.ground[k]<REST_HEIGHT)
        slides.push_back(speedAt(s.wrist[k],i,anim.frameTime));
    }
  }
  m.handGap=percentile(gaps,0.5);
  m.handSlide=percentile(slides,0.5);
  return m;
}

MotionCleanup::Result plant(const Animation& anim,const Options& o,double* bendOut)
{
  MotionCleanup::Result r;
  if(bendOut) *bendOut=0.0;
  const Setup s=analyse(anim,o.firstFrame);
  if(!s.error.isEmpty()) { r.error=s.error; return r; }
  Animation out=anim;
  if(!s.used[0] && !s.used[1]) { r.animation=std::move(out); return r; }

  const QVector3D up(0.0f,1.0f,0.0f);
  const double rest=s.floor+WRIST_CLEARANCE;
  std::vector<QVector3D> target[2];
  std::vector<QQuaternion> endWorld[2];
  std::vector<double> bend(static_cast<size_t>(s.frames),0.0);
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;

  // 1. where each hand goes and how it turns
  for(int k=0;k<2;k++)
  {
    target[k].resize(static_cast<size_t>(s.frames));
    endWorld[k].resize(static_cast<size_t>(s.frames));
    const float drop=s.used[k] ? float(s.ground[k]-rest) : 0.0f;
    // hands far ahead of the shoulders need a deep bow to reach the floor;
    // the path moves back until it is at most AHEAD_OK ahead
    const float back=s.used[k] ? float(std::max(0.0,s.ahead[k]-AHEAD_OK)) : 0.0f;
    std::vector<QVector3D> shift(static_cast<size_t>(s.frames));
    for(int i=0;i<s.frames;i++)
      shift[static_cast<size_t>(i)]=-s.heading[static_cast<size_t>(i)]*(back*s.weight[static_cast<size_t>(i)])-up*(drop*s.weight[static_cast<size_t>(i)]);
    for(int i=0;i<s.frames;i++)
    {
      const float w=s.weight[static_cast<size_t>(i)];
      const QVector3D src=s.wrist[k][static_cast<size_t>(i)];
      QVector3D t=src+shift[static_cast<size_t>(i)];
      QQuaternion turn=s.handWorld[k][static_cast<size_t>(i)];
      float pw=0.0f;
      const int c=s.used[k] ? restFor(s.rests[k],i,pw) : -1;
      if(c>=0)
      {
        pw*=w;
        const Rest& rr=s.rests[k][static_cast<size_t>(c)];
        QVector3D moved;
        for(int j=rr.first;j<=rr.last;j++) moved+=shift[static_cast<size_t>(j)];
        const QVector3D pin=rr.pin+moved/float(rr.last-rr.first+1);
        t.setX(t.x()+(pin.x()-t.x())*pw);
        t.setZ(t.z()+(pin.z()-t.z())*pw);
        t.setY(t.y()+(float(rest)-t.y())*pw);
      }
      // on all fours the hand is laid flat, also while it steps, so the
      // fingers never dig into the floor
      if(s.used[k] && w>0.0f) turn=QQuaternion::slerp(turn,flatHand(k,s.heading[static_cast<size_t>(i)]),w);
      if(w>0.0f && t.y()<float(rest)) t.setY(t.y()+(float(rest)-t.y())*w);
      target[k][static_cast<size_t>(i)]=t;
      endWorld[k][static_cast<size_t>(i)]=turn.normalized();
    }
  }

  // 2. how far the back bends forward in each frame so the arms reach
  for(int i=0;i<s.frames;i++)
  {
    if(s.weight[static_cast<size_t>(i)]<=0.0f) continue;
    TwoBone::forward(anim,o.firstFrame+i,world,pos);
    const QVector3D side=QVector3D::crossProduct(up,s.heading[static_cast<size_t>(i)]).normalized();
    const QVector3D H=pos[0],A=pos[static_cast<size_t>(s.abdomen)],C=pos[static_cast<size_t>(s.chest)];
    const QVector3D hipAxis=thighAxis(pos,s,side);
    QVector3D shoulder[2];
    double reach[2];
    for(int k=0;k<2;k++)
    {
      const TwoBone::Limb& l=s.arm[k];
      shoulder[k]=pos[static_cast<size_t>(l.top)];
      reach[k]=ARM_SHARE*double((pos[static_cast<size_t>(l.middle)]-pos[static_cast<size_t>(l.top)]).length()+
                                (pos[static_cast<size_t>(l.end)]-pos[static_cast<size_t>(l.middle)]).length());
    }
    // a turn about the side axis that lowers the shoulders in front of the hip
    auto excess=[&](double degrees)
    {
      const QQuaternion qh=QQuaternion::fromAxisAndAngle(hipAxis,float(degrees*HIP_SHARE));
      const QQuaternion qa=QQuaternion::fromAxisAndAngle(side,float(degrees*ABDOMEN_SHARE));
      const QQuaternion qc=QQuaternion::fromAxisAndAngle(side,float(degrees*CHEST_SHARE));
      const QVector3D a2=turnAbout(A,H,qh);
      const QVector3D c2=turnAbout(turnAbout(C,H,qh),a2,qa);
      double worst=-1e9;
      for(int k=0;k<2;k++)
      {
        if(!s.used[k]) continue;
        const QVector3D sh=turnAbout(turnAbout(turnAbout(shoulder[k],H,qh),a2,qa),c2,qc);
        worst=std::max(worst,double((target[k][static_cast<size_t>(i)]-sh).length())-reach[k]);
      }
      return worst;
    };
    if(excess(0.0)<=0.0) continue;
    const double sign=excess(BEND_STEP)<excess(-BEND_STEP) ? 1.0 : -1.0;
    double best=0.0,bestExcess=excess(0.0);
    for(double a=BEND_STEP;a<=MAX_BEND+1e-9;a+=BEND_STEP)
    {
      const double e=excess(sign*a);
      if(e<bestExcess) { bestExcess=e; best=sign*a; }
      if(e<=0.0) break;
    }
    bend[static_cast<size_t>(i)]=best;
  }
  // smooth in time: hold the largest bend nearby, then even it out
  {
    std::vector<double> held(bend.size(),0.0);
    for(int i=0;i<s.frames;i++)
      for(int d=-2;d<=2;d++)
      {
        const double b=bend[static_cast<size_t>(std::clamp(i+d,0,s.frames-1))];
        if(std::fabs(b)>std::fabs(held[static_cast<size_t>(i)])) held[static_cast<size_t>(i)]=b;
      }
    for(int i=0;i<s.frames;i++)
    {
      double sum=0.0;
      int n=0;
      for(int d=-3;d<=3;d++,n++) sum+=held[static_cast<size_t>(std::clamp(i+d,0,s.frames-1))];
      bend[static_cast<size_t>(i)]=sum/n;
      if(bendOut) *bendOut=std::max(*bendOut,std::fabs(bend[static_cast<size_t>(i)]));
    }
  }

  // 3. bend the back, then reach with the arms
  for(int i=0;i<s.frames;i++)
  {
    const int f=o.firstFrame+i;
    if(s.weight[static_cast<size_t>(i)]<=0.0f) continue;
    const double b=bend[static_cast<size_t>(i)];
    if(std::fabs(b)>1e-6)
    {
      const QVector3D side=QVector3D::crossProduct(up,s.heading[static_cast<size_t>(i)]).normalized();
      // the hip turns forward; the thighs keep their turn in the world
      TwoBone::forward(out,f,world,pos);
      const QQuaternion thighWorld[2]={world[static_cast<size_t>(s.thigh[0])],world[static_cast<size_t>(s.thigh[1])]};
      // about the line through both hip joints of the legs, so they stay put
      const QQuaternion hipWorld=QQuaternion::fromAxisAndAngle(thighAxis(pos,s,side),float(b*HIP_SHARE))*world[0];
      const QVector3D thighsBefore=(pos[static_cast<size_t>(s.thigh[0])]+pos[static_cast<size_t>(s.thigh[1])])*0.5f;
      TwoBone::writeTurn(out,anim,0,f,hipWorld,o.limits);
      TwoBone::forward(out,f,world,pos);
      // the hip moves so the hip joints of the legs stay where they were:
      // with the thighs' own turns kept, the knees and feet do not move at all
      const QVector3D move=thighsBefore-(pos[static_cast<size_t>(s.thigh[0])]+pos[static_cast<size_t>(s.thigh[1])])*0.5f;
      for(int c=0;c<anim.joints[0].channels.size();c++)
      {
        const AnimFile::Channel ch=anim.joints[0].channels[c];
        const int axis=ch==AnimFile::Channel::XPosition ? 0 : ch==AnimFile::Channel::YPosition ? 1 : ch==AnimFile::Channel::ZPosition ? 2 : -1;
        if(axis>=0) out.values[static_cast<size_t>(f)*out.valuesPerFrame+anim.joints[0].firstValue+c]+=move[axis];
      }
      TwoBone::forward(out,f,world,pos);
      for(int k=0;k<2;k++)
        TwoBone::writeTurn(out,anim,s.thigh[k],f,world[0].conjugated()*thighWorld[k],TwoBone::LimitTable());  // the clip's own leg, exactly
      const struct { int joint; double share; } turns[]={{s.abdomen,ABDOMEN_SHARE},{s.chest,CHEST_SHARE},{s.neck,-NECK_SHARE}};
      for(const auto& t : turns)
      {
        TwoBone::forward(out,f,world,pos);
        const int p=anim.joints[t.joint].parent;
        const QQuaternion turned=QQuaternion::fromAxisAndAngle(side,float(b*t.share))*world[static_cast<size_t>(t.joint)];
        // the neck turns back to the clip's own turn in the world: no limits, or the head would droop
        TwoBone::writeTurn(out,anim,t.joint,f,world[static_cast<size_t>(p)].conjugated()*turned,
                           t.joint==s.neck ? TwoBone::LimitTable() : o.limits);
      }
    }
    TwoBone::forward(out,f,world,pos);
    QVector3D goal[2];
    bool on[2]={false,false};
    for(int k=0;k<2;k++)
    {
      if(!s.used[k]) continue;
      // a spot the arm cannot reach even with the back bent: the nearest
      // point it can reach on the line from the shoulder to the spot
      const TwoBone::Limb& l=s.arm[k];
      const QVector3D shoulder=pos[static_cast<size_t>(l.top)];
      const float reach=float(TwoBone::REACH_SHARE)*((pos[static_cast<size_t>(l.middle)]-shoulder).length()+
                                                      (pos[static_cast<size_t>(l.end)]-pos[static_cast<size_t>(l.middle)]).length());
      QVector3D to=target[k][static_cast<size_t>(i)]-shoulder;
      if(to.length()>reach) to=to.normalized()*reach;
      goal[k]=shoulder+to;
      on[k]=true;
    }
    // the limits of the joint table are for posing by hand: an arm whose
    // angles land on a limit in a turned body (a hip pitched far forward)
    // can miss its spot by inches, so such a frame is solved once more
    // without them; Second Life itself has no joint limits
    const TwoBone::LimitTable none;
    for(int round=0;round<2;round++)
    {
      const TwoBone::LimitTable& limits=round==0 ? o.limits : none;
      for(int pass=0;pass<MAX_PASSES;pass++)
      {
        if(pass>0 || round>0) TwoBone::forward(out,f,world,pos);
        bool reached=true;
        for(int k=0;k<2;k++)
        {
          if(!on[k]) continue;
          if((pos[static_cast<size_t>(s.arm[k].end)]-goal[k]).length()<=REACHED) continue;
          reached=false;
          // a straight arm bends the forearm forward: about the elbow's Y axis,
          // plus on the left, minus on the right (as src/figurehold.cpp)
          const QVector3D straight=world[static_cast<size_t>(s.arm[k].middle)].rotatedVector(QVector3D(0.0f,k==0 ? 1.0f : -1.0f,0.0f));
          TwoBone::solve(out,anim,s.arm[k],f,goal[k],endWorld[k][static_cast<size_t>(i)],straight,world,pos,limits);
        }
        if(reached) break;
      }
      if(round>0 || o.limits.isEmpty()) break;
      TwoBone::forward(out,f,world,pos);
      bool missed=false;
      for(int k=0;k<2;k++)
        if(on[k] && (pos[static_cast<size_t>(s.arm[k].end)]-goal[k]).length()>MISS) missed=true;
      if(!missed) break;
    }
    // the hand lies flat on the floor: a wrist bent back that far is past the
    // limits of the table (made for posing by hand), so its turn is written
    // without them
    TwoBone::forward(out,f,world,pos);
    for(int k=0;k<2;k++)
      if(on[k])
        TwoBone::writeTurn(out,anim,s.arm[k].end,f,world[static_cast<size_t>(s.arm[k].middle)].conjugated()*endWorld[k][static_cast<size_t>(i)],
                           TwoBone::LimitTable());
  }
  r.animation=std::move(out);
  return r;
}

}
