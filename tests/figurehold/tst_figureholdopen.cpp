/*
 * PinglyMotion - tests of the hand hold on the two open figures of the scene
 * (src/figureholdopen.*, WP-19)
 *
 * The hold on open animations must give what FigureHold::hold() gives on the
 * program's skeletons, change only the held arm, never touch the other
 * figure, be one step for Undo, and say what it did.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "animation.h"
#include "bvh.h"
#include "constants.h"
#include "figurehold.h"
#include "figureholdopen.h"
#include "figures.h"
#include "footlock.h"
#include "undohistory.h"

#include <QAction>
#include <QFile>
#include <QtTest>

#include <cmath>
#include <memory>

namespace
{
  FootLock::LimitTable slLimits()
  {
    QFile file(QStringLiteral(PINGLYMOTION_DATA)+"/SL.lim");
    if(!file.open(QIODevice::ReadOnly)) qFatal("cannot open SL.lim");
    return FootLock::parseLimits(file.readAll());
  }

  // two figures in one scene, as File > Add a second figure makes them
  struct Scene
  {
    BVH bvh;
    std::unique_ptr<Animation> first;
    std::unique_ptr<Animation> second;
    Scene(const QString& one,const QString& two)
    {
      first.reset(new Animation(&bvh,QStringLiteral(PINGLYMOTION_MOTIONS)+"/"+one));
      Constants::setNumParts(BVH::countNodes(first->getMotion())+1);
      second.reset(new Animation(&bvh,QStringLiteral(PINGLYMOTION_MOTIONS)+"/"+two));
      first->setDirty(false);
      second->setDirty(false);
    }
    AnimFile::Animation model(Animation* anim) { return bvh.snapshot(anim,AnimFile::Format::Bvh); }

    // the left hand of the first figure on the right forearm of the second one, standing side by side
    FigureHold::Options options()
    {
      FigureHold::Options o;
      o.hand=FigureHold::Hand::Left;
      o.target=QStringLiteral("rForeArm");
      o.held=FigureHoldOpen::placementOf(first.get(),FigureSpec::placeOffset(0));
      o.other=FigureHoldOpen::placementOf(second.get(),FigureSpec::placeOffset(1));
      o.limits=slLimits();
      return o;
    }
  };

  bool leftArm(const QString& name) { return name=="lShldr" || name=="lForeArm" || name=="lHand"; }
}

class TestFigureHoldOpen : public QObject
{
  Q_OBJECT

  private slots:
    void theProgramSkeletonsAreRead()
    {
      const AnimFile::Animation& female=FigureHoldOpen::programSkeleton(false);
      const AnimFile::Animation& male=FigureHoldOpen::programSkeleton(true);
      QVERIFY(female.findJoint("lForeArm")>0);
      QVERIFY(male.findJoint("lForeArm")>0);
      // a file brings its own bone lengths (the CMU walk is a smaller body);
      // the 3D view draws every figure with the program's skeleton
      const auto length=[](const AnimFile::Animation& a,const char* joint)
      {
        const AnimFile::Joint& j=a.joints[a.findJoint(joint)];
        return std::sqrt(j.offset[0]*j.offset[0]+j.offset[1]*j.offset[1]+j.offset[2]*j.offset[2]);
      };
      QFile file(QStringLiteral(PINGLYMOTION_MOTIONS)+"/cmu_02_01_walk.bvh");
      QVERIFY(file.open(QIODevice::ReadOnly));
      AnimFile::Animation walk=*AnimFile::parseBvh(file.readAll()).animation;
      QVERIFY(std::fabs(length(walk,"lForeArm")-length(female,"lForeArm"))>0.1);
      FigureHoldOpen::useBoneLengths(walk,female);
      QCOMPARE(length(walk,"lForeArm"),length(female,"lForeArm"));
    }

    void boneLengthsComeFromTheSkeletonByName()
    {
      AnimFile::Animation model;
      AnimFile::Joint root;
      root.name="hip";
      root.kind=AnimFile::JointKind::Root;
      root.offset[1]=99.0;
      AnimFile::Joint arm;
      arm.name="lForeArm";
      arm.parent=0;
      arm.offset[0]=1.0;
      AnimFile::Joint odd;
      odd.name="oddJoint";
      odd.parent=0;
      odd.offset[2]=7.0;
      model.joints={root,arm,odd};
      const AnimFile::Animation& female=FigureHoldOpen::programSkeleton(false);
      FigureHoldOpen::useBoneLengths(model,female);
      const AnimFile::Joint& wanted=female.joints[female.findJoint("lForeArm")];
      for(int k=0;k<3;k++) QCOMPARE(model.joints[1].offset[k],wanted.offset[k]);
      QCOMPARE(model.joints[0].offset[1],99.0);   // the root keeps its own
      QCOMPARE(model.joints[2].offset[2],7.0);    // a joint the skeleton does not have keeps its own
    }

    void placementIsTheFiguresPlaceScaleAndLift()
    {
      Scene scene("mesh2motion/m2m_dance-simple.bvh","cmu_02_01_walk.bvh");
      scene.second->setAvatarScale(1.2f);
      const FigureHold::Placement p=FigureHoldOpen::placementOf(scene.second.get(),FigureSpec::placeOffset(1),0.5f);
      QCOMPARE(p.sideways,FigureSpec::spacingUnits);
      QCOMPARE(p.scale,1.2f);
      QCOMPARE(p.lift,scene.second->standingLift()+0.5f);
      const FigureHold::Placement none=FigureHoldOpen::placementOf(nullptr,3.0f);
      QCOMPARE(none.sideways,3.0f);
      QCOMPARE(none.scale,1.0f);
    }

    void onlyTheHeldArmChangesAsTheHoldSays()
    {
      Scene scene("mesh2motion/m2m_dance-simple.bvh","cmu_02_01_walk.bvh");
      const AnimFile::Animation before=scene.model(scene.first.get());
      const AnimFile::Animation otherBefore=scene.model(scene.second.get());
      const FigureHold::Options o=scene.options();

      // what the hold gives on the program's skeletons
      AnimFile::Animation held=before;
      AnimFile::Animation other=otherBefore;
      FigureHoldOpen::useBoneLengths(held,FigureHoldOpen::programSkeleton(scene.first->getFigureType()==Animation::FIGURE_MALE));
      FigureHoldOpen::useBoneLengths(other,FigureHoldOpen::programSkeleton(scene.second->getFigureType()==Animation::FIGURE_MALE));
      const FigureHold::Result expected=FigureHold::hold(held,other,o);
      QVERIFY2(expected.ok(),qPrintable(expected.error));

      const FigureHoldOpen::Outcome outcome=FigureHoldOpen::apply(scene.bvh,scene.first.get(),scene.second.get(),o);
      QVERIFY2(outcome.ok(),qPrintable(outcome.error));
      QVERIFY(outcome.changed());
      QCOMPARE(outcome.held,expected.held);
      QCOMPARE(outcome.outOfReach,expected.outOfReach);
      for(int j : outcome.joints) QVERIFY2(leftArm(before.joints[j].name),qPrintable(before.joints[j].name));
      QVERIFY(scene.first->dirty());

      // the left arm has the hold's turns on every frame, every other value stayed
      const AnimFile::Animation after=scene.model(scene.first.get());
      QCOMPARE(after.frames,before.frames);
      for(int j=0;j<before.joints.size();j++)
      {
        const AnimFile::Joint& joint=before.joints[j];
        for(int f=0;f<before.frames;f++)
          for(int k=0;k<joint.channels.size();k++)
          {
            const float now=after.value(f,joint.firstValue+k);
            const float want=leftArm(joint.name) ? expected.animation->value(f,joint.firstValue+k) : before.value(f,joint.firstValue+k);
            QVERIFY2(std::fabs(now-want)<1e-3f,qPrintable(QStringLiteral("%1 frame %2").arg(joint.name).arg(f)));
          }
      }
      // the other figure is never changed
      QVERIFY(!scene.second->dirty());
      QVERIFY(scene.model(scene.second.get()).values==otherBefore.values);
    }

    void undoTakesItBackInOneStep()
    {
      Scene scene("mesh2motion/m2m_dance-simple.bvh","cmu_02_01_walk.bvh");
      QAction undoAction{QStringLiteral("Undo")};
      QAction redoAction{QStringLiteral("Redo")};
      UndoController undo{&undoAction,&redoAction};
      undo.setAnimation(scene.first.get());
      QCoreApplication::processEvents();
      const Animation::Snapshot start=scene.first->snapshot();

      const FigureHoldOpen::Outcome outcome=FigureHoldOpen::apply(scene.bvh,scene.first.get(),scene.second.get(),scene.options());
      QVERIFY(outcome.changed());
      QCoreApplication::processEvents();
      const Animation::Snapshot held=scene.first->snapshot();
      QVERIFY(held!=start);
      QVERIFY(undo.undo());
      QVERIFY(scene.first->snapshot()==start);
      QVERIFY(undo.redo());
      QVERIFY(scene.first->snapshot()==held);
    }

    void withoutTwoFiguresOrWithABadTargetNothingChanges()
    {
      Scene scene("mesh2motion/m2m_dance-simple.bvh","cmu_02_01_walk.bvh");
      const Animation::Snapshot start=scene.first->snapshot();
      FigureHold::Options o=scene.options();
      QVERIFY(!FigureHoldOpen::apply(scene.bvh,scene.first.get(),nullptr,o).ok());
      QVERIFY(!FigureHoldOpen::apply(scene.bvh,scene.first.get(),scene.first.get(),o).ok());
      o.target=QStringLiteral("tail");
      const FigureHoldOpen::Outcome bad=FigureHoldOpen::apply(scene.bvh,scene.first.get(),scene.second.get(),o);
      QVERIFY(!bad.ok());
      QVERIFY(!bad.changed());
      QVERIFY(scene.first->snapshot()==start);
      QVERIFY(!scene.first->dirty());
    }

    void theStatusLineSaysWhatHappened()
    {
      FigureHoldOpen::Outcome o;
      QCOMPARE(FigureHoldOpen::message(o),QStringLiteral("The hand is already there. Nothing changed."));
      o.joints={5};
      o.held=12;
      QCOMPARE(FigureHoldOpen::message(o),QStringLiteral("The hand holds on in 12 frame(s). Undo takes it back."));
      o.outOfReach=3;
      QCOMPARE(FigureHoldOpen::message(o),
               QStringLiteral("The hand holds on in 12 frame(s), but 3 are out of reach: move the figures closer. Undo takes it back."));
      o.error=QStringLiteral("The scene needs two figures.");
      QCOMPARE(FigureHoldOpen::message(o),QStringLiteral("The hand could not be held: The scene needs two figures."));
    }
};

QTEST_MAIN(TestFigureHoldOpen)
#include "tst_figureholdopen.moc"
