/*
 * PinglyMotion - test of putting the body on the floor (src/floorfit.*)
 *
 * Every clip is made in the test from the program's own skeleton
 * (bin/data/SLFemale.bvh): frame 1 is the start pose at standing height, the
 * played frames crouch, sink, kneel or dip for one frame. No motion made by
 * any model and no library clip is used.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animfile.h"
#include "floorfit.h"
#include "motioncleanup.h"
#include "twobone.h"

#include <QFile>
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

  // the value index of a joint's channel
  int channel(const Animation& a,const QString& joint,Channel c)
  {
    const int j=a.findJoint(joint);
    if(j<0) qFatal("no joint %s",qPrintable(joint));
    for(int i=0;i<a.joints[j].channels.size();i++)
      if(a.joints[j].channels[i]==c) return a.joints[j].firstValue+i;
    qFatal("no such channel on %s",qPrintable(joint));
    return -1;
  }

  float& at(Animation& a,int frame,int index)
  {
    return a.values[size_t(frame)*size_t(a.valuesPerFrame)+size_t(index)];
  }

  // frames frames of the rest pose standing (frame 1 of the skeleton file), at 30 fps
  Animation standing(int frames)
  {
    Animation a=skeleton();
    std::vector<float> first(a.values.begin(),a.values.begin()+a.valuesPerFrame);
    // every turn at zero: the start pose
    for(const AnimFile::Joint& j : a.joints)
      for(int c=0;c<j.channels.size();c++)
        if(AnimFile::isRotation(j.channels[c])) first[size_t(j.firstValue+c)]=0.0f;
    a.frames=frames;
    a.frameTime=1.0/30.0;
    a.values.clear();
    for(int f=0;f<frames;f++) a.values.insert(a.values.end(),first.begin(),first.end());
    return a;
  }

  int hipY(const Animation& a) { return channel(a,QStringLiteral("hip"),Channel::YPosition); }

  // the lowest toe tip of the feet over frames from..last, world Y
  double lowestFoot(const Animation& a,int from)
  {
    double low=1e9;
    std::vector<QQuaternion> world;
    std::vector<QVector3D> pos;
    for(int f=from;f<a.frames;f++)
    {
      TwoBone::forward(a,f,world,pos);
      for(int j=0;j<a.joints.size();j++)
      {
        if(a.joints[j].kind!=AnimFile::JointKind::EndSite) continue;
        bool foot=false;
        for(int p=j;p>=0;p=a.joints[p].parent)
          if(a.joints[p].name==QLatin1String("lFoot") || a.joints[p].name==QLatin1String("rFoot")) foot=true;
        if(foot) low=std::min(low,double(pos[size_t(j)].y()));
      }
    }
    return low;
  }
}

class TestFloorFit : public QObject
{
  Q_OBJECT

  private slots:
    void standingStillIsOnTheFloor();
    void crouchAtStandingHeightFloatsAndComesDown();
    void hipTooLowSinksAndComesUp();
    void kneelingTouchesWithTheKnees();
    void oneBadFrameDoesNotLiftTheClip();
    void onlyTheHipHeightOfThePlayedFramesChanges();
    void badInputGivesAReason();
};

void TestFloorFit::standingStillIsOnTheFloor()
{
  const FloorFit::Measure m=FloorFit::measure(standing(10));
  QVERIFY2(m.ok(),qPrintable(m.error));
  QVERIFY2(std::fabs(m.gap)<1e-3,qPrintable(QString::number(m.gap)));
  QCOMPARE(m.lowestPart,QStringLiteral("feet"));
  QVERIFY(!m.floating() && !m.sinking());
}

void TestFloorFit::crouchAtStandingHeightFloatsAndComesDown()
{
  // a crouch whose hip stayed at standing height: what the retarget made of a
  // text-to-motion clip that started crouched
  Animation a=standing(12);
  for(int f=1;f<a.frames;f++)
    for(const char* side : {"l","r"})
    {
      at(a,f,channel(a,QString(side)+"Thigh",Channel::XRotation))=-70.0f;
      at(a,f,channel(a,QString(side)+"Shin",Channel::XRotation))=110.0f;
      at(a,f,channel(a,QString(side)+"Foot",Channel::XRotation))=-40.0f;
    }
  const FloorFit::Measure before=FloorFit::measure(a);
  QVERIFY2(before.ok(),qPrintable(before.error));
  QVERIFY2(before.floating(),qPrintable(QString::number(before.gap)));
  QVERIFY2(before.gap>8.0,qPrintable(QString::number(before.gap)));

  double shift=0.0;
  const MotionCleanup::Result r=FloorFit::fit(a,1,&shift);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(std::fabs(shift+before.gap)<1e-4);
  const FloorFit::Measure after=FloorFit::measure(*r.animation);
  QVERIFY2(std::fabs(after.gap)<1e-3,qPrintable(QString::number(after.gap)));
  // the hip of every played frame went down by the same amount; frame 1 stays at standing height
  const int y=hipY(a);
  QCOMPARE(r.animation->value(0,y),a.value(0,y));
  for(int f=1;f<a.frames;f++) QVERIFY(std::fabs(r.animation->value(f,y)-(a.value(f,y)-float(before.gap)))<1e-4f);
  // a foot point now touches the floor of frame 1 (the soles of the standing start pose)
  const double floor=lowestFoot(a,0);
  QVERIFY2(std::fabs(lowestFoot(*r.animation,1)-floor)<0.5,qPrintable(QString::number(lowestFoot(*r.animation,1)-floor)));
}

void TestFloorFit::hipTooLowSinksAndComesUp()
{
  Animation a=standing(8);
  const int y=hipY(a);
  for(int f=1;f<a.frames;f++) at(a,f,y)-=6.0f;
  const FloorFit::Measure m=FloorFit::measure(a);
  QVERIFY(m.sinking());
  QVERIFY2(std::fabs(m.gap+6.0)<1e-3,qPrintable(QString::number(m.gap)));
  double shift=0.0;
  const MotionCleanup::Result r=FloorFit::fit(a,1,&shift);
  QVERIFY(r.ok());
  QVERIFY(std::fabs(shift-6.0)<1e-3);
  for(int f=0;f<a.frames;f++) QVERIFY(std::fabs(r.animation->value(f,y)-a.value(0,y))<1e-4f);
}

void TestFloorFit::kneelingTouchesWithTheKnees()
{
  // thighs straight down, shins back along the floor: the knees are lowest
  Animation a=standing(6);
  for(int f=1;f<a.frames;f++)
    for(const char* side : {"l","r"})
      at(a,f,channel(a,QString(side)+"Shin",Channel::XRotation))=90.0f;
  const MotionCleanup::Result r=FloorFit::fit(a,1);
  QVERIFY(r.ok());
  const FloorFit::Measure m=FloorFit::measure(*r.animation);
  QVERIFY(std::fabs(m.gap)<1e-3);
  QVERIFY2(m.lowestPart==QLatin1String("knee") || m.lowestPart==QLatin1String("ankle") || m.lowestPart==QLatin1String("feet"),
           qPrintable(m.lowestPart));
  // the hip came down by about a shin length (18.4 inches), less the knee's 2 inches
  const int y=hipY(a);
  const double drop=a.value(1,y)-r.animation->value(1,y);
  QVERIFY2(drop>12.0 && drop<20.0,qPrintable(QString::number(drop)));
}

void TestFloorFit::oneBadFrameDoesNotLiftTheClip()
{
  // one frame 5 inches through the floor (a glitch) is not taken as the floor
  Animation a=standing(10);
  at(a,5,hipY(a))-=5.0f;
  const FloorFit::Measure m=FloorFit::measure(a);
  QVERIFY2(std::fabs(m.gap)<1e-3,qPrintable(QString::number(m.gap)));
  // three frames in a row are
  at(a,4,hipY(a))-=5.0f;
  at(a,6,hipY(a))-=5.0f;
  QVERIFY(std::fabs(FloorFit::measure(a).gap+5.0)<1e-3);
}

void TestFloorFit::onlyTheHipHeightOfThePlayedFramesChanges()
{
  Animation a=standing(8);
  const int y=hipY(a);
  for(int f=1;f<a.frames;f++)
  {
    at(a,f,y)+=9.0f;
    at(a,f,channel(a,QStringLiteral("lShldr"),Channel::ZRotation))=float(10*f);
    at(a,f,channel(a,QStringLiteral("hip"),Channel::XPosition))=float(f);
  }
  const MotionCleanup::Result r=FloorFit::fit(a,1);
  QVERIFY(r.ok());
  const Animation& b=*r.animation;
  QCOMPARE(b.frames,a.frames);
  QCOMPARE(b.frameTime,a.frameTime);
  for(int f=0;f<a.frames;f++)
    for(int c=0;c<a.valuesPerFrame;c++)
    {
      if(c==y && f>0) QVERIFY(std::fabs(b.value(f,c)-(a.value(f,c)-9.0f))<1e-4f);
      else QCOMPARE(b.value(f,c),a.value(f,c));
    }
}

void TestFloorFit::badInputGivesAReason()
{
  // no played frame
  QVERIFY(!FloorFit::measure(standing(1)).ok());
  QVERIFY(!FloorFit::fit(standing(1)).ok());
  // a skeleton that is not Second Life's
  const QByteArray box("HIERARCHY\nROOT box\n{\n OFFSET 0 0 0\n CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n"
                       " End Site\n {\n  OFFSET 0 1 0\n }\n}\nMOTION\nFrames: 3\nFrame Time: 0.033333\n0 0 0 0 0 0\n0 0 0 0 0 0\n0 0 0 0 0 0\n");
  const AnimFile::Result parsed=AnimFile::parseBvh(box);
  QVERIFY(parsed.ok());
  const FloorFit::Measure m=FloorFit::measure(*parsed.animation);
  QVERIFY(!m.ok());
  QVERIFY(!m.error.isEmpty());
  // a number that is not valid
  Animation a=standing(4);
  at(a,2,hipY(a))=std::nanf("");
  QVERIFY(!FloorFit::fit(a).ok());
}

QTEST_MAIN(TestFloorFit)
#include "tst_floorfit.moc"
