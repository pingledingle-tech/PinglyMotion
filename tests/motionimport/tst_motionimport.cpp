/*
 * PinglyMotion - import of motion made by another program (src/motionimport.*,
 * WP-02 task F1, issue #18)
 *
 * The fixtures are our own generated files (tools/gen_smpl22_bvh.py and
 * tools/gen_soma77_bvh.py): the joint names and tree of MoMask's SMPL 22 and
 * Kimodo's SOMA 77 skeletons with our own offsets and a 45 degree bend of the
 * left elbow from frame 10 on. The test changes them in memory (hip travel)
 * for the clean-up steps. No motion made by any model is used.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "animfile.h"
#include "floorfit.h"
#include "motioncleanup.h"
#include "motionimport.h"

#include <QFile>
#include <QtTest>

#include <cmath>

using AnimFile::Animation;
using AnimFile::Channel;

namespace
{
  QByteArray read(const QString& path)
  {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) qFatal("cannot open %s",qPrintable(path));
    return file.readAll();
  }

  Animation parse(const QByteArray& bytes)
  {
    const AnimFile::Result r=AnimFile::parseBvh(bytes);
    if(!r.ok()) qFatal("does not parse: %s",qPrintable(r.error));
    return *r.animation;
  }

  QByteArray momaskBytes() { return read(QStringLiteral(PINGLYMOTION_TEST_SOURCE "/retargetsmpl/smpl22_momask.bvh")); }
  QByteArray somaBytes() { return read(QStringLiteral(PINGLYMOTION_TEST_SOURCE "/retargetsoma/soma77_kimodo.bvh")); }
  Animation slSkeleton() { return parse(read(QStringLiteral(PINGLYMOTION_LEGACY_DATA "/SLFemale.bvh"))); }

  QQuaternion localTurn(const Animation& a,int joint,int frame)
  {
    const AnimFile::Joint& j=a.joints[joint];
    QQuaternion q;
    for(int c=0;c<j.channels.size();c++)
    {
      const float v=a.value(frame,j.firstValue+c);
      if(j.channels[c]==Channel::XRotation) q=q*QQuaternion::fromAxisAndAngle(1,0,0,v);
      else if(j.channels[c]==Channel::YRotation) q=q*QQuaternion::fromAxisAndAngle(0,1,0,v);
      else if(j.channels[c]==Channel::ZRotation) q=q*QQuaternion::fromAxisAndAngle(0,0,1,v);
    }
    return q.normalized();
  }

  float angleOf(const QQuaternion& q)
  {
    const QQuaternion n=q.normalized();
    return 2.0f*std::atan2(n.vector().length(),std::fabs(n.scalar()))*180.0f/3.14159265f;
  }

  // the MoMask fixture with the hip walking 0.8 m forward (Z) and 0.2 m sideways (X)
  QByteArray travelling()
  {
    Animation a=parse(momaskBytes());
    const AnimFile::Joint& root=a.joints[0];
    for(int f=0;f<a.frames;f++)
    {
      const float t=float(f)/float(a.frames-1);
      for(int c=0;c<root.channels.size();c++)
      {
        float& v=a.values[size_t(f)*a.valuesPerFrame+root.firstValue+c];
        if(root.channels[c]==Channel::ZPosition) v+=0.8f*t;
        else if(root.channels[c]==Channel::XPosition) v+=0.2f*t;
      }
    }
    return AnimFile::write(a);
  }

  MotionImport::Options allOff()
  {
    MotionImport::Options o;
    o.resample=false;
    o.startPose=false;
    o.floor=false;
    return o;
  }
}

class TestMotionImport : public QObject
{
  Q_OBJECT

  private slots:
    void smplWithDefaults();
    void somaListsWhatIsLeftOut();
    void nothingChosenKeepsTheTiming();
    void inPlaceStopsTheTravel();
    void loopSeamMatchesEndAndStart();
    void footLockRuns();
    void floorPutsTheBodyOnTheFloor();
    void ownStartPoseIsKept();
    void badFilesGiveAReason();
    void resultSurvivesAWriteAndRead();
};

void TestMotionImport::smplWithDefaults()
{
  const MotionImport::Result r=MotionImport::convert(momaskBytes(),slSkeleton());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.known,Retarget::KnownSkeleton::Smpl22);
  QVERIFY(!r.direct);
  QCOMPARE(r.sourceFrames,20);
  QVERIFY(std::fabs(r.sourceFps-20.0)<1e-3);
  QCOMPARE(r.sourceJoints,22);
  QVERIFY2(r.matched>=19,qPrintable(QString::number(r.matched)));
  QCOMPARE(r.steps,QStringList({"resample","start_pose","floor"}));

  const Animation& a=*r.animation;
  QVERIFY(std::fabs(a.frameTime-1.0/30.0)<1e-4);
  // 0.95 s of motion within one frame, plus the start pose
  const double length=(a.frames-2)*a.frameTime;
  QVERIFY2(std::fabs(length-0.95)<=1.0/30.0+1e-6,qPrintable(QString::number(length)));
  // frame 1 is the rest pose: no turn on any joint
  for(int j=0;j<a.joints.size();j++)
    QVERIFY2(angleOf(localTurn(a,j,0))<0.01f,qPrintable(a.joints[j].name));
  // the 45 degree bend of the source left elbow arrives on lForeArm, and nothing on the right
  const int elbow=a.findJoint("lForeArm");
  const int other=a.findJoint("rForeArm");
  QVERIFY(elbow>=0 && other>=0);
  const float bend=angleOf(localTurn(a,elbow,1).conjugated()*localTurn(a,elbow,a.frames-1));
  QVERIFY2(std::fabs(bend-45.0f)<1.0f,qPrintable(QString::number(bend)));
  QVERIFY(angleOf(localTurn(a,other,1).conjugated()*localTurn(a,other,a.frames-1))<0.05f);
}

void TestMotionImport::somaListsWhatIsLeftOut()
{
  const MotionImport::Result r=MotionImport::convert(somaBytes(),slSkeleton());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.known,Retarget::KnownSkeleton::Soma77);
  QVERIFY(r.matched>=19);
  // joints that have no Second Life joint are left out and named, not refused
  QVERIFY(!r.ignored.isEmpty());
  QCOMPARE(r.matched+r.ignored.size(),r.sourceJoints);
  QVERIFY(std::fabs(r.sourceFps-30.0)<1e-2);
}

void TestMotionImport::nothingChosenKeepsTheTiming()
{
  const MotionImport::Result r=MotionImport::convert(momaskBytes(),slSkeleton(),allOff());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.steps.isEmpty());
  QCOMPARE(r.animation->frames,20);
  QVERIFY(std::fabs(r.animation->frameTime-0.05)<1e-6);
}

void TestMotionImport::inPlaceStopsTheTravel()
{
  MotionImport::Options travel;   // the defaults: resample and start pose
  const MotionImport::Result moved=MotionImport::convert(travelling(),slSkeleton(),travel);
  QVERIFY2(moved.ok(),qPrintable(moved.error));
  MotionImport::Options still=travel;
  still.inPlace=true;
  const MotionImport::Result r=MotionImport::convert(travelling(),slSkeleton(),still);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"resample","in_place","start_pose","floor"}));

  const Animation& m=*moved.animation;
  const Animation& a=*r.animation;
  const int last=a.frames-1;
  // without in_place the hip travels; with it the last frame stands where frame 2 does
  QVERIFY(std::fabs(m.position(0,last).z()-m.position(0,1).z())>1.0f);
  QVERIFY2(std::fabs(a.position(0,last).x()-a.position(0,1).x())<0.01f,qPrintable(QString::number(a.position(0,last).x()-a.position(0,1).x())));
  QVERIFY2(std::fabs(a.position(0,last).z()-a.position(0,1).z())<0.01f,qPrintable(QString::number(a.position(0,last).z()-a.position(0,1).z())));
  // the height is not changed
  for(int f=1;f<a.frames;f++) QVERIFY(std::fabs(a.position(0,f).y()-m.position(0,f).y())<0.001f);
}

void TestMotionImport::loopSeamMatchesEndAndStart()
{
  MotionImport::Options o;
  o.loopSeam=true;
  const MotionImport::Result r=MotionImport::convert(momaskBytes(),slSkeleton(),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"resample","loop_seam","start_pose","floor"}));
  const Animation& a=*r.animation;
  for(int j=0;j<a.joints.size();j++)
  {
    if(a.joints[j].kind==AnimFile::JointKind::EndSite) continue;
    const float seam=angleOf(localTurn(a,j,1).conjugated()*localTurn(a,j,a.frames-1));
    QVERIFY2(seam<0.5f,qPrintable(QString("%1 %2").arg(a.joints[j].name).arg(seam)));
  }
}

void TestMotionImport::footLockRuns()
{
  MotionImport::Options o;
  o.footLock=true;
  const MotionImport::Result r=MotionImport::convert(momaskBytes(),slSkeleton(),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"resample","foot_lock","start_pose","floor"}));
}

void TestMotionImport::floorPutsTheBodyOnTheFloor()
{
  // the source's first frame stands at Second Life's standing height after the
  // retarget; the floor step moves the played frames so the body touches the
  // floor of frame 1, by one amount, and changes nothing else
  MotionImport::Options off;
  off.floor=false;
  const MotionImport::Result raw=MotionImport::convert(somaBytes(),slSkeleton(),off);
  QVERIFY2(raw.ok(),qPrintable(raw.error));
  QCOMPARE(raw.steps,QStringList({"resample","start_pose"}));
  const MotionImport::Result r=MotionImport::convert(somaBytes(),slSkeleton());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"resample","start_pose","floor"}));
  const FloorFit::Measure m=FloorFit::measure(*r.animation);
  QVERIFY2(m.ok(),qPrintable(m.error));
  QVERIFY2(std::fabs(m.gap)<1e-3,qPrintable(QString::number(m.gap)));
  const double gap=FloorFit::measure(*raw.animation).gap;
  const Animation& a=*raw.animation;
  const Animation& b=*r.animation;
  QCOMPARE(b.frames,a.frames);
  for(int f=0;f<a.frames;f++)
  {
    const QVector3D pa=a.position(0,f),pb=b.position(0,f);
    QVERIFY(std::fabs(pa.x()-pb.x())<1e-4f && std::fabs(pa.z()-pb.z())<1e-4f);
    QVERIFY2(std::fabs(pb.y()-(f==0 ? pa.y() : pa.y()-float(gap)))<1e-3f,qPrintable(QString::number(f)));
  }
}

void TestMotionImport::ownStartPoseIsKept()
{
  // a file that already starts with a start pose (one PinglyMotion made, here
  // the import of the SOMA fixture with the hip walking forward): importing it
  // again with in_place and loop_seam works on the motion only, so the loop
  // eases into the first played frame, not into the standing start pose, and
  // the file's own start pose comes back as it was, with no extra frame
  const MotionImport::Result first=MotionImport::convert(travelling(),slSkeleton());
  QVERIFY2(first.ok(),qPrintable(first.error));
  const Animation& src=*first.animation;
  QVERIFY(MotionCleanup::hasStartPose(src));
  MotionImport::Options o;
  o.inPlace=true;
  o.loopSeam=true;
  const MotionImport::Result r=MotionImport::convert(AnimFile::write(src),slSkeleton(),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"own_start_pose","resample","in_place","loop_seam","start_pose","floor"}));
  const Animation& a=*r.animation;
  QCOMPARE(a.frames,src.frames);
  // frame 1 is the file's own start pose: every turn zero, the hip where it stood
  for(int j=0;j<a.joints.size();j++)
  {
    if(a.joints[j].kind==AnimFile::JointKind::EndSite) continue;
    QVERIFY2(angleOf(localTurn(a,j,0))<0.01f,qPrintable(a.joints[j].name));
  }
  QVERIFY2(std::fabs(a.position(0,0).y()-src.position(0,0).y())<1e-3f,qPrintable(QString::number(a.position(0,0).y())));
  // the loop ends in the first played frame, not in the start pose
  for(int j=0;j<a.joints.size();j++)
  {
    if(a.joints[j].kind==AnimFile::JointKind::EndSite) continue;
    const float seam=angleOf(localTurn(a,j,1).conjugated()*localTurn(a,j,a.frames-1));
    QVERIFY2(seam<0.5f,qPrintable(QString("%1 %2").arg(a.joints[j].name).arg(seam)));
  }
  QVERIFY2(std::fabs(a.position(0,a.frames-1).z()-a.position(0,1).z())<0.01f,
           qPrintable(QString::number(a.position(0,a.frames-1).z()-a.position(0,1).z())));
  // the first import (a file without a Second Life start pose) did not do this
  QVERIFY(!first.steps.contains(QStringLiteral("own_start_pose")));
}

void TestMotionImport::badFilesGiveAReason()
{
  for(const QByteArray& bytes : {QByteArray(),QByteArray("not a bvh"),QByteArray("HIERARCHY\nROOT x\n{\n")})
  {
    const MotionImport::Result r=MotionImport::convert(bytes,slSkeleton());
    QVERIFY(!r.ok());
    QVERIFY(!r.error.isEmpty());
  }
  // a skeleton with nothing human about it cannot be matched
  const QByteArray box("HIERARCHY\nROOT box\n{\n OFFSET 0 0 0\n CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation\n"
                       " End Site\n {\n  OFFSET 0 1 0\n }\n}\nMOTION\nFrames: 2\nFrame Time: 0.033333\n0 0 0 0 0 0\n0 0 0 0 0 0\n");
  const MotionImport::Result r=MotionImport::convert(box,slSkeleton());
  QVERIFY(!r.ok());
  QVERIFY(!r.error.isEmpty());
  QCOMPARE(r.sourceJoints,1);
}

void TestMotionImport::resultSurvivesAWriteAndRead()
{
  MotionImport::Options o;
  o.smooth=true;
  o.inPlace=true;
  o.loopSeam=true;
  const MotionImport::Result r=MotionImport::convert(travelling(),slSkeleton(),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  const AnimFile::Result again=AnimFile::parseBvh(AnimFile::write(*r.animation));
  QVERIFY2(again.ok(),qPrintable(again.error));
  QCOMPARE(again.animation->frames,r.animation->frames);
  QCOMPARE(again.animation->joints.size(),slSkeleton().joints.size());
}

QTEST_MAIN(TestMotionImport)
#include "tst_motionimport.moc"
