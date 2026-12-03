/*
 * PinglyMotion - tests of foot lock on the open animation (src/footlockopen.*, WP-12)
 *
 * Edit > Keep the feet still must give exactly what the import's foot lock
 * gives (FootLock::lockFeet() from frame 2 on), change only the legs and only
 * around the contacts, keep every key outside that stretch as it was, be one
 * step for Undo, and say what it did.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "animation.h"
#include "bvh.h"
#include "constants.h"
#include "footlock.h"
#include "footlockopen.h"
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

  bool legJoint(const QString& name)
  {
    return name=="lThigh" || name=="lShin" || name=="lFoot" || name=="rThigh" || name=="rShin" || name=="rFoot";
  }

  // the largest difference of one value between two animations, frame by frame,
  // for the joints that pick() says yes to
  float largestDifference(const AnimFile::Animation& a,const AnimFile::Animation& b,bool legs)
  {
    float most=0.0f;
    for(int j=0;j<a.joints.size();j++)
    {
      if(legJoint(a.joints[j].name)!=legs) continue;
      for(int f=0;f<a.frames;f++)
        for(int k=0;k<a.joints[j].channels.size();k++)
        {
          const size_t i=size_t(f)*size_t(a.valuesPerFrame)+size_t(a.joints[j].firstValue+k);
          most=std::max(most,std::fabs(a.values[i]-b.values[i]));
        }
    }
    return most;
  }

  // an open animation of a test motion, as File > Open makes it
  struct Open
  {
    BVH bvh;
    std::unique_ptr<Animation> anim;
    explicit Open(const QString& file)
    {
      anim.reset(new Animation(&bvh,QStringLiteral(PINGLYMOTION_MOTIONS)+"/"+file));
      Constants::setNumParts(BVH::countNodes(anim->getMotion())+1);
      anim->setDirty(false);
    }
    AnimFile::Animation model() { return bvh.snapshot(anim.get(),AnimFile::Format::Bvh); }
  };

  // a tiny clip for mergeKeys(): a root with position and turn, and one joint
  // with three turn channels in Z X Y order, 40 frames
  AnimFile::Animation tiny()
  {
    using AnimFile::Channel;
    AnimFile::Animation a;
    AnimFile::Joint root;
    root.name="hip";
    root.kind=AnimFile::JointKind::Root;
    root.channels={Channel::XPosition,Channel::YPosition,Channel::ZPosition,Channel::ZRotation,Channel::XRotation,Channel::YRotation};
    root.firstValue=0;
    AnimFile::Joint leg;
    leg.name="lThigh";
    leg.parent=0;
    leg.depth=1;
    leg.channels={Channel::ZRotation,Channel::XRotation,Channel::YRotation};
    leg.firstValue=6;
    a.joints={root,leg};
    a.frames=40;
    a.frameTime=1.0/30.0;
    a.valuesPerFrame=9;
    a.values.assign(size_t(a.frames)*9,0.0f);
    for(int f=0;f<a.frames;f++) a.values[size_t(f)*9+7]=float(f);   // the leg's X turn: the frame number
    return a;
  }
}

class TestFootLockOpen : public QObject
{
  Q_OBJECT

  private slots:
    void mergeKeysOnlyTouchesTheChangedStretch()
    {
      const AnimFile::Animation before=tiny();
      AnimFile::Animation after=before;
      // frames 12 to 15 of the leg turn differently (Z 5, X 50, Y -5)
      for(int f=12;f<=15;f++)
      {
        after.values[size_t(f)*9+6]=5.0f;
        after.values[size_t(f)*9+7]=50.0f;
        after.values[size_t(f)*9+8]=-5.0f;
      }
      QList<QMap<int,FrameData>> keys{{},{},{}};
      keys[0].insert(0,FrameData(0,QVector3D(1,2,3),QVector3D()));
      keys[1].insert(0,FrameData(0,QVector3D(),QVector3D()));
      for(int f : {0,10,20,39})
      {
        FrameData key(f,QVector3D(),QVector3D(float(f),0,0));
        key.setEaseIn(true);
        keys[2].insert(f,key);
      }
      QList<int> changed;
      const QList<QMap<int,FrameData>> out=FootLockOpen::mergeKeys(keys,before,after,&changed);
      QCOMPARE(changed,QList<int>{1});
      QCOMPARE(out[0],keys[0]);
      QCOMPARE(out[1],keys[1]);
      // every frame from the key before (10) to the key after (20) is a key with the new turn
      for(int f=10;f<=20;f++)
      {
        QVERIFY2(out[2].contains(f),qPrintable(QString::number(f)));
        const QVector3D expected=(f>=12 && f<=15) ? QVector3D(50.0f,-5.0f,5.0f) : QVector3D(float(f),0.0f,0.0f);
        QCOMPARE(out[2].value(f).rotation(),expected);
      }
      // the keys outside it are the same keys, easing included, and nothing else was added
      QCOMPARE(out[2].value(0),keys[2].value(0));
      QCOMPARE(out[2].value(39),keys[2].value(39));
      QVERIFY(out[2].value(10).easeIn());
      QCOMPARE(out[2].size(),2+11);
    }

    void mergeKeysWithNoChangeOrWrongSizesKeepsTheKeys()
    {
      const AnimFile::Animation a=tiny();
      QList<QMap<int,FrameData>> keys{{},{},{}};
      keys[2].insert(0,FrameData(0,QVector3D(),QVector3D()));
      QList<int> changed{7};
      QCOMPARE(FootLockOpen::mergeKeys(keys,a,a,&changed),keys);
      QVERIFY(changed.isEmpty());
      AnimFile::Animation shorter=a;
      shorter.frames=39;
      shorter.values.resize(size_t(39)*9);
      QCOMPARE(FootLockOpen::mergeKeys(keys,a,shorter,&changed),keys);
      QCOMPARE(FootLockOpen::mergeKeys(keys.mid(0,2),a,a,&changed),keys.mid(0,2));
    }

    void theWalkGetsExactlyTheImportLock()
    {
      Open open(QStringLiteral("cmu_02_01_walk.bvh"));
      const AnimFile::Animation before=open.model();
      FootLock::Options options;
      options.limits=slLimits();
      options.firstFrame=1;
      const MotionCleanup::Result expected=FootLock::lockFeet(before,options);
      QVERIFY(expected.ok());
      const FootLock::Contacts contacts=FootLock::findContacts(before,options);
      QVERIFY(contacts.left.size()+contacts.right.size()>0);

      const FootLockOpen::Outcome outcome=FootLockOpen::apply(open.bvh,open.anim.get(),options.limits);
      QVERIFY(outcome.ok());
      QCOMPARE(outcome.contacts,int(contacts.left.size()+contacts.right.size()));
      QVERIFY(outcome.changed());
      for(int j : outcome.joints) QVERIFY2(legJoint(before.joints[j].name),qPrintable(before.joints[j].name));
      QVERIFY(open.anim->dirty());

      const AnimFile::Animation after=open.model();
      QCOMPARE(after.frames,before.frames);
      // the legs are the import's lock on every frame, the rest did not move at all
      QVERIFY(largestDifference(after,*expected.animation,true)<1e-3f);
      QCOMPARE(largestDifference(after,before,false),0.0f);
      // frame 1 (the start pose) is kept
      for(int k=0;k<before.valuesPerFrame;k++) QCOMPARE(after.values[size_t(k)],before.values[size_t(k)]);
    }

    void undoTakesItBackInOneStep()
    {
      Open open(QStringLiteral("cmu_02_01_walk.bvh"));
      QAction undoAction{QStringLiteral("Undo")};
      QAction redoAction{QStringLiteral("Redo")};
      UndoController undo{&undoAction,&redoAction};
      undo.setAnimation(open.anim.get());
      QCoreApplication::processEvents();
      const Animation::Snapshot start=open.anim->snapshot();

      const FootLockOpen::Outcome outcome=FootLockOpen::apply(open.bvh,open.anim.get(),slLimits());
      QVERIFY(outcome.changed());
      QCoreApplication::processEvents();
      const Animation::Snapshot locked=open.anim->snapshot();
      QVERIFY(locked!=start);
      QVERIFY(undo.undo());
      QVERIFY(open.anim->snapshot()==start);
      QVERIFY(undo.redo());
      QVERIFY(open.anim->snapshot()==locked);
    }

    void aFigureStandingStillChangesNothing()
    {
      // a new animation stands still: both feet are planted all the time and already held
      BVH bvh;
      Animation anim(&bvh);
      Constants::setNumParts(BVH::countNodes(anim.getMotion())+1);
      anim.setNumberOfFrames(40);
      anim.setDirty(false);
      const Animation::Snapshot start=anim.snapshot();
      const FootLockOpen::Outcome outcome=FootLockOpen::apply(bvh,&anim,slLimits());
      QVERIFY(outcome.ok());
      QVERIFY(outcome.contacts>0);
      QVERIFY(!outcome.changed());
      QVERIFY(anim.snapshot()==start);
      QVERIFY(!anim.dirty());
    }

    void tooShortOrNothingOpenIsRefused()
    {
      BVH bvh;
      Animation anim(&bvh);
      Constants::setNumParts(BVH::countNodes(anim.getMotion())+1);
      anim.setNumberOfFrames(2);
      anim.setDirty(false);
      const FootLockOpen::Outcome outcome=FootLockOpen::apply(bvh,&anim,FootLock::LimitTable());
      QVERIFY(!outcome.ok());
      QVERIFY(!anim.dirty());
      QVERIFY(!FootLockOpen::apply(bvh,nullptr,FootLock::LimitTable()).ok());
    }

    void theStatusLineSaysWhatHappened()
    {
      FootLockOpen::Outcome o;
      QCOMPARE(FootLockOpen::message(o),QStringLiteral("No foot stands still on the floor here, so nothing changed."));
      o.contacts=3;
      QCOMPARE(FootLockOpen::message(o),QStringLiteral("The feet already stand still. Nothing changed."));
      o.joints={4};
      QCOMPARE(FootLockOpen::message(o),QStringLiteral("The feet stand still now in 3 place(s). Undo takes it back."));
      o.error=QStringLiteral("The legs were not found.");
      QCOMPARE(FootLockOpen::message(o),QStringLiteral("The feet could not be kept still: The legs were not found."));
    }
};

QTEST_MAIN(TestFootLockOpen)
#include "tst_footlockopen.moc"
