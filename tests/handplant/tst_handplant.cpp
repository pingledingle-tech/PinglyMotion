/*
 * PinglyMotion - test of hands on the floor for a crawl (src/handplant.*)
 *
 * The crawl is made in the test from the program's own skeleton
 * (bin/data/SLFemale.bvh): the back level, the thighs straight down onto the
 * knees, the shins flat behind, the arms hanging straight down and swinging
 * forward and back while the body creeps forward. With Second Life's short
 * arms the hands then hang in the air, as in every crawl a text-to-motion
 * tool made (measured 6 Dec 2026). No motion made by any model and no
 * library clip is used.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animfile.h"
#include "floorfit.h"
#include "handplant.h"
#include "motioncleanup.h"
#include "twobone.h"

#include <QFile>
#include <QQuaternion>
#include <QtTest>

#include <cmath>

using AnimFile::Animation;
using AnimFile::Channel;

namespace
{
  const Animation& skeleton()
  {
    static const Animation a=[]()
    {
      QFile file(QStringLiteral(PINGLYMOTION_LEGACY_DATA "/SLFemale.bvh"));
      if(!file.open(QIODevice::ReadOnly)) qFatal("cannot open the skeleton");
      const AnimFile::Result r=AnimFile::parseBvh(file.readAll());
      if(!r.ok()) qFatal("the skeleton does not parse");
      return *r.animation;
    }();
    return a;
  }

  int joint(const Animation& a,const char* name)
  {
    const int j=a.findJoint(QString::fromLatin1(name));
    if(j<0) qFatal("no joint %s",name);
    return j;
  }

  int channel(const Animation& a,const char* name,Channel c)
  {
    const int j=joint(a,name);
    for(int i=0;i<a.joints[j].channels.size();i++)
      if(a.joints[j].channels[i]==c) return a.joints[j].firstValue+i;
    qFatal("no such channel on %s",name);
    return -1;
  }

  float& at(Animation& a,int frame,int index)
  {
    return a.values[size_t(frame)*size_t(a.valuesPerFrame)+size_t(index)];
  }

  // frames frames of the start pose (every turn at zero) standing, at 30 fps
  Animation standing(int frames)
  {
    Animation a=skeleton();
    std::vector<float> first(a.values.begin(),a.values.begin()+a.valuesPerFrame);
    for(const AnimFile::Joint& j : a.joints)
      for(int c=0;c<j.channels.size();c++)
        if(AnimFile::isRotation(j.channels[c])) first[size_t(j.firstValue+c)]=0.0f;
    a.frames=frames;
    a.frameTime=1.0/30.0;
    a.values.clear();
    for(int f=0;f<frames;f++) a.values.insert(a.values.end(),first.begin(),first.end());
    return a;
  }

  QQuaternion turn(float x,float y,float z)
  {
    return QQuaternion::fromAxisAndAngle(1,0,0,x)*QQuaternion::fromAxisAndAngle(0,1,0,y)*QQuaternion::fromAxisAndAngle(0,0,1,z);
  }

  // give a joint this turn in the world in one frame
  void setWorld(Animation& a,const char* name,int f,const QQuaternion& world)
  {
    std::vector<QQuaternion> w;
    std::vector<QVector3D> p;
    TwoBone::forward(a,f,w,p);
    const int j=joint(a,name);
    const Animation copy=a;
    const int parent=a.joints[j].parent;
    TwoBone::writeTurn(a,copy,j,f,parent<0 ? world : w[size_t(parent)].conjugated()*world,TwoBone::LimitTable());
  }

  // frame 0 standing; frames 1.. on hands and knees, the hands swinging
  // forward and back by swing degrees, the hip creeping forward, then put on
  // the floor as the import does (src/floorfit.h)
  Animation crawl(int frames,float swing=20.0f)
  {
    Animation a=standing(frames);
    const int hz=channel(a,"hip",Channel::ZPosition);
    for(int f=1;f<a.frames;f++)
    {
      const float phase=float(f)/float(a.frames)*4.0f*float(TwoBone::PI);
      at(a,f,hz)=float(f)*0.3f;
      setWorld(a,"hip",f,turn(90.0f,0.0f,0.0f));              // the back level, looking forward
      for(const char* name : {"lThigh","rThigh"}) setWorld(a,name,f,QQuaternion());     // straight down
      for(const char* name : {"lShin","rShin"}) setWorld(a,name,f,turn(90.0f,0.0f,0.0f));   // flat behind
      for(const char* name : {"lFoot","rFoot"}) setWorld(a,name,f,turn(152.0f,0.0f,0.0f));  // toes flat behind
      setWorld(a,"neck",f,QQuaternion());
      const float s=swing*std::sin(phase);
      const char* sides[2][3]={{"lShldr","lForeArm","lHand"},{"rShldr","rForeArm","rHand"}};
      for(int k=0;k<2;k++)
      {
        // straight down, swinging about the side axis (opposite on the two sides)
        const QQuaternion down=turn(k==0 ? -s : s,0.0f,0.0f)*turn(0.0f,0.0f,k==0 ? -90.0f : 90.0f);
        for(const char* name : sides[k]) setWorld(a,name,f,down);
      }
    }
    MotionCleanup::Result r=FloorFit::fit(a,1);
    if(!r.ok()) qFatal("floor fit failed");
    return *r.animation;
  }

  QVector3D where(const Animation& a,const char* name,int f)
  {
    std::vector<QQuaternion> w;
    std::vector<QVector3D> p;
    TwoBone::forward(a,f,w,p);
    return p[size_t(joint(a,name))];
  }
}

class TestHandPlant : public QObject
{
  Q_OBJECT

  private slots:
    void theCrawlHasItsHandsInTheAir();
    void handsGoFlatOnTheFloor();
    void hipKneesAndFeetDoNotMove();
    void restingHandsDoNotSlide();
    void theStartPoseStays();
    void standingIsNotOnAllFours();
    void kneelingUprightIsNotOnAllFours();
    void badInputGivesAReason();
};

void TestHandPlant::theCrawlHasItsHandsInTheAir()
{
  const HandPlant::Measure m=HandPlant::measure(crawl(60));
  QVERIFY2(m.ok(),qPrintable(m.error));
  QCOMPARE(m.frames,59);
  QVERIFY2(m.allFoursFrames>50,qPrintable(QString::number(m.allFoursFrames)));
  QVERIFY(m.onAllFours());
  QVERIFY2(m.handGap>3.0,qPrintable(QString::number(m.handGap)));
}

void TestHandPlant::handsGoFlatOnTheFloor()
{
  const Animation a=crawl(60);
  double bend=0.0;
  const MotionCleanup::Result r=HandPlant::plant(a,HandPlant::Options(),&bend);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY2(bend>5.0 && bend<=HandPlant::MAX_BEND,qPrintable(QString::number(bend)));
  const HandPlant::Measure m=HandPlant::measure(*r.animation);
  QVERIFY2(m.ok(),qPrintable(m.error));
  QVERIFY2(std::fabs(m.handGap)<FloorFit::TOLERANCE,qPrintable(QString::number(m.handGap)));
  // the hand lies flat: the tip of the fingers as high as the wrist
  for(int f=10;f<a.frames;f+=10)
    for(const char* hand : {"lHand","rHand"})
    {
      const int j=joint(*r.animation,hand);
      int tip=-1;
      for(int i=j+1;i<r.animation->joints.size();i++)
        if(r.animation->joints[i].parent==j && r.animation->joints[i].kind==AnimFile::JointKind::EndSite) tip=i;
      if(tip<0) continue;
      std::vector<QQuaternion> w;
      std::vector<QVector3D> p;
      TwoBone::forward(*r.animation,f,w,p);
      QVERIFY2(std::fabs(p[size_t(tip)].y()-p[size_t(j)].y())<0.5f,qPrintable(QString("%1 frame %2").arg(hand).arg(f)));
    }
  // nothing went under the floor
  const FloorFit::Measure floor=FloorFit::measure(*r.animation);
  QVERIFY2(floor.ok() && !floor.sinking(),qPrintable(QString::number(floor.gap)));
}

void TestHandPlant::hipKneesAndFeetDoNotMove()
{
  const Animation a=crawl(60);
  const MotionCleanup::Result r=HandPlant::plant(a);
  QVERIFY2(r.ok(),qPrintable(r.error));
  for(int f=0;f<a.frames;f++)
    for(const char* name : {"lThigh","rThigh","lShin","rShin","lFoot","rFoot"})
      QVERIFY2((where(a,name,f)-where(*r.animation,name,f)).length()<0.01f,qPrintable(QString("%1 frame %2").arg(name).arg(f)));
}

void TestHandPlant::restingHandsDoNotSlide()
{
  const MotionCleanup::Result r=HandPlant::plant(crawl(90));
  QVERIFY2(r.ok(),qPrintable(r.error));
  const HandPlant::Measure m=HandPlant::measure(*r.animation);
  QVERIFY2(m.ok(),qPrintable(m.error));
  QVERIFY2(m.handSlide<1.0,qPrintable(QString::number(m.handSlide)));
}

void TestHandPlant::theStartPoseStays()
{
  const Animation a=crawl(40);
  const MotionCleanup::Result r=HandPlant::plant(a);
  QVERIFY2(r.ok(),qPrintable(r.error));
  for(int i=0;i<a.valuesPerFrame;i++)
    QCOMPARE(r.animation->values[size_t(i)],a.values[size_t(i)]);
  QCOMPARE(r.animation->frames,a.frames);
}

void TestHandPlant::standingIsNotOnAllFours()
{
  const Animation a=standing(20);
  const HandPlant::Measure m=HandPlant::measure(a);
  QVERIFY2(m.ok(),qPrintable(m.error));
  QCOMPARE(m.allFoursFrames,0);
  QVERIFY(!m.onAllFours());
  const MotionCleanup::Result r=HandPlant::plant(a);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.animation->values==a.values);
}

void TestHandPlant::kneelingUprightIsNotOnAllFours()
{
  // kneeling with the back upright and the arms down: the knees are on the
  // floor, but the body is not on all fours, so the hands are left alone
  Animation a=standing(20);
  for(int f=1;f<a.frames;f++)
  {
    for(const char* name : {"lShin","rShin"}) setWorld(a,name,f,turn(90.0f,0.0f,0.0f));
    for(const char* name : {"lFoot","rFoot"}) setWorld(a,name,f,turn(152.0f,0.0f,0.0f));
  }
  const MotionCleanup::Result fitted=FloorFit::fit(a,1);
  QVERIFY2(fitted.ok(),qPrintable(fitted.error));
  const HandPlant::Measure m=HandPlant::measure(*fitted.animation);
  QVERIFY2(m.ok(),qPrintable(m.error));
  QCOMPARE(m.allFoursFrames,0);
  const MotionCleanup::Result r=HandPlant::plant(*fitted.animation);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.animation->values==fitted.animation->values);
}

void TestHandPlant::badInputGivesAReason()
{
  Animation a=crawl(10);
  a.format=AnimFile::Format::Avm;
  QVERIFY(!HandPlant::measure(a).ok());
  QVERIFY(!HandPlant::plant(a).ok());

  const Animation b=crawl(10);
  QVERIFY(!HandPlant::measure(b,10).ok());
  QVERIFY(!HandPlant::measure(b,-1).ok());
}

QTEST_GUILESS_MAIN(TestHandPlant)
#include "tst_handplant.moc"
