/*
 * PinglyMotion - put two motions together by body part (src/motioncombine.*,
 * text to motion part 1)
 *
 * The clips are made in memory from the program's Second Life skeleton
 * (bin/data/SLFemale.bvh): a base that bends the left thigh and a top that
 * lifts the left shoulder, each joint with its own angle per frame, so every
 * frame of the result shows which clip and which frame it came from. The last
 * test combines two CC0 Mesh2Motion clips of the library ("Sit, idle" and
 * "Greeting") into "sits and waves".
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animexport.h"
#include "animfile.h"
#include "motioncleanup.h"
#include "motioncombine.h"
#include "retarget.h"

#include <QFile>
#include <QtTest>

#include <cmath>

using AnimFile::Animation;
using MotionCombine::Part;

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

  const Animation& skeleton()
  {
    static const Animation s=parse(read(QStringLiteral(PINGLYMOTION_LEGACY_DATA "/SLFemale.bvh")));
    return s;
  }

  int joint(const Animation& a,const QString& name)
  {
    const int j=a.findJoint(name);
    if(j<0) qFatal("no joint %s",qPrintable(name));
    return j;
  }

  void rotationChannels(const AnimFile::Joint& j,int out[3])
  {
    int n=0;
    for(int c=0;c<j.channels.size() && n<3;c++)
      if(AnimFile::isRotation(j.channels[c])) out[n++]=j.firstValue+c;
    if(n!=3) qFatal("joint %s has no three turns",qPrintable(j.name));
  }

  void setTurn(Animation& a,int frame,int j,const QQuaternion& q)
  {
    int rot[3];
    rotationChannels(a.joints[j],rot);
    float angles[3];
    Retarget::quaternionToEuler(q,a.joints[j].rotationOrder(),angles);
    for(int i=0;i<3;i++) a.values[size_t(frame)*a.valuesPerFrame+rot[i]]=angles[i];
  }

  // a clip of the skeleton with this many frames at this frame rate, every turn zero, the hip at the skeleton's height
  Animation clip(int frames,double fps=30.0)
  {
    Animation a=skeleton();
    std::vector<float> first(a.values.begin(),a.values.begin()+a.valuesPerFrame);
    a.frames=frames;
    a.frameTime=1.0/fps;
    a.values.assign(size_t(frames)*a.valuesPerFrame,0.0f);
    for(int f=0;f<frames;f++)
      for(int c=0;c<a.joints[0].channels.size();c++)
        if(AnimFile::isPosition(a.joints[0].channels[c]))
          a.values[size_t(f)*a.valuesPerFrame+a.joints[0].firstValue+c]=first[size_t(a.joints[0].firstValue+c)];
    return a;
  }

  QQuaternion aboutX(float degrees) { return QQuaternion::fromAxisAndAngle(1,0,0,degrees); }
  QQuaternion aboutZ(float degrees) { return QQuaternion::fromAxisAndAngle(0,0,1,degrees); }

  // the base: the left thigh at 10 + frame degrees about X, and the head at 5 degrees
  Animation base(int frames)
  {
    Animation a=clip(frames);
    for(int f=0;f<frames;f++)
    {
      setTurn(a,f,joint(a,"lThigh"),aboutX(10.0f+f));
      setTurn(a,f,joint(a,"head"),aboutX(5.0f));
    }
    return a;
  }

  // the top: the left shoulder at 20 + frame degrees about Z, the right one at -30, the left thigh at -40
  Animation top(int frames)
  {
    Animation a=clip(frames);
    for(int f=0;f<frames;f++)
    {
      setTurn(a,f,joint(a,"lShldr"),aboutZ(20.0f+f));
      setTurn(a,f,joint(a,"rShldr"),aboutZ(-30.0f));
      setTurn(a,f,joint(a,"lThigh"),aboutX(-40.0f));
    }
    return a;
  }

  float degreesBetween(const QQuaternion& a,const QQuaternion& b) { return MotionCleanup::angleBetween(a,b); }

  QQuaternion turnOf(const Animation& a,const char* name,int frame) { return MotionCleanup::turn(a,joint(a,name),frame); }

  MotionCombine::Options plain()
  {
    MotionCombine::Options o;
    o.startPose=false;
    o.blendFrames=0;
    return o;
  }
}

class MotionCombineTest : public QObject
{
  Q_OBJECT

  private slots:
    void partsHaveTheirJoints();
    void armsComeFromTheTop();
    void lengthAndRepeat();
    void holdKeepsTheLastPose();
    void startPosesAreLeftOut();
    void otherFrameRateAndRotationOrder();
    void cleanUpSteps();
    void refusesWhatCannotBeCombined();
    void sitsAndWavesFromTheLibrary();
};

void MotionCombineTest::partsHaveTheirJoints()
{
  const Animation& s=skeleton();
  QCOMPARE(MotionCombine::partNames(),QStringList({"arms","left_arm","right_arm","hands","head","spine","legs"}));
  QVERIFY(MotionCombine::partFromName("arms")==Part::Arms);
  QVERIFY(!MotionCombine::partFromName("Arms"));
  QVERIFY(!MotionCombine::partFromName("tail"));
  auto in=[&](const char* name,Part part) { return MotionCombine::jointInPart(s,joint(s,name),part); };
  QVERIFY(in("lCollar",Part::Arms) && in("rHand",Part::Arms) && in("mHandIndex2Left",Part::Arms));
  QVERIFY(!in("chest",Part::Arms) && !in("neck",Part::Arms));
  QVERIFY(in("lShldr",Part::LeftArm) && !in("rShldr",Part::LeftArm));
  QVERIFY(in("rForeArm",Part::RightArm) && !in("lForeArm",Part::RightArm));
  QVERIFY(in("lHand",Part::Hands) && in("mHandThumb1Right",Part::Hands) && !in("lForeArm",Part::Hands));
  QVERIFY(in("neck",Part::Head) && in("head",Part::Head) && in("mSkull",Part::Head) && !in("chest",Part::Head));
  QVERIFY(in("abdomen",Part::Spine) && in("chest",Part::Spine) && in("mSpine1",Part::Spine));
  QVERIFY(!in("neck",Part::Spine) && !in("hip",Part::Spine) && !in("lCollar",Part::Spine));
  QVERIFY(in("lThigh",Part::Legs) && in("rFoot",Part::Legs) && in("mToeLeft",Part::Legs) && !in("hip",Part::Legs));
  // the hip is in no part: its place and turn always come from the base
  for(int p=0;p<MotionCombine::partNames().size();p++) QVERIFY(!in("hip",static_cast<Part>(p)));
  QVERIFY(!MotionCombine::jointInPart(s,-1,Part::Arms));
  QVERIFY(!MotionCombine::jointInPart(s,s.joints.size(),Part::Arms));
}

void MotionCombineTest::armsComeFromTheTop()
{
  const MotionCombine::Result r=MotionCombine::combine(base(20),top(20),plain());
  QVERIFY2(r.ok(),qPrintable(r.error));
  const Animation& a=*r.animation;
  QCOMPARE(a.frames,20);
  QCOMPARE(a.joints.size(),skeleton().joints.size());
  QVERIFY(r.fromTop.contains("mShoulderLeft") && r.fromTop.contains("mElbowRight") && r.fromTop.contains("mHandIndex1Left"));
  QVERIFY(!r.fromTop.contains("mHipLeft") && !r.fromTop.contains("mHead"));
  QVERIFY(r.missingInTop.isEmpty());
  QVERIFY(r.steps.isEmpty());
  for(int f=0;f<20;f++)
  {
    QVERIFY(degreesBetween(turnOf(a,"lShldr",f),aboutZ(20.0f+f))<0.01f);   // from the top
    QVERIFY(degreesBetween(turnOf(a,"rShldr",f),aboutZ(-30.0f))<0.01f);
    QVERIFY(degreesBetween(turnOf(a,"lThigh",f),aboutX(10.0f+f))<0.01f);   // from the base
    QVERIFY(degreesBetween(turnOf(a,"head",f),aboutX(5.0f))<0.01f);
  }

  // only the left arm: the right shoulder keeps the base (zero)
  MotionCombine::Options left=plain();
  left.parts={Part::LeftArm};
  const MotionCombine::Result l=MotionCombine::combine(base(20),top(20),left);
  QVERIFY2(l.ok(),qPrintable(l.error));
  QVERIFY(degreesBetween(turnOf(*l.animation,"lShldr",3),aboutZ(23.0f))<0.01f);
  QVERIFY(degreesBetween(turnOf(*l.animation,"rShldr",3),QQuaternion())<0.01f);

  // the legs from the top, the rest from the base
  MotionCombine::Options legs=plain();
  legs.parts={Part::Legs};
  const MotionCombine::Result g=MotionCombine::combine(base(20),top(20),legs);
  QVERIFY2(g.ok(),qPrintable(g.error));
  QVERIFY(degreesBetween(turnOf(*g.animation,"lThigh",7),aboutX(-40.0f))<0.01f);
  QVERIFY(degreesBetween(turnOf(*g.animation,"lShldr",7),QQuaternion())<0.01f);

  // the hip's place comes from the base, also when the top moves its hip
  Animation moving=top(20);
  for(int f=0;f<20;f++) moving.values[size_t(f)*moving.valuesPerFrame]+=float(f);
  const MotionCombine::Result h=MotionCombine::combine(base(20),moving,plain());
  QVERIFY2(h.ok(),qPrintable(h.error));
  QCOMPARE(h.animation->value(19,0),base(20).value(19,0));
}

void MotionCombineTest::lengthAndRepeat()
{
  // the base is 30 frames, the top 12: the top repeats, frame 12 of the result is the top's frame 0
  MotionCombine::Result r=MotionCombine::combine(base(30),top(12),plain());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->frames,30);
  QCOMPARE(r.baseFrames,30);
  QCOMPARE(r.topFrames,12);
  QCOMPARE(r.baseRepeats,1.0);
  QCOMPARE(r.topRepeats,2.5);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",12),aboutZ(20.0f))<0.01f);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",25),aboutZ(21.0f))<0.01f);

  // the length of the top: the base is cut
  MotionCombine::Options o=plain();
  o.length=MotionCombine::Length::Top;
  r=MotionCombine::combine(base(30),top(12),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->frames,12);
  QCOMPARE(r.baseRepeats,0.4);

  // the longer clip, and a number of seconds (wins over length)
  o.length=MotionCombine::Length::Longest;
  r=MotionCombine::combine(base(10),top(25),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->frames,25);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lThigh",13),aboutX(13.0f))<0.01f);   // the base's frame 3 again
  o.seconds=2.0;
  r=MotionCombine::combine(base(10),top(25),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->frames,60);

  // with a soft seam, a repeating clip's last frames ease into its first, so the repeat has no jump
  MotionCombine::Options seam=plain();
  seam.blendFrames=4;
  r=MotionCombine::combine(base(30),top(12),seam);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",11),aboutZ(20.0f))<0.01f);   // the top's last frame is its first
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",3),aboutZ(23.0f))<0.01f);    // the start is untouched
  QVERIFY(degreesBetween(turnOf(*r.animation,"lThigh",29),aboutX(39.0f))<0.01f);   // the base does not repeat: no seam
}

void MotionCombineTest::holdKeepsTheLastPose()
{
  MotionCombine::Options o=plain();
  o.shorter=MotionCombine::Shorter::Hold;
  o.blendFrames=8;   // no seam when the clip holds
  const MotionCombine::Result r=MotionCombine::combine(base(30),top(12),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.topRepeats,1.0);
  for(int f=11;f<30;f++) QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",f),aboutZ(31.0f))<0.01f);
}

void MotionCombineTest::startPosesAreLeftOut()
{
  // frame 0 of each clip at rest: left out, the motion starts at frame 1 of the clip
  Animation b=base(21);
  Animation t=top(11);
  for(int j=0;j<b.joints.size();j++)
    if(b.joints[j].kind!=AnimFile::JointKind::EndSite && b.joints[j].channels.size()>=3) setTurn(b,0,j,QQuaternion());
  for(int j=0;j<t.joints.size();j++)
    if(t.joints[j].kind!=AnimFile::JointKind::EndSite && t.joints[j].channels.size()>=3) setTurn(t,0,j,QQuaternion());
  MotionCombine::Options o=plain();
  o.startPose=true;
  const MotionCombine::Result r=MotionCombine::combine(b,t,o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.baseStartPoseLeftOut && r.topStartPoseLeftOut);
  QCOMPARE(r.baseFrames,20);
  QCOMPARE(r.topFrames,10);
  QCOMPARE(r.steps,QStringList({"start_pose"}));
  // a new start pose at frame 0, then the base's frame 1 and the top's frame 1
  QCOMPARE(r.animation->frames,21);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",0),QQuaternion())<0.01f);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lThigh",1),aboutX(11.0f))<0.01f);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",1),aboutZ(21.0f))<0.01f);
  // a clip that moves in frame 0 keeps it
  const MotionCombine::Result kept=MotionCombine::combine(base(20),top(20),plain());
  QVERIFY(!kept.baseStartPoseLeftOut && !kept.topStartPoseLeftOut);
}

void MotionCombineTest::otherFrameRateAndRotationOrder()
{
  // the top at 15 frames a second with the left shoulder's channels in another order
  Animation t=clip(11,15.0);
  AnimFile::Joint& shoulder=t.joints[joint(t,"lShldr")];
  int rot[3];
  rotationChannels(shoulder,rot);
  QVector<AnimFile::Channel> reordered;
  for(AnimFile::Channel c : {AnimFile::Channel::XRotation,AnimFile::Channel::YRotation,AnimFile::Channel::ZRotation}) reordered << c;
  if(shoulder.channels==reordered) std::swap(reordered[0],reordered[2]);
  shoulder.channels=reordered;
  for(int f=0;f<11;f++) setTurn(t,f,joint(t,"lShldr"),aboutZ(20.0f)*aboutX(30.0f));
  QVERIFY(t.joints[joint(t,"lShldr")].rotationOrder()!=skeleton().joints[joint(skeleton(),"lShldr")].rotationOrder());

  const MotionCombine::Result r=MotionCombine::combine(base(21),t,plain());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.topFrames,21);   // 10/15 s at 30 frames a second
  QCOMPARE(r.animation->frameTime,1.0/30.0);
  // the base's order is kept and the turn is the same
  QCOMPARE(r.animation->joints[joint(*r.animation,"lShldr")].channels,skeleton().joints[joint(skeleton(),"lShldr")].channels);
  for(int f=0;f<21;f++) QVERIFY(degreesBetween(turnOf(*r.animation,"lShldr",f),aboutZ(20.0f)*aboutX(30.0f))<0.05f);
}

void MotionCombineTest::cleanUpSteps()
{
  MotionCombine::Options o;
  o.footLock=true;
  o.inPlace=true;
  o.loopSeam=true;
  const MotionCombine::Result r=MotionCombine::combine(base(40),top(40),o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.steps,QStringList({"foot_lock","in_place","loop_seam","start_pose"}));
  QCOMPARE(r.animation->frames,41);
  // a loop seam on a clip too short to ease is left out, not an error
  MotionCombine::Options s=plain();
  s.loopSeam=true;
  const MotionCombine::Result shortOne=MotionCombine::combine(base(10),top(10),s);
  QVERIFY2(shortOne.ok(),qPrintable(shortOne.error));
  QVERIFY(shortOne.steps.isEmpty());
}

void MotionCombineTest::refusesWhatCannotBeCombined()
{
  auto says=[](const MotionCombine::Result& r,const char* text) {
    if(r.ok()) return false;
    if(!r.error.contains(QString::fromLatin1(text))) { qWarning("%s",qPrintable(r.error)); return false; }
    return true;
  };
  MotionCombine::Options none=plain();
  none.parts.clear();
  QVERIFY(says(MotionCombine::combine(base(5),top(5),none),"at least one body part"));
  MotionCombine::Options blend=plain();
  blend.blendFrames=MotionCombine::MAX_BLEND+1;
  QVERIFY(says(MotionCombine::combine(base(5),top(5),blend),"soft seam"));
  MotionCombine::Options longOne=plain();
  longOne.seconds=61.0;
  QVERIFY(says(MotionCombine::combine(base(5),top(5),longOne),"seconds"));
  longOne.seconds=0.1;
  QVERIFY(says(MotionCombine::combine(base(5),top(5),longOne),"seconds"));

  // a clip on another skeleton
  Animation other=top(5);
  other.joints[0].name="Pelvis_root";
  QVERIFY(says(MotionCombine::combine(base(5),other,plain()),"not on the Second Life skeleton"));
  QVERIFY(says(MotionCombine::combine(other,top(5),plain()),"base clip"));
  // a clip with key frames
  Animation avm=top(5);
  avm.format=AnimFile::Format::Avm;
  QVERIFY(says(MotionCombine::combine(base(5),avm,plain()),"key frames"));
  // a number that is not valid
  Animation broken=top(5);
  broken.values[7]=std::nanf("");
  QVERIFY(!MotionCombine::combine(base(5),broken,plain()).ok());
  // a top without the chosen joints: only the hip and the legs
  Animation legsOnly=top(5);
  legsOnly.joints.resize(1);
  legsOnly.joints[0].parent=-1;
  legsOnly.valuesPerFrame=legsOnly.joints[0].channels.size();
  std::vector<float> values;
  for(int f=0;f<5;f++) for(int c=0;c<legsOnly.valuesPerFrame;c++) values.push_back(top(5).value(f,c));
  legsOnly.values=values;
  QVERIFY(says(MotionCombine::combine(base(5),legsOnly,plain()),"none of the joints"));
}

void MotionCombineTest::sitsAndWavesFromTheLibrary()
{
  // two CC0 clips of the library (Mesh2Motion): "Sit, idle" as the base, "Greeting" for the arms
  const Animation sit=parse(read(QStringLiteral(PINGLYMOTION_LIBRARY "/mesh2motion/m2m_sitting-idle.bvh")));
  const Animation wave=parse(read(QStringLiteral(PINGLYMOTION_LIBRARY "/mesh2motion/m2m_greeting.bvh")));
  MotionCombine::Options o;
  o.length=MotionCombine::Length::Top;
  const MotionCombine::Result r=MotionCombine::combine(sit,wave,o);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.baseStartPoseLeftOut && r.topStartPoseLeftOut);
  QCOMPARE(r.animation->frames,r.topFrames+1);   // the greeting's length and a start pose
  QVERIFY(r.missingInTop.isEmpty());
  QCOMPARE(r.fromTop,QStringList({"mCollarLeft","mShoulderLeft","mElbowLeft","mWristLeft","mCollarRight","mShoulderRight","mElbowRight","mWristRight"}));
  QVERIFY(Retarget::validate(*r.animation,true).isEmpty());
  // the legs sit (the thigh turned far from standing) and the arms are the greeting's, frame for frame
  const int f=r.animation->frames/2;
  QVERIFY(degreesBetween(turnOf(*r.animation,"lThigh",f),QQuaternion())>45.0f);
  QVERIFY(degreesBetween(turnOf(*r.animation,"rShldr",f),turnOf(wave,"rShldr",f))<0.05f);
  QVERIFY(degreesBetween(turnOf(*r.animation,"lThigh",f),turnOf(sit,"lThigh",((f-1)%r.baseFrames)+1))<0.05f);
  // what the result moves: arms from the greeting and the legs of the sitting clip
  const QStringList moving=AnimExport::movingJoints(*r.animation);
  QVERIFY(moving.contains("mShoulderRight") && moving.contains("mHipLeft"));
}

QTEST_GUILESS_MAIN(MotionCombineTest)
#include "tst_motioncombine.moc"
