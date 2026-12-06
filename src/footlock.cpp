/*
 * PinglyMotion – foot lock for imported motion (issue #17)
 *
 * See footlock.h.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "footlock.h"

#include "constants.h"
#include "retarget.h"
#include "twobone.h"

#include <QFile>

#include <QObject>
#include <QQuaternion>

#include <algorithm>
#include <cmath>
#include <vector>

using AnimFile::Animation;
using AnimFile::Channel;

namespace FootLock
{
namespace
{
  constexpr int MAX_PASSES=8;
  constexpr float REACHED=1e-3f;   // units of the file (inches: 0.025 mm)
  constexpr double PI=3.14159265358979323846;

  using Leg=TwoBone::Limb;

  Leg findLeg(const Animation& anim,const QString& side)
  {
    return TwoBone::findLimb(anim,"thigh."+side,"calf."+side,"foot."+side);
  }

  QString check(const Animation& anim,const Options& o)
  {
    if(anim.format!=AnimFile::Format::Bvh)
      return QObject::tr("Only motion with a pose in every frame (BVH) can be cleaned up.");
    const QString invalid=Retarget::validate(anim,true);
    if(!invalid.isEmpty()) return invalid;
    if(!(std::isfinite(o.metersPerUnit) && o.metersPerUnit>0.0) ||
       !(std::isfinite(o.contactHeight) && o.contactHeight>0.0) ||
       !(std::isfinite(o.contactSpeed) && o.contactSpeed>0.0))
      return QObject::tr("The foot lock thresholds must be above zero.");
    if(o.minContactFrames<1) return QObject::tr("A contact needs at least one frame.");
    if(o.blendFrames<0 || o.blendFrames>MAX_BLEND_FRAMES)
      return QObject::tr("The foot lock blend must be between 0 and %1 frames.").arg(MAX_BLEND_FRAMES);
    if(o.firstFrame<0 || o.firstFrame>=anim.frames) return QObject::tr("The first frame is not part of the animation.");
    return QString();
  }

  // the weight of the pin in a frame (1 inside a contact, easing to 0 over
  // the blend) and which contact it belongs to; -1 when no contact is near
  int pinFor(const QVector<Contact>& contacts,int frame,int blend,float& weight)
  {
    weight=0.0f;
    int best=-1;
    for(int c=0;c<contacts.size();c++)
    {
      const Contact& k=contacts[c];
      int d=0;
      if(frame<k.first) d=k.first-frame;
      else if(frame>k.last) d=frame-k.last;
      if(d>blend) continue;
      const float w=d==0 ? 1.0f : TwoBone::smoothstep(1.0f-float(d)/float(blend+1));
      if(w>weight) { weight=w; best=c; }
    }
    return best;
  }

  QVector<Contact> contactsOf(const std::vector<QVector3D>& p,int firstFrame,double floor,double frameTime,
                              double height,double speed,int minFrames,double maxDrift)
  {
    QVector<Contact> out;
    const int n=int(p.size());
    std::vector<char> down(static_cast<size_t>(n),0);
    for(int i=0;i<n;i++)
    {
      const int i0=std::max(i-1,0),i1=std::min(i+1,n-1);
      const double v=i1>i0 ? double((p[static_cast<size_t>(i1)]-p[static_cast<size_t>(i0)]).length())/((i1-i0)*frameTime) : 0.0;
      down[static_cast<size_t>(i)]=(p[static_cast<size_t>(i)].y()-floor)<height && v<speed;
    }
    for(int i=0;i<n;)
    {
      if(!down[static_cast<size_t>(i)]) { i++; continue; }
      int e=i;
      while(e+1<n && down[static_cast<size_t>(e+1)]) e++;
      if(e-i+1>=minFrames)
      {
        Contact c;
        c.first=firstFrame+i;
        c.last=firstFrame+e;
        QVector3D sum;
        for(int k=i;k<=e;k++) sum+=p[static_cast<size_t>(k)];
        c.pin=sum/float(e-i+1);
        for(int k=i;k<=e;k++)
        {
          QVector3D d=p[static_cast<size_t>(k)]-c.pin;
          d.setY(0.0f);
          c.drift=std::max(c.drift,double(d.length()));
        }
        if(c.drift<=maxDrift) out << c;
      }
      i=e+1;
    }
    return out;
  }

  // the joint below the foot that is farthest from the ankle: the toe tip
  int toeOf(const Animation& anim,int foot,const std::vector<QVector3D>& pos)
  {
    int best=-1;
    float far=0.0f;
    for(int j=foot+1;j<anim.joints.size();j++)
    {
      int p=anim.joints[j].parent;
      while(p>foot) p=anim.joints[p].parent;
      if(p!=foot) continue;
      const float d=(pos[static_cast<size_t>(j)]-pos[static_cast<size_t>(foot)]).length();
      if(d>far) { far=d; best=j; }
    }
    return best;
  }

  double median(std::vector<double> v)
  {
    if(v.empty()) return 0.0;
    std::nth_element(v.begin(),v.begin()+long(v.size()/2),v.end());
    return v[v.size()/2];
  }

  // the glides of one foot, from the ankle and toe tip of each frame from firstFrame on
  QVector<Glide> glidesOf(const std::vector<QVector3D>& ankle,const std::vector<QVector3D>& toe,
                          const QVector<Contact>& contacts,int firstFrame,double frameTime,double unitsPerMeter)
  {
    QVector<Glide> out;
    if(contacts.isEmpty()) return out;
    // where heel and toe are when the foot is planted
    std::vector<double> ah,th;
    for(const Contact& c : contacts)
      for(int f=c.first;f<=c.last;f++)
      {
        ah.push_back(ankle[static_cast<size_t>(f-firstFrame)].y());
        th.push_back(toe[static_cast<size_t>(f-firstFrame)].y());
      }
    const double ankleDown=median(ah),toeDown=median(th);
    const double height=GLIDE_HEIGHT*unitsPerMeter,speed=GLIDE_SPEED*unitsPerMeter,least=GLIDE_DISTANCE*unitsPerMeter;
    const int n=int(ankle.size());
    auto flat=[&](int i){ return ankle[static_cast<size_t>(i)].y()-ankleDown<height && toe[static_cast<size_t>(i)].y()-toeDown<height; };
    auto step=[&](int i){ QVector3D d=ankle[static_cast<size_t>(i+1)]-ankle[static_cast<size_t>(i)]; d.setY(0.0f); return double(d.length()); };
    std::vector<char> moving(static_cast<size_t>(std::max(n-1,0)),0);
    for(int i=0;i+1<n;i++) moving[static_cast<size_t>(i)]=flat(i) && flat(i+1) && step(i)/frameTime>speed;
    for(int i=0;i+1<n;)
    {
      if(!moving[static_cast<size_t>(i)]) { i++; continue; }
      int e=i;
      while(e+1<n-1 && moving[static_cast<size_t>(e+1)]) e++;
      double d=0.0;
      for(int k=i;k<=e;k++) d+=step(k);
      if(d>=least)
      {
        Glide g;
        g.first=firstFrame+i;
        g.last=firstFrame+e+1;
        g.distance=d;
        out << g;
      }
      i=e+1;
    }
    return out;
  }

  struct Tracks
  {
    Leg legs[2];
    std::vector<QVector3D> ankle[2],toe[2];
    Contacts contacts;
  };

  // the legs, the ankle and toe tip of both feet per frame and the contacts
  QString tracksOf(const Animation& anim,const Options& o,Tracks& t)
  {
    t.contacts=findContacts(anim,o);
    if(!t.contacts.ok()) return t.contacts.error;
    t.legs[0]=findLeg(anim,QStringLiteral("L"));
    t.legs[1]=findLeg(anim,QStringLiteral("R"));
    std::vector<QQuaternion> world;
    std::vector<QVector3D> pos;
    TwoBone::forward(anim,o.firstFrame,world,pos);
    const int toes[2]={toeOf(anim,t.legs[0].end,pos),toeOf(anim,t.legs[1].end,pos)};
    for(int f=o.firstFrame;f<anim.frames;f++)
    {
      TwoBone::forward(anim,f,world,pos);
      for(int s=0;s<2;s++)
      {
        const QVector3D a=pos[static_cast<size_t>(t.legs[s].end)];
        t.ankle[s].push_back(a);
        t.toe[s].push_back(toes[s]>=0 ? pos[static_cast<size_t>(toes[s])] : a);
      }
    }
    return QString();
  }

  Glides glidesFrom(const Tracks& t,const Animation& anim,const Options& o)
  {
    Glides g;
    const double unitsPerMeter=1.0/o.metersPerUnit;
    g.left=glidesOf(t.ankle[0],t.toe[0],t.contacts.left,o.firstFrame,anim.frameTime,unitsPerMeter);
    g.right=glidesOf(t.ankle[1],t.toe[1],t.contacts.right,o.firstFrame,anim.frameTime,unitsPerMeter);
    return g;
  }
}

LimitTable parseLimits(const QByteArray& text)
{
  LimitTable table;
  for(const QByteArray& raw : text.split('\n'))
  {
    const QList<QByteArray> p=raw.simplified().split(' ');
    if(p.size()<11) continue;
    Limits l;
    bool good=true;
    for(int i=0;i<3 && good;i++)
    {
      const QByteArray axis=p[2+i*3].toUpper();
      const int a=axis.startsWith('X') ? 0 : axis.startsWith('Y') ? 1 : axis.startsWith('Z') ? 2 : -1;
      bool ok1=false,ok2=false;
      const float lo=p[3+i*3].toFloat(&ok1);
      const float hi=p[4+i*3].toFloat(&ok2);
      if(a<0 || !ok1 || !ok2 || !std::isfinite(lo) || !std::isfinite(hi)) { good=false; break; }
      l.minimum[a]=std::min(lo,hi);
      l.maximum[a]=std::max(lo,hi);
    }
    if(good) table.insert(QString::fromUtf8(p[0]),l);
  }
  return table;
}

const LimitTable& programLimits()
{
  static const LimitTable table=[]()
  {
    QFile file(Constants::limitsFilePath());
    if(file.size()>1024*1024 || !file.open(QIODevice::ReadOnly)) return LimitTable();
    return parseLimits(file.readAll());
  }();
  return table;
}

QVector3D worldPosition(const Animation& anim,int joint,int frame)
{
  if(joint<0 || joint>=anim.joints.size() || frame<0 || frame>=anim.frames) return QVector3D();
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  TwoBone::forward(anim,frame,world,pos);
  return pos[static_cast<size_t>(joint)];
}

Contacts findContacts(const Animation& anim,const Options& o)
{
  Contacts result;
  result.error=check(anim,o);
  if(!result.ok()) return result;
  const Leg left=findLeg(anim,QStringLiteral("L"));
  const Leg right=findLeg(anim,QStringLiteral("R"));
  if(!left.found() || !right.found())
  {
    result.error=QObject::tr("The legs (thigh, shin and foot on both sides) were not found.");
    return result;
  }

  std::vector<QVector3D> pl,pr;
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  for(int f=o.firstFrame;f<anim.frames;f++)
  {
    TwoBone::forward(anim,f,world,pos);
    pl.push_back(pos[static_cast<size_t>(left.end)]);
    pr.push_back(pos[static_cast<size_t>(right.end)]);
  }
  double floor=pl[0].y();
  for(const QVector3D& v : pl) floor=std::min(floor,double(v.y()));
  for(const QVector3D& v : pr) floor=std::min(floor,double(v.y()));
  result.floor=floor;

  const double height=o.contactHeight/o.metersPerUnit;
  const double speed=o.contactSpeed/o.metersPerUnit;
  const double maxDrift=MAX_CONTACT_DRIFT/o.metersPerUnit;
  result.left=contactsOf(pl,o.firstFrame,floor,anim.frameTime,height,speed,o.minContactFrames,maxDrift);
  result.right=contactsOf(pr,o.firstFrame,floor,anim.frameTime,height,speed,o.minContactFrames,maxDrift);
  return result;
}

MotionCleanup::Result lockFeet(const Animation& anim,const Options& o)
{
  MotionCleanup::Result r;
  const Contacts contacts=findContacts(anim,o);
  if(!contacts.ok()) { r.error=contacts.error; return r; }
  const Leg legs[2]={findLeg(anim,QStringLiteral("L")),findLeg(anim,QStringLiteral("R"))};
  const QVector<Contact>* lists[2]={&contacts.left,&contacts.right};

  Animation out=anim;
  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  for(int f=o.firstFrame;f<anim.frames;f++)
  {
    float weight[2];
    const int pin[2]={pinFor(*lists[0],f,o.blendFrames,weight[0]),pinFor(*lists[1],f,o.blendFrames,weight[1])};
    if(pin[0]<0 && pin[1]<0) continue;
    TwoBone::forward(anim,f,world,pos);
    QVector3D target[2];
    QQuaternion footWorld[2];
    for(int s=0;s<2;s++)
    {
      if(pin[s]<0) continue;
      footWorld[s]=world[static_cast<size_t>(legs[s].end)];
      const QVector3D ankle=pos[static_cast<size_t>(legs[s].end)];
      const QVector3D toPin=(*lists[s])[pin[s]].pin-ankle;
      target[s]=ankle+toPin*TwoBone::reachable(legs[s],pos,toPin,weight[s]);
    }
    // the legs do not depend on each other, so each pass serves both. One pass
    // is exact; when a joint limit holds a joint back, the next passes let the
    // other joints of the leg make up for it.
    for(int pass=0;pass<MAX_PASSES;pass++)
    {
      if(pass>0) TwoBone::forward(out,f,world,pos);
      bool reached=true;
      for(int s=0;s<2;s++)
      {
        if(pin[s]<0) continue;
        if((pos[static_cast<size_t>(legs[s].end)]-target[s]).length()<=REACHED) continue;
        reached=false;
        // a straight leg bends about the knee's X axis
        const QVector3D straight=-world[static_cast<size_t>(legs[s].middle)].rotatedVector(QVector3D(1.0f,0.0f,0.0f));
        TwoBone::solve(out,anim,legs[s],f,target[s],footWorld[s],straight,world,pos,o.limits);
      }
      if(reached) break;
    }
  }
  if(o.liftGlides)
  {
    MotionCleanup::Result lifted=liftGlides(out,o);
    if(!lifted.ok()) { r.error=lifted.error; return r; }
    out=std::move(*lifted.animation);
  }
  r.animation=std::move(out);
  return r;
}

Glides findGlides(const Animation& anim,const Options& o)
{
  Tracks t;
  const QString error=tracksOf(anim,o,t);
  if(!error.isEmpty())
  {
    Glides g;
    g.error=error;
    return g;
  }
  return glidesFrom(t,anim,o);
}

MotionCleanup::Result liftGlides(const Animation& anim,const Options& o)
{
  MotionCleanup::Result r;
  Tracks t;
  const QString error=tracksOf(anim,o,t);
  if(!error.isEmpty()) { r.error=error; return r; }
  const Glides glides=glidesFrom(t,anim,o);
  Animation out=anim;
  if(glides.count()==0) { r.animation=std::move(out); return r; }

  // the lift of each foot in each frame (units of the file), along the distance covered
  const int n=anim.frames-o.firstFrame;
  std::vector<float> lift[2];
  const QVector<Glide>* lists[2]={&glides.left,&glides.right};
  const double unitsPerMeter=1.0/o.metersPerUnit;
  for(int s=0;s<2;s++)
  {
    lift[s].assign(static_cast<size_t>(n),0.0f);
    for(const Glide& g : *lists[s])
    {
      const double top=std::clamp(LIFT_SHARE*g.distance,LIFT_MIN*unitsPerMeter,LIFT_MAX*unitsPerMeter);
      // the arc runs from the frame before the glide to the frame after it,
      // so a glide of one fast frame step is lifted too
      const int from=std::max(g.first-1,o.firstFrame),to=std::min(g.last+1,anim.frames-1);
      auto along=[&](int f){ QVector3D d=t.ankle[s][static_cast<size_t>(f-o.firstFrame)]-t.ankle[s][static_cast<size_t>(f-1-o.firstFrame)];
                             d.setY(0.0f); return double(d.length()); };
      double whole=0.0;
      for(int f=from+1;f<=to;f++) whole+=along(f);
      if(whole<=0.0) continue;
      double covered=0.0;
      for(int f=from+1;f<to;f++)
      {
        covered+=along(f);
        const float h=float(top*std::sin(PI*std::min(covered/whole,1.0)));
        float& l=lift[s][static_cast<size_t>(f-o.firstFrame)];
        l=std::max(l,h);
      }
    }
  }

  std::vector<QQuaternion> world;
  std::vector<QVector3D> pos;
  for(int f=o.firstFrame;f<anim.frames;f++)
  {
    const size_t i=static_cast<size_t>(f-o.firstFrame);
    if(lift[0][i]<=0.0f && lift[1][i]<=0.0f) continue;
    TwoBone::forward(anim,f,world,pos);
    QVector3D target[2];
    QQuaternion footWorld[2];
    for(int s=0;s<2;s++)
    {
      footWorld[s]=world[static_cast<size_t>(t.legs[s].end)];
      target[s]=pos[static_cast<size_t>(t.legs[s].end)]+QVector3D(0.0f,lift[s][i],0.0f);
    }
    for(int pass=0;pass<MAX_PASSES;pass++)
    {
      if(pass>0) TwoBone::forward(out,f,world,pos);
      bool reached=true;
      for(int s=0;s<2;s++)
      {
        if(lift[s][i]<=0.0f) continue;
        if((pos[static_cast<size_t>(t.legs[s].end)]-target[s]).length()<=REACHED) continue;
        reached=false;
        const QVector3D straight=-world[static_cast<size_t>(t.legs[s].middle)].rotatedVector(QVector3D(1.0f,0.0f,0.0f));
        TwoBone::solve(out,anim,t.legs[s],f,target[s],footWorld[s],straight,world,pos,o.limits);
      }
      if(reached) break;
    }
  }
  r.animation=std::move(out);
  return r;
}

}
