/*
 * PinglyMotion - tests of a pose taken back from Aurora (src/aurorapose.*, WP-13)
 *
 * Aurora's Poser answers "pose-get" with its own BVH export: a neutral frame,
 * then the pose twice, Z X Y channels and Second Life joint names. These tests
 * check that the pose is read exactly, lands on the current frame of the open
 * animation with the joint's own channel order, moves the Avatar Position with
 * the hip, and changes nothing when the pose is the same.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animation.h"
#include "aurorapose.h"
#include "bvh.h"
#include "bvhnode.h"
#include "usersettings.h"

#include <QtTest>

#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
  QQuaternion axis(float x,float y,float z,float degrees) { return QQuaternion::fromAxisAndAngle(x,y,z,degrees); }

  // the turn of a node at a frame, channels in order (as the 3D view)
  QQuaternion turn(BVHNode* node,int frame)
  {
    const QVector3D r=node->frameData(frame).rotation();
    QQuaternion q;
    for(int i=0;i<node->numChannels;i++)
    {
      if(node->channelType[i]==BVH_XROT) q=q*axis(1,0,0,r.x());
      else if(node->channelType[i]==BVH_YROT) q=q*axis(0,1,0,r.y());
      else if(node->channelType[i]==BVH_ZROT) q=q*axis(0,0,1,r.z());
    }
    return q.normalized();
  }

  bool same(const QQuaternion& a,const QQuaternion& b)
  {
    return std::fabs(QQuaternion::dotProduct(a.normalized(),b.normalized()))>0.9999f;
  }

  // how far apart two turns are, in degrees
  float degreesBetween(const QQuaternion& a,const QQuaternion& b)
  {
    // the vector part of the difference is exact near zero, where an arc cosine is not
    const QQuaternion d=a.normalized().conjugated()*b.normalized();
    return 2.0f*std::asin(std::min(1.0f,d.vector().length()))*57.2957795f;
  }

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

  // what Aurora's Poser export writes (aurora-viewer ik_edit/poser/bvh.rs), cut to three joints:
  // the hip 2 inches up, the left elbow turned by z 30, x 10, y 20, and a joint no figure has
  const char* AURORA_BVH =
    "HIERARCHY\n"
    "ROOT hip\n{\n  OFFSET 0 0 0\n  CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n"
    "  JOINT mTorso\n  {\n    OFFSET 0 3.4 0\n    CHANNELS 3 Zrotation Xrotation Yrotation\n"
    "    JOINT mElbowLeft\n    {\n      OFFSET 0 5 0\n      CHANNELS 3 Zrotation Xrotation Yrotation\n"
    "      End Site\n      {\n        OFFSET 0 0.1 0\n      }\n    }\n"
    "    JOINT notAJoint\n    {\n      OFFSET 0 1 0\n      CHANNELS 3 Zrotation Xrotation Yrotation\n"
    "      End Site\n      {\n        OFFSET 0 0.1 0\n      }\n    }\n  }\n}\n"
    "MOTION\nFrames: 3\nFrame Time: 1.0\n"
    "0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n"
    "0 2 0 0 0 0 0 0 0 30 10 20 0 0 0\n"
    "0 2 0 0 0 0 0 0 0 30 10 20 0 0 0\n";

  // the owner's test pose "Armtest" (issue 627) as Aurora's Poser saves it with "Also .bvh",
  // cut to the hip and the left arm: only the left shoulder and elbow are turned (the
  // numbers are the ones in the owner's file), every joint has Z X Y channels; the hip
  // is turned too, so that the root's own order is checked as well
  const char* ARMTEST_BVH =
    "HIERARCHY\n"
    "ROOT hip\n{\n  OFFSET 0 0 0\n  CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n"
    "  JOINT mShoulderLeft\n  {\n    OFFSET 3.110237 0 0\n    CHANNELS 3 Zrotation Xrotation Yrotation\n"
    "    JOINT mElbowLeft\n    {\n      OFFSET 9.763780 0 0\n      CHANNELS 3 Zrotation Xrotation Yrotation\n"
    "      End Site\n      {\n        OFFSET 9 0 0\n      }\n    }\n  }\n}\n"
    "MOTION\nFrames: 3\nFrame Time: 1.0\n"
    "0 0 0 0 0 0 0 0 0 0 0 0\n"
    "0 0 0 12 -25 40 -17.556356 0 0 15.831728 20.094999 -0.718565\n"
    "0 0 0 12 -25 40 -17.556356 0 0 15.831728 20.094999 -0.718565\n";
}

class TestAuroraPose : public QObject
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

    void eulerForEveryOrderGivesTheSameTurn()
    {
      using Rotation::Order;
      const QQuaternion q=(axis(0,0,1,35)*axis(1,0,0,-20)*axis(0,1,0,70)).normalized();
      for(Order order : {Order::XYZ,Order::ZYX,Order::XZY,Order::YZX,Order::YXZ,Order::ZXY})
      {
        const QVector3D e=AuroraPose::eulerFor(q,order);
        int axes[3];
        QVERIFY(Rotation::axesOf(order,axes));
        QQuaternion back;
        for(int i=0;i<3;i++)
        {
          const float angle=axes[i]==0 ? e.x() : (axes[i]==1 ? e.y() : e.z());
          back=back*axis(axes[i]==0,axes[i]==1,axes[i]==2,angle);
        }
        QVERIFY2(same(back,q),qPrintable(QString::number(int(order))));
      }
    }

    void readsAurorasPoserExport()
    {
      const AuroraPose::Pose pose=AuroraPose::fromBvh(AURORA_BVH);
      QVERIFY(pose.ok());
      QStringList names;
      for(const AuroraPose::Joint& j : pose.joints) names<<j.slName;
      QCOMPARE(names,(QStringList{"mPelvis","mTorso","mElbowLeft","notAJoint"}));
      QVERIFY(same(pose.joints[2].rotation,axis(0,0,1,30)*axis(1,0,0,10)*axis(0,1,0,20)));
      QVERIFY(same(pose.joints[0].rotation,QQuaternion()));
      QVERIFY(pose.hasHipOffset);
      QCOMPARE(pose.hipOffset,QVector3D(0,2,0));
    }

    void refusesWhatIsNotAPose()
    {
      for(const QByteArray& bad : {QByteArray(),QByteArray("not a bvh"),
                                   QByteArray("HIERARCHY\nROOT hip\n{\n  OFFSET 0 0 0\n  CHANNELS 3 Zrotation Xrotation Yrotation\n"
                                              "  End Site\n  {\n    OFFSET 0 1 0\n  }\n}\nMOTION\nFrames: 1\nFrame Time: 1.0\n0 0 0\n")})
      {
        const AuroraPose::Pose pose=AuroraPose::fromBvh(bad);
        QVERIFY(!pose.ok());
        QCOMPARE(pose.error,QString("Aurora sent a pose PinglyMotion cannot read."));
        QCOMPARE(AuroraPose::apply(m_anim.get(),pose).changed,0);
      }
    }

    void putsThePoseOnTheCurrentFrame()
    {
      m_anim->setFrame(4);
      BVHNode* elbow=find(m_anim.get(),"lForeArm");
      QVERIFY(elbow);
      BVHNode* position=m_anim->getNode(0);
      const QVector3D start=position->frameData(0).position();
      const AuroraPose::Outcome outcome=AuroraPose::apply(m_anim.get(),AuroraPose::fromBvh(AURORA_BVH));
      // the elbow and the Avatar Position; the hip and the torso are as they were; one joint unknown
      QCOMPARE(outcome.changed,2);
      QCOMPARE(outcome.unknown,1);
      QVERIFY(elbow->isKeyframe(4));
      QVERIFY(same(turn(elbow,4),axis(0,0,1,30)*axis(1,0,0,10)*axis(0,1,0,20)));
      QVERIFY(position->isKeyframe(4));
      QCOMPARE(position->frameData(4).position(),start+QVector3D(0,2,0));
      QVERIFY(m_anim->dirty());
      // other frames keep their keys
      QVERIFY(!elbow->isKeyframe(3));
      // the same pose again changes nothing
      const AuroraPose::Outcome again=AuroraPose::apply(m_anim.get(),AuroraPose::fromBvh(AURORA_BVH));
      QCOMPARE(again.changed,0);
      QCOMPARE(AuroraPose::message(again),QString("The pose from Aurora is the same as this frame. Nothing changed."));
      QCOMPARE(AuroraPose::message(outcome),QString("The pose from Aurora is on this frame: 2 joint(s) changed. Undo takes it back."));
    }

    // the loop the owner uses: a pose goes to Aurora, is adjusted there, and comes back
    void aPoseSentToAuroraComesBackTheSame()
    {
      BVHNode* shoulder=find(m_anim.get(),"lShldr");
      BVHNode* knee=find(m_anim.get(),"rShin");
      QVERIFY(shoulder && knee);
      m_anim->setFrame(2);
      m_anim->setRotation(shoulder,15,-40,25);
      m_anim->setRotation(knee,50,0,0);
      const QQuaternion shoulderTurn=turn(shoulder,2);
      const QQuaternion kneeTurn=turn(knee,2);
      // the pose BVH the live link sends has the same shape as the Poser's export
      const QByteArray sent=m_anim->poseBvhText(2).toUtf8();
      BVH otherBvh;
      Animation other(&otherBvh);
      other.setNumberOfFrames(10);
      other.setFrame(6);
      const AuroraPose::Outcome outcome=AuroraPose::apply(&other,AuroraPose::fromBvh(sent));
      QVERIFY(outcome.changed>=2);
      QCOMPARE(outcome.unknown,0);
      QVERIFY(same(turn(find(&other,"lShldr"),6),shoulderTurn));
      QVERIFY(same(turn(find(&other,"rShin"),6),kneeTurn));
    }

    // issue 627: a .bvh saved by Aurora's Poser and opened with File > Open gave a different
    // left arm, because the Z X Y numbers were put on joints with another channel order
    void openedPoserFileKeepsEveryTurn()
    {
      const QByteArray data(ARMTEST_BVH);
      BVH bvh;
      Animation opened(&bvh,"Armtest.bvh",&data);
      BVHNode* shoulder=find(&opened,"lShldr");
      BVHNode* elbow=find(&opened,"lForeArm");
      QVERIFY(shoulder && elbow);
      // the file's turn is R(z) * R(x) * R(y), in the file's channel order
      const QQuaternion elbowTurn=axis(0,0,1,15.831728f)*axis(1,0,0,20.094999f)*axis(0,1,0,-0.718565f);
      const QQuaternion hipTurn=axis(0,0,1,12)*axis(1,0,0,-25)*axis(0,1,0,40);
      for(int frame : {1,2})
      {
        QVERIFY2(degreesBetween(turn(shoulder,frame),axis(0,0,1,-17.556356f))<0.05f,"upper arm");
        const float off=degreesBetween(turn(elbow,frame),elbowTurn);
        QVERIFY2(off<0.05f,qPrintable(QString("forearm off by %1 degrees").arg(off)));
        const float hipOff=degreesBetween(turn(opened.getMotion(),frame),hipTurn);
        QVERIFY2(hipOff<0.05f,qPrintable(QString("hip off by %1 degrees").arg(hipOff)));
      }
      QVERIFY(same(turn(elbow,0),QQuaternion()));
    }
};

QTEST_MAIN(TestAuroraPose)
#include "tst_aurorapose.moc"
