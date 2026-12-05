/*
 * PinglyMotion - tests of the hand hold of two figures (src/figurehold.*, WP-19)
 * and of the shared two-bone solve (src/twobone.*)
 *
 * The hold must bring the wrist exactly onto the spot when it can, keep the
 * hand's own turn, bend a straight arm the way an elbow bends (inside the
 * joint limits of SL.lim), change only the held arm and only around the
 * stretch, follow a spot that is too far as far as the arm reaches and count
 * those frames, and refuse what does not fit.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "animfile.h"
#include "figurehold.h"
#include "footlock.h"
#include "twobone.h"

#include <QFile>
#include <QQuaternion>
#include <QtTest>

#include <cmath>
#include <vector>

using FigureHold::Hand;
using FigureHold::Placement;
using FigureHold::Spot;

namespace
{
  AnimFile::Animation load(const QString& path)
  {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) qFatal("cannot open %s",qPrintable(path));
    AnimFile::Result result=AnimFile::parseBvh(file.readAll());
    if(!result.ok()) qFatal("cannot read %s: %s",qPrintable(path),qPrintable(result.error));
    return *result.animation;
  }

  AnimFile::Animation tpose() { return load(QStringLiteral(PINGLYMOTION_DATA)+"/TPose.bvh"); }
  AnimFile::Animation dance() { return load(QStringLiteral(PINGLYMOTION_MOTIONS)+"/mesh2motion/m2m_dance-simple.bvh"); }
  AnimFile::Animation walk() { return load(QStringLiteral(PINGLYMOTION_MOTIONS)+"/cmu_02_01_walk.bvh"); }

  TwoBone::LimitTable slLimits()
  {
    QFile file(QStringLiteral(PINGLYMOTION_DATA)+"/SL.lim");
    if(!file.open(QIODevice::ReadOnly)) qFatal("cannot open SL.lim");
    return FootLock::parseLimits(file.readAll());
  }

  struct Pose
  {
    std::vector<QQuaternion> world;
    std::vector<QVector3D> pos;
  };

  Pose poseOf(const AnimFile::Animation& a,int frame)
  {
    Pose p;
    TwoBone::forward(a,frame,p.world,p.pos);
    return p;
  }

  QVector3D at(const AnimFile::Animation& a,const QString& joint,int frame)
  {
    return poseOf(a,frame).pos[size_t(a.findJoint(joint))];
  }

  // largest change of one value of a joint over all frames
  float change(const AnimFile::Animation& a,const AnimFile::Animation& b,int joint)
  {
    float most=0.0f;
    const AnimFile::Joint& j=a.joints[joint];
    for(int f=0;f<a.frames;f++)
      for(int k=0;k<j.channels.size();k++)
        most=std::max(most,std::fabs(a.value(f,j.firstValue+k)-b.value(f,j.firstValue+k)));
    return most;
  }

  bool leftArm(const QString& name) { return name=="lShldr" || name=="lForeArm" || name=="lHand"; }

  // the T pose held on a second T pose: the other figure stands to the left of
  // the held one (plus X) so that its right wrist is share × arm length from the
  // held figure's left shoulder, straight out along the held figure's arm
  FigureHold::Options reachOptions(const AnimFile::Animation& a,double share)
  {
    const QVector3D shoulder=at(a,"lShldr",1);
    const QVector3D elbow=at(a,"lForeArm",1);
    const QVector3D wrist=at(a,"lHand",1);
    const float arm=(elbow-shoulder).length()+(wrist-elbow).length();
    const QVector3D otherWrist=at(a,"rHand",1);
    FigureHold::Options o;
    o.hand=Hand::Left;
    o.target=QStringLiteral("rHand");
    o.other.sideways=shoulder.x()+float(share)*arm-otherWrist.x();
    return o;
  }
}

class TestFigureHold : public QObject
{
  Q_OBJECT

  private slots:
    void placementGoesThereAndBack()
    {
      Placement p;
      p.sideways=35.4f;
      p.lift=1.5f;
      p.scale=1.2f;
      const QVector3D file(3.0f,40.0f,-2.0f);
      const QVector3D scene=p.toScene(file);
      QCOMPARE(scene,QVector3D(35.4f+1.2f*3.0f,1.2f*41.5f,1.2f*-2.0f));
      QVERIFY((p.toFile(scene)-file).length()<1e-5f);
    }

    void armsAndTargetsAreFoundByName()
    {
      QCOMPARE(FigureHold::armChain(Hand::Left,0),QStringLiteral("upperarm.L"));
      QCOMPARE(FigureHold::armChain(Hand::Right,1),QStringLiteral("lowerarm.R"));
      QCOMPARE(FigureHold::armChain(Hand::Right,2),QStringLiteral("hand.R"));
      const AnimFile::Animation a=tpose();
      QCOMPARE(FigureHold::findTarget(a,"rShldr"),a.findJoint("rShldr"));
      // the chain name finds the same joint (the Second Life name works through it too)
      QCOMPARE(FigureHold::findTarget(a,"upperarm.R"),a.findJoint("rShldr"));
      QCOMPARE(FigureHold::findTarget(a,"mShoulderRight"),-1);   // no such joint name, no such chain
      QCOMPARE(FigureHold::findTarget(a,QString()),-1);
      QCOMPARE(FigureHold::findTarget(a,"Site"),-1);              // an End Site is never a target
      const TwoBone::Limb limb=TwoBone::findLimb(a,"upperarm.L","lowerarm.L","hand.L");
      QVERIFY(limb.found());
      QCOMPARE(a.joints[limb.top].name,QStringLiteral("lShldr"));
      QCOMPARE(a.joints[limb.middle].name,QStringLiteral("lForeArm"));
      QCOMPARE(a.joints[limb.end].name,QStringLiteral("lHand"));
    }

    void theWristReachesTheSpotAndTheHandKeepsItsTurn()
    {
      const AnimFile::Animation a=tpose();
      FigureHold::Options o=reachOptions(a,0.7);
      const FigureHold::Result r=FigureHold::hold(a,a,o);
      QVERIFY2(r.ok(),qPrintable(r.error));
      QCOMPARE(r.outOfReach,0);
      QCOMPARE(r.held,a.frames-1);   // frames 1 to the last; frame 0 is the start pose
      const std::vector<QVector3D> spots=FigureHold::spots(a,a,o);
      QCOMPARE(int(spots.size()),a.frames);
      const int hand=a.findJoint("lHand");
      for(int f=1;f<a.frames;f++)
      {
        const Pose after=poseOf(*r.animation,f);
        const Pose before=poseOf(a,f);
        const float off=(o.held.toScene(after.pos[size_t(hand)])-spots[size_t(f)]).length();
        QVERIFY2(off<0.01f,qPrintable(QStringLiteral("frame %1: %2 in from the spot").arg(f).arg(off)));
        // the hand keeps its own turn in the world
        const float turn=QQuaternion::dotProduct(after.world[size_t(hand)],before.world[size_t(hand)]);
        QVERIFY2(std::fabs(turn)>0.9999f,qPrintable(QString::number(turn)));
      }
      // only the left arm moved; frame 0 is kept
      for(int j=0;j<a.joints.size();j++)
        if(!leftArm(a.joints[j].name))
          QVERIFY2(change(a,*r.animation,j)==0.0f,qPrintable(a.joints[j].name));
      for(int k=0;k<a.valuesPerFrame;k++) QCOMPARE(r.animation->values[size_t(k)],a.values[size_t(k)]);
    }

    void aStraightArmBendsLikeAnElbowInsideItsLimits()
    {
      // the T pose's arm is straight: the elbow must bend the way SL.lim allows
      // (the left forearm turns between -146 and 0 degrees about Y), so the
      // wrist still reaches the spot with the limits on
      const AnimFile::Animation a=tpose();
      FigureHold::Options o=reachOptions(a,0.6);
      o.limits=slLimits();
      const FigureHold::Result r=FigureHold::hold(a,a,o);
      QVERIFY2(r.ok(),qPrintable(r.error));
      QCOMPARE(r.outOfReach,0);
      const AnimFile::Joint& forearm=a.joints[a.findJoint("lForeArm")];
      int yChannel=-1;
      for(int k=0;k<forearm.channels.size();k++)
        if(forearm.channels[k]==AnimFile::Channel::YRotation) yChannel=forearm.firstValue+k;
      QVERIFY(yChannel>=0);
      for(int f=1;f<a.frames;f++)
      {
        const float y=r.animation->value(f,yChannel);
        QVERIFY2(y<-1.0f && y>=-146.0f,qPrintable(QStringLiteral("frame %1: %2 degrees").arg(f).arg(y)));
      }
      // the forearm swings forward (plus Z), never behind the body
      const QVector3D wrist=poseOf(*r.animation,5).pos[size_t(a.findJoint("lHand"))];
      const QVector3D elbow=poseOf(*r.animation,5).pos[size_t(a.findJoint("lForeArm"))];
      QVERIFY2(wrist.z()>elbow.z(),qPrintable(QStringLiteral("wrist z %1, elbow z %2").arg(wrist.z()).arg(elbow.z())));
    }

    void aSpotTooFarIsFollowedAsFarAsTheArmReachesAndCounted()
    {
      const AnimFile::Animation a=tpose();
      FigureHold::Options o=reachOptions(a,1.6);
      const FigureHold::Result r=FigureHold::hold(a,a,o);
      QVERIFY(r.ok());
      QCOMPARE(r.outOfReach,a.frames-1);
      const std::vector<QVector3D> spots=FigureHold::spots(a,a,o);
      const int hand=a.findJoint("lHand");
      for(int f : {1,10,a.frames-1})
      {
        const float before=(o.held.toScene(poseOf(a,f).pos[size_t(hand)])-spots[size_t(f)]).length();
        const float after=(o.held.toScene(poseOf(*r.animation,f).pos[size_t(hand)])-spots[size_t(f)]).length();
        QVERIFY(after>FigureHold::OUT_OF_REACH);
        QVERIFY(after<=before+1e-3f);   // never further away than it was
      }
    }

    void onlyTheStretchAndItsBlendChange()
    {
      const AnimFile::Animation a=tpose();
      FigureHold::Options o=reachOptions(a,0.7);
      o.firstFrame=10;
      o.lastFrame=15;
      o.blendFrames=3;
      const FigureHold::Result r=FigureHold::hold(a,a,o);
      QVERIFY(r.ok());
      QCOMPARE(r.held,6+2*3);
      const int shoulder=a.findJoint("lShldr");
      const AnimFile::Joint& j=a.joints[shoulder];
      for(int f=0;f<a.frames;f++)
      {
        bool same=true;
        for(int k=0;k<j.channels.size();k++)
          same=same && r.animation->value(f,j.firstValue+k)==a.value(f,j.firstValue+k);
        const bool inside=f>=7 && f<=18;
        QVERIFY2(same!=inside,qPrintable(QStringLiteral("frame %1").arg(f)));
      }
      // the blend goes part of the way: frame 8 is between where it was and the spot
      const std::vector<QVector3D> spots=FigureHold::spots(a,a,o);
      const int hand=a.findJoint("lHand");
      const float before=(poseOf(a,8).pos[size_t(hand)]-spots[8]).length();
      const float after=(poseOf(*r.animation,8).pos[size_t(hand)]-spots[8]).length();
      QVERIFY(after>0.05f && after<before-0.05f);
    }

    void theBlendNeverReachesTheStartPose()
    {
      const AnimFile::Animation a=tpose();
      FigureHold::Options o=reachOptions(a,0.7);
      o.firstFrame=2;
      o.blendFrames=5;
      const FigureHold::Result r=FigureHold::hold(a,a,o);
      QVERIFY(r.ok());
      for(int k=0;k<a.valuesPerFrame;k++) QCOMPARE(r.animation->values[size_t(k)],a.values[size_t(k)]);
    }

    void whereItIsMovesAndTurnsWithTheJoint()
    {
      // the walking figure's chest carries the spot: it stays at the same
      // distance from the chest and turns with it, and in the measured frame
      // it is exactly where the hand was
      const AnimFile::Animation held=dance();
      const AnimFile::Animation other=walk();
      FigureHold::Options o;
      o.hand=Hand::Right;
      o.target=QStringLiteral("chest");
      o.spot=Spot::WhereItIs;
      o.spotFrame=12;
      o.other.sideways=-20.0f;
      o.other.scale=1.1f;
      const std::vector<QVector3D> spots=FigureHold::spots(held,other,o);
      QCOMPARE(int(spots.size()),held.frames);
      const int chest=other.findJoint("chest");
      const QVector3D wrist=o.held.toScene(at(held,"rHand",12));
      QVERIFY((spots[12]-wrist).length()<1e-3f);
      const Pose measured=poseOf(other,12);
      const QVector3D local=measured.world[size_t(chest)].conjugated().rotatedVector(spots[12]-o.other.toScene(measured.pos[size_t(chest)]));
      for(int f=0;f<held.frames;f++)
      {
        const Pose p=poseOf(other,std::min(f,other.frames-1));
        const QVector3D fromChest=spots[size_t(f)]-o.other.toScene(p.pos[size_t(chest)]);
        QVERIFY((p.world[size_t(chest)].conjugated().rotatedVector(fromChest)-local).length()<1e-3f);
      }
      // the hold itself leaves the measured frame where it was
      const FigureHold::Result r=FigureHold::hold(held,other,o);
      QVERIFY(r.ok());
      QVERIFY((o.held.toScene(at(*r.animation,"rHand",12))-wrist).length()<0.01f);
    }

    void aShorterOtherFigureHoldsItsLastFrame()
    {
      const AnimFile::Animation held=walk();
      AnimFile::Animation other=dance();
      QVERIFY(other.frames<held.frames);
      FigureHold::Options o;
      o.target=QStringLiteral("head");
      const std::vector<QVector3D> spots=FigureHold::spots(held,other,o);
      QCOMPARE(int(spots.size()),held.frames);
      const QVector3D last=o.other.toScene(at(other,"head",other.frames-1));
      for(int f=other.frames-1;f<held.frames;f++) QVERIFY((spots[size_t(f)]-last).length()<1e-4f);
    }

    void whatDoesNotFitIsRefused()
    {
      const AnimFile::Animation a=tpose();
      FigureHold::Options good=reachOptions(a,0.7);
      QVERIFY(FigureHold::hold(a,a,good).ok());

      FigureHold::Options o=good;
      o.target=QStringLiteral("tail");
      QVERIFY(FigureHold::hold(a,a,o).error.contains("tail"));
      QVERIFY(FigureHold::spots(a,a,o).empty());
      o=good;
      o.firstFrame=a.frames;
      QVERIFY(!FigureHold::hold(a,a,o).ok());
      o=good;
      o.firstFrame=5;
      o.lastFrame=4;
      QVERIFY(!FigureHold::hold(a,a,o).ok());
      o=good;
      o.blendFrames=FigureHold::MAX_BLEND_FRAMES+1;
      QVERIFY(!FigureHold::hold(a,a,o).ok());
      o=good;
      o.spot=Spot::WhereItIs;
      o.spotFrame=-1;
      QVERIFY(!FigureHold::hold(a,a,o).ok());
      o=good;
      o.other.scale=0.0f;
      QVERIFY(!FigureHold::hold(a,a,o).ok());
      o=good;
      o.held.sideways=std::nanf("");
      QVERIFY(!FigureHold::hold(a,a,o).ok());

      // a figure with no left arm
      AnimFile::Animation noArm=a;
      for(AnimFile::Joint& j : noArm.joints)
        if(j.name=="lForeArm") j.name=QStringLiteral("lSomething");
      o=good;
      const FigureHold::Result r=FigureHold::hold(noArm,a,o);
      QVERIFY(!r.ok());
      QVERIFY(!r.animation.has_value());
      // an AVM model (keys, not a pose in every frame) is refused
      AnimFile::Animation avm=a;
      avm.format=AnimFile::Format::Avm;
      QVERIFY(!FigureHold::hold(avm,a,good).ok());
    }
};

QTEST_GUILESS_MAIN(TestFigureHold)
#include "tst_figurehold.moc"
