/*
 * PinglyMotion - tests of joints on and off for the live link to Aurora (src/aurorajoints.*, WP-21)
 *
 * Exact answers only: the "pose" message without the joints that are off (and
 * without the hip offset when the Avatar Position is off), the pose BVH and
 * the whole animation with those joints still in every frame, everything else
 * as before, nothing changed in the animation itself, and "Only this limb".
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animation.h"
#include "animfile.h"
#include "aurorajoints.h"
#include "bvh.h"
#include "bvhnode.h"
#include "usersettings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

#include <memory>

namespace
{
  BVHNode* find(Animation* anim,const QString& name)
  {
    for(int i=1;i<400;i++)
    {
      const QString found=anim->getPartName(i);
      if(found.isEmpty()) return nullptr;
      if(found==name) return anim->getNode(i);
    }
    return nullptr;
  }

  // the values of one joint's channels at a frame of a BVH text
  QVector<float> valuesOf(const QString& bvhText,const QString& joint,int frame,bool positions=false)
  {
    const AnimFile::Result read=AnimFile::parseBvh(bvhText.toUtf8());
    if(!read.ok()) return {};
    const AnimFile::Animation& model=*read.animation;
    const int index=model.findJoint(joint);
    if(index<0 || frame>=model.frames) return {};
    const AnimFile::Joint& j=model.joints[size_t(index)];
    QVector<float> values;
    for(int k=0;k<j.channels.size();k++)
      if(AnimFile::isPosition(j.channels[k])==positions)
        values<<model.values[size_t(frame)*size_t(model.valuesPerFrame)+size_t(j.firstValue+k)];
    return values;
  }

  bool allZero(const QVector<float>& values)
  {
    if(values.isEmpty()) return false;
    for(float v : values) if(std::fabs(v)>1e-4f) return false;
    return true;
  }
}

class TestAuroraJoints : public QObject
{
  Q_OBJECT

  private:
    std::unique_ptr<BVH> m_bvh;
    std::unique_ptr<Animation> m_anim;

  private slots:
    void init()
    {
      UserSettings::setJointLimits(false);
      m_bvh.reset(new BVH());
      m_anim.reset(new Animation(m_bvh.get()));
      m_anim->setNumberOfFrames(10);
    }

    void leaveOutDropsTheRotationsOfJointsThatAreOff()
    {
      const QJsonObject pose{{"rotations",QJsonObject{{"lShldr",QJsonArray{0,0,0,1}},{"rShldr",QJsonArray{0,0,0.5,0.866}},{"hip",QJsonArray{0,0,0,1}}}},
                             {"positions",QJsonObject{{"hip",QJsonArray{0,0,0.1}}}}};
      const QJsonObject out=AuroraJoints::leaveOut(pose,{"rShldr"});
      QCOMPARE(out.value("rotations").toObject().keys(),(QStringList{"hip","lShldr"}));
      QCOMPARE(out.value("positions"),pose.value("positions"));
      // the hip's rotation off keeps the hip offset; the Avatar Position off takes the offset away
      const QJsonObject hipOff=AuroraJoints::leaveOut(pose,{"hip"});
      QCOMPARE(hipOff.value("rotations").toObject().keys(),(QStringList{"lShldr","rShldr"}));
      QVERIFY(hipOff.contains("positions"));
      const QJsonObject positionOff=AuroraJoints::leaveOut(pose,{"position"});
      QCOMPARE(positionOff.value("rotations"),pose.value("rotations"));
      QVERIFY(!positionOff.contains("positions"));
      // nothing off: the same message
      QCOMPARE(AuroraJoints::leaveOut(pose,{}),pose);
      QCOMPARE(AuroraJoints::positionTrack(),QString("position"));
    }

    void poseMessageLeavesOutTheJointsThatAreOff()
    {
      BVHNode* shoulder=find(m_anim.get(),"rShldr");
      QVERIFY(shoulder);
      m_anim->setFrame(3);
      m_anim->setRotation(shoulder,10,20,30);
      const QJsonObject all=m_anim->poseQuaternions(3);
      QVERIFY(all.value("rotations").toObject().contains("rShldr"));
      QVERIFY(all.value("rotations").toObject().contains("lShldr"));
      const QJsonObject some=m_anim->poseQuaternions(3,{"lShldr","lForeArm","position"});
      const QJsonObject rotations=some.value("rotations").toObject();
      QVERIFY(!rotations.contains("lShldr"));
      QVERIFY(!rotations.contains("lForeArm"));
      QCOMPARE(rotations.value("rShldr"),all.value("rotations").toObject().value("rShldr"));
      QCOMPARE(rotations.size(),all.value("rotations").toObject().size()-2);
      QVERIFY(!some.contains("positions"));
    }

    void poseBvhKeepsJointsThatAreOffNeutral()
    {
      BVHNode* right=find(m_anim.get(),"rShldr");
      BVHNode* left=find(m_anim.get(),"lShldr");
      QVERIFY(right && left);
      m_anim->setFrame(2);
      m_anim->setRotation(right,15,-40,25);
      m_anim->setRotation(left,-15,40,25);
      const QString all=m_anim->poseBvhText(2);
      const QString some=m_anim->poseBvhText(2,{"lShldr"});
      // frame 0 is neutral in both; the left shoulder that is off stays neutral in frames 1 and 2
      QVERIFY(allZero(valuesOf(some,"lShldr",0)));
      QVERIFY(allZero(valuesOf(some,"lShldr",1)));
      QVERIFY(allZero(valuesOf(some,"lShldr",2)));
      QVERIFY(!allZero(valuesOf(all,"lShldr",2)));
      // the right shoulder is sent as before
      QCOMPARE(valuesOf(some,"rShldr",2),valuesOf(all,"rShldr",2));
      QVERIFY(!allZero(valuesOf(some,"rShldr",2)));
      // nothing off: the same text as before
      QCOMPARE(m_anim->poseBvhText(2,{}),all);
    }

    void avatarPositionOffKeepsTheHipWhereFrameZeroHasIt()
    {
      BVHNode* position=m_anim->getNode(0);
      m_anim->setFrame(4);
      const QVector3D start=position->frameData(0).position();
      m_anim->setPosition(start.x(),start.y()+5,start.z());
      const QString hip=m_anim->getMotion()->name();
      const QString moved=m_anim->poseBvhText(4);
      const QString held=m_anim->poseBvhText(4,{"position"});
      QVERIFY(valuesOf(moved,hip,2,true)!=valuesOf(moved,hip,0,true));
      QCOMPARE(valuesOf(held,hip,2,true),valuesOf(held,hip,0,true));
      QCOMPARE(valuesOf(held,hip,1,true),valuesOf(held,hip,0,true));
    }

    void wholeAnimationKeepsJointsThatAreOffStill()
    {
      BVHNode* forearm=find(m_anim.get(),"rForeArm");
      BVHNode* knee=find(m_anim.get(),"lShin");
      QVERIFY(forearm && knee);
      m_anim->setFrame(5);
      m_anim->setRotation(forearm,0,60,0);
      m_anim->setRotation(knee,45,0,0);
      const QString all=m_anim->animationBvhText();
      const QString some=m_anim->animationBvhText({"rForeArm"});
      const AnimFile::Result read=AnimFile::parseBvh(some.toUtf8());
      QVERIFY(read.ok());
      for(int frame=1;frame<read.animation->frames;frame++)
      {
        QCOMPARE(valuesOf(some,"rForeArm",frame),valuesOf(some,"rForeArm",0));
        QCOMPARE(valuesOf(some,"lShin",frame),valuesOf(all,"lShin",frame));
      }
      QVERIFY(valuesOf(all,"rForeArm",5)!=valuesOf(all,"rForeArm",0));
      QVERIFY(valuesOf(some,"lShin",5)!=valuesOf(some,"lShin",0));
      // the animation itself is not changed: the key is still there
      QVERIFY(forearm->isKeyframe(5));
      QCOMPARE(m_anim->animationBvhText(),all);
    }

    void holdStillLeavesShortOrBrokenModelsAlone()
    {
      AnimFile::Animation empty;
      AuroraJoints::holdStill(empty,{"hip"});
      QCOMPARE(empty.values.size(),size_t(0));
      // fewer values than the frames need: nothing is touched
      AnimFile::Animation shortModel=*AnimFile::parseBvh(m_anim->poseBvhText(0).toUtf8()).animation;
      shortModel.values.resize(shortModel.values.size()-1);
      const std::vector<float> before=shortModel.values;
      AuroraJoints::holdStill(shortModel,{"lShldr"});
      QVERIFY(shortModel.values==before);
    }

    void onlyThisLimbIsTheJointAndTheJointsBelowIt()
    {
      BVHNode* collar=find(m_anim.get(),"rCollar");
      QVERIFY(collar);
      const QStringList arm=AuroraJoints::limb(collar);
      QCOMPARE(arm.first(),QString("rCollar"));
      for(const char* name : {"rShldr","rForeArm","rHand"})
        QVERIFY2(arm.contains(name),name);
      for(const char* name : {"lShldr","lHand","chest","hip","Site"})
        QVERIFY2(!arm.contains(name),name);
      // a joint at the end of a limb is a limb of its own
      BVHNode* forearm=find(m_anim.get(),"rForeArm");
      QVERIFY(AuroraJoints::limb(forearm).contains("rHand"));
      QVERIFY(!AuroraJoints::limb(forearm).contains("rShldr"));
      // the hip holds every joint, the Avatar Position only itself
      const QStringList hip=AuroraJoints::limb(m_anim->getMotion());
      QVERIFY(hip.contains("lFoot") && hip.contains("rHand") && hip.contains("head"));
      QVERIFY(!hip.contains("position"));
      QCOMPARE(AuroraJoints::limb(m_anim->getNode(0)),QStringList{"position"});
      QVERIFY(AuroraJoints::limb(nullptr).isEmpty());
    }
};

QTEST_MAIN(TestAuroraJoints)
#include "tst_aurorajoints.moc"
