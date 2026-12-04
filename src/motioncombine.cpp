/*
 * PinglyMotion - put two motions together by body part (text to motion, part 1)
 *
 * See motioncombine.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "motioncombine.h"

#include "animexport.h"
#include "motioncleanup.h"
#include "retarget.h"

#include <QObject>

#include <algorithm>
#include <cmath>
#include <vector>

using AnimFile::Animation;

namespace MotionCombine
{
namespace
{
  // a turn closer than this to zero (degrees, every channel) counts as the rest pose
  constexpr float START_POSE_TOLERANCE=0.001f;

  Result fail(const QString& error) { Result r; r.error=error; return r; }

  // the value indices of a joint's rotation channels, when it has exactly three different ones
  bool rotationChannels(const AnimFile::Joint& j,int out[3])
  {
    int n=0;
    int seen=0;
    for(int c=0;c<j.channels.size();c++)
    {
      if(!AnimFile::isRotation(j.channels[c])) continue;
      const int bit=1<<int(j.channels[c]);
      if(n>=3 || (seen & bit)) return false;
      seen|=bit;
      out[n++]=j.firstValue+c;
    }
    return n==3;
  }

  QStringList partRoots(Part part)
  {
    switch(part)
    {
      case Part::Arms: return {"mCollarLeft","mCollarRight"};
      case Part::LeftArm: return {"mCollarLeft"};
      case Part::RightArm: return {"mCollarRight"};
      case Part::Hands: return {"mWristLeft","mWristRight"};
      case Part::Head: return {"mNeck"};
      case Part::Spine: return {};
      case Part::Legs: return {"mHipLeft","mHipRight"};
    }
    return {};
  }

  const QStringList& spineJoints()
  {
    static const QStringList joints={"mSpine1","mSpine2","mTorso","mSpine3","mSpine4","mChest"};
    return joints;
  }

  QString checkClip(const Animation& anim,const QString& which)
  {
    if(anim.format!=AnimFile::Format::Bvh)
      return QObject::tr("The %1 clip has key frames, not a pose in every frame (BVH).").arg(which);
    const QString invalid=Retarget::validate(anim,true);
    if(!invalid.isEmpty()) return QObject::tr("The %1 clip is not a valid animation: %2").arg(which,invalid);
    if(!(anim.frameTime>=AnimFile::MIN_FRAME_TIME && anim.frameTime<=AnimFile::MAX_FRAME_TIME))
      return QObject::tr("The %1 clip has no valid frame time.").arg(which);
    for(float v : anim.values)
      if(!std::isfinite(v)) return QObject::tr("The %1 clip holds a number that is not valid.").arg(which);
    if(anim.joints.isEmpty() || AnimExport::slJointName(anim.joints[0].name)!=QLatin1String("mPelvis"))
      return QObject::tr("The %1 clip is not on the Second Life skeleton (its first joint is not hip or mPelvis). Use import_motion first.").arg(which);
    return QString();
  }

  // at 30 frames a second, so frame i of one clip is the same moment as frame i of the other
  std::optional<Animation> at30(const Animation& anim,QString& error)
  {
    if(std::fabs(anim.frameTime-1.0/MotionCleanup::DEFAULT_FPS)<1e-6 || anim.frames<2) return anim;
    MotionCleanup::Result r=MotionCleanup::resample(anim);
    if(!r.ok())
    {
      error=r.error;
      return std::nullopt;
    }
    return std::move(r.animation);
  }

  // frame 0 holds every turn at zero and more frames follow: a start pose, not motion
  bool startsWithRestPose(const Animation& anim)
  {
    if(anim.frames<2) return false;
    for(const AnimFile::Joint& j : anim.joints)
    {
      int rot[3];
      if(!rotationChannels(j,rot)) continue;
      for(int i : rot)
        if(std::fabs(anim.value(0,i))>START_POSE_TOLERANCE) return false;
    }
    return true;
  }

  Animation withoutFirstFrame(const Animation& anim)
  {
    Animation out=anim;
    out.values.erase(out.values.begin(),out.values.begin()+anim.valuesPerFrame);
    out.frames=anim.frames-1;
    return out;
  }

  // which frame of a clip with n frames plays at frame i of the result
  int sourceFrame(int i,int n,Shorter shorter)
  {
    if(i<n) return i;
    return shorter==Shorter::Hold ? n-1 : i%n;
  }
}

const QStringList& partNames()
{
  static const QStringList names={"arms","left_arm","right_arm","hands","head","spine","legs"};
  return names;
}

std::optional<Part> partFromName(const QString& name)
{
  const int index=partNames().indexOf(name);
  if(index<0) return std::nullopt;
  return static_cast<Part>(index);
}

bool jointInPart(const Animation& anim,int joint,Part part)
{
  if(joint<0 || joint>=anim.joints.size()) return false;
  if(anim.joints[joint].kind==AnimFile::JointKind::EndSite) return false;
  if(part==Part::Spine) return spineJoints().contains(AnimExport::slJointName(anim.joints[joint].name));
  const QStringList roots=partRoots(part);
  // walk up to the root; the parents come before their children, so this ends
  for(int j=joint,steps=0;j>=0 && j<anim.joints.size() && steps<=AnimFile::MAX_DEPTH;j=anim.joints[j].parent,steps++)
  {
    if(roots.contains(AnimExport::slJointName(anim.joints[j].name))) return true;
    if(anim.joints[j].parent>=j) break;
  }
  return false;
}

Result combine(const Animation& baseIn,const Animation& topIn,const Options& options)
{
  if(options.parts.isEmpty()) return fail(QObject::tr("Choose at least one body part to take from the top clip."));
  if(options.blendFrames<0 || options.blendFrames>MAX_BLEND)
    return fail(QObject::tr("The soft seam must be from 0 to %1 frames.").arg(MAX_BLEND));
  if(options.seconds!=0.0 && !(options.seconds>=MIN_SECONDS && options.seconds<=MAX_SECONDS))
    return fail(QObject::tr("The length must be from %1 to %2 seconds.").arg(MIN_SECONDS).arg(MAX_SECONDS));
  if(const QString problem=checkClip(baseIn,QStringLiteral("base")); !problem.isEmpty()) return fail(problem);
  if(const QString problem=checkClip(topIn,QStringLiteral("top")); !problem.isEmpty()) return fail(problem);

  QString error;
  std::optional<Animation> base=at30(baseIn,error);
  if(!base) return fail(QObject::tr("The base clip could not be set to 30 frames a second: %1").arg(error));
  std::optional<Animation> top=at30(topIn,error);
  if(!top) return fail(QObject::tr("The top clip could not be set to 30 frames a second: %1").arg(error));

  Result result;
  if(startsWithRestPose(*base)) { base=withoutFirstFrame(*base); result.baseStartPoseLeftOut=true; }
  if(startsWithRestPose(*top)) { top=withoutFirstFrame(*top); result.topStartPoseLeftOut=true; }
  result.baseFrames=base->frames;
  result.topFrames=top->frames;

  // the length of the result in frames (without a start pose)
  int frames=base->frames;
  if(options.seconds>0.0) frames=std::max(1,int(std::lround(options.seconds*MotionCleanup::DEFAULT_FPS)));
  else if(options.length==Length::Top) frames=top->frames;
  else if(options.length==Length::Longest) frames=std::max(base->frames,top->frames);
  frames=std::min(frames,AnimFile::MAX_FRAMES-1);

  // a clip that repeats gets a soft seam first, so the repeat has no jump
  for(std::optional<Animation>* clip : {&base,&top})
  {
    Animation& a=**clip;
    if(frames<=a.frames || options.shorter!=Shorter::Loop || options.blendFrames<1 || a.frames<=2*options.blendFrames) continue;
    MotionCleanup::Result seam=MotionCleanup::blendLoopSeam(a,options.blendFrames);
    if(!seam.ok()) return fail(QObject::tr("The soft seam of a repeating clip failed: %1").arg(seam.error));
    a=std::move(*seam.animation);
  }
  auto repeats=[&](int n) {
    const double r=options.shorter==Shorter::Hold ? std::min(1.0,double(frames)/n) : double(frames)/n;
    return std::round(r*100.0)/100.0;
  };
  result.baseRepeats=repeats(base->frames);
  result.topRepeats=repeats(top->frames);

  // which joints of the base take their turn from which joint of the top
  struct Pair { int baseRot[3]; AnimFile::RotationOrder baseOrder; int topRot[3]; AnimFile::RotationOrder topOrder; };
  std::vector<Pair> pairs;
  for(int j=0;j<base->joints.size();j++)
  {
    bool chosen=false;
    for(Part part : options.parts) if(jointInPart(*base,j,part)) { chosen=true; break; }
    if(!chosen) continue;
    const AnimFile::Joint& bj=base->joints[j];
    const QString name=AnimExport::slJointName(bj.name);
    Pair pair;
    if(!rotationChannels(bj,pair.baseRot)) continue;
    int t=-1;
    for(int k=0;k<top->joints.size();k++)
      if(top->joints[k].kind!=AnimFile::JointKind::EndSite && AnimExport::slJointName(top->joints[k].name)==name) { t=k; break; }
    if(t<0 || !rotationChannels(top->joints[t],pair.topRot))
    {
      result.missingInTop.append(name);
      continue;
    }
    pair.baseOrder=bj.rotationOrder();
    pair.topOrder=top->joints[t].rotationOrder();
    pairs.push_back(pair);
    result.fromTop.append(name);
  }
  if(pairs.empty())
    return fail(QObject::tr("The top clip has none of the joints of the chosen body parts, so nothing would change."));

  Animation out=*base;
  out.frames=frames;
  out.frameTime=1.0/MotionCleanup::DEFAULT_FPS;
  out.values.assign(static_cast<size_t>(frames)*static_cast<size_t>(out.valuesPerFrame),0.0f);
  for(int i=0;i<frames;i++)
  {
    const int fb=sourceFrame(i,base->frames,options.shorter);
    const int ft=sourceFrame(i,top->frames,options.shorter);
    float* dst=out.values.data()+static_cast<size_t>(i)*out.valuesPerFrame;
    const float* src=base->values.data()+static_cast<size_t>(fb)*base->valuesPerFrame;
    std::copy(src,src+base->valuesPerFrame,dst);
    const float* from=top->values.data()+static_cast<size_t>(ft)*top->valuesPerFrame;
    for(const Pair& p : pairs)
    {
      const float angles[3]={from[p.topRot[0]],from[p.topRot[1]],from[p.topRot[2]]};
      float written[3];
      Retarget::quaternionToEuler(Retarget::eulerToQuaternion(angles,p.topOrder).normalized(),p.baseOrder,written);
      for(int k=0;k<3;k++) dst[p.baseRot[k]]=written[k];
    }
  }

  // the clean-up steps in the order src/motioncleanup.h and src/footlock.h suggest
  struct Step { bool on; const char* name; };
  const Step steps[]={{options.footLock,"foot_lock"},{options.inPlace,"in_place"},{options.loopSeam,"loop_seam"},{options.startPose,"start_pose"}};
  for(const Step& step : steps)
  {
    if(!step.on) continue;
    const QString name=QString::fromLatin1(step.name);
    MotionCleanup::Result next;
    if(name==QLatin1String("foot_lock"))
    {
      FootLock::Options lock;
      lock.limits=options.limits;
      next=FootLock::lockFeet(out,lock);
    }
    else if(name==QLatin1String("in_place")) next=MotionCleanup::inPlace(out);
    else if(name==QLatin1String("loop_seam"))
    {
      if(out.frames<=2*MotionCleanup::DEFAULT_LOOP_BLEND) continue;   // too short to ease; it is left as it is
      next=MotionCleanup::blendLoopSeam(out);
    }
    else next=MotionCleanup::insertStartPose(out);
    if(!next.ok()) return fail(QObject::tr("The step %1 failed: %2").arg(name,next.error));
    out=std::move(*next.animation);
    result.steps.append(name);
  }

  const QString invalid=Retarget::validate(out,true);
  if(!invalid.isEmpty()) return fail(QObject::tr("The result is not a valid animation: %1").arg(invalid));
  result.animation=std::move(out);
  return result;
}
}
