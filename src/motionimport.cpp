/*
 * PinglyMotion - import of motion made by another program (WP-02 task F1, issue #18)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "motionimport.h"

#include "floorfit.h"
#include "handplant.h"

#include "motioncleanup.h"

#include <QObject>

#include <optional>

namespace MotionImport
{
  Result convert(const QByteArray& bvh,const AnimFile::Animation& skeleton,const Options& options)
  {
    Result result;
    if(bvh.size()>AnimFile::MAX_FILE_BYTES)
    {
      result.error=QObject::tr("The file is too big for an animation.");
      return result;
    }
    const AnimFile::Result parsed=AnimFile::parseBvh(bvh);
    if(!parsed.ok())
    {
      result.error=parsed.line>0 ? QObject::tr("The file is not a BVH file that can be read (line %1: %2).").arg(parsed.line).arg(parsed.error)
                                 : QObject::tr("The file is not a BVH file that can be read (%1).").arg(parsed.error);
      return result;
    }
    return convert(*parsed.animation,skeleton,options);
  }

  Result convert(const AnimFile::Animation& source,const AnimFile::Animation& skeleton,const Options& options)
  {
    Result result;
    for(const AnimFile::Joint& j : source.joints)
      if(j.kind!=AnimFile::JointKind::EndSite) result.sourceJoints++;
    result.sourceFrames=source.frames;
    result.sourceFps=source.frameTime>0.0 ? 1.0/source.frameTime : 0.0;
    if(source.format!=AnimFile::Format::Bvh || source.frames<1)
    {
      result.error=QObject::tr("The file has no frames of motion.");
      return result;
    }

    Retarget::Options retargetOptions;
    retargetOptions.firstFrameAsRest=options.firstFrameAsRest;
    const Retarget::Result moved=Retarget::retarget(source,skeleton,retargetOptions);
    const Retarget::Mapping& mapping=moved.mapping;
    result.known=mapping.known;
    result.direct=mapping.direct;
    result.matched=mapping.pairs.size();
    result.legScale=moved.legScale;
    for(const Retarget::BoneMatch& bone : mapping.bones)
    {
      if(bone.joint<0 || bone.joint>=source.joints.size()) continue;
      if(source.joints[bone.joint].kind==AnimFile::JointKind::EndSite) continue;
      if(bone.status!=Retarget::MatchStatus::Matched || bone.target<0)
        result.ignored.append(source.joints[bone.joint].name);
    }
    if(!moved.ok())
    {
      result.error=moved.error.isEmpty() ? QObject::tr("The skeleton could not be matched to Second Life.") : moved.error;
      return result;
    }

    // the clean-up steps in the suggested order (src/motioncleanup.h, src/footlock.h)
    MotionCleanup::Result current;
    current.animation=moved.animation;
    // a file that already starts with a start pose (one PinglyMotion made):
    // the clean-up works on the motion only, so the loop does not ease into
    // the standing start pose and in_place measures the travel of the motion
    // (it is taken off here and put back, as it was, by the step start_pose)
    std::optional<AnimFile::Animation> ownStart;
    if(MotionCleanup::hasStartPose(*current.animation))
    {
      MotionCleanup::Result dropped=MotionCleanup::dropFirstFrame(*current.animation);
      if(dropped.ok())
      {
        ownStart=current.animation;
        current=std::move(dropped);
        result.steps.append(QStringLiteral("own_start_pose"));
      }
    }
    struct Step { bool on; const char* name; };
    const Step steps[]={
      {options.resample,"resample"},{options.smooth,"smooth"},{options.footLock,"foot_lock"},
      {options.inPlace,"in_place"},{options.loopSeam,"loop_seam"},{options.startPose,"start_pose"},{options.floor,"floor"},
      {options.plantHands,"plant_hands"}};
    for(const Step& step : steps)
    {
      if(!step.on) continue;
      const QString name=QString::fromLatin1(step.name);
      MotionCleanup::Result next;
      if(name==QLatin1String("resample")) next=MotionCleanup::resample(*current.animation);
      else if(name==QLatin1String("smooth")) next=MotionCleanup::smooth(*current.animation);
      else if(name==QLatin1String("foot_lock"))
      {
        FootLock::Options lock;
        lock.limits=options.limits;
        next=FootLock::lockFeet(*current.animation,lock);
      }
      else if(name==QLatin1String("in_place")) next=MotionCleanup::inPlace(*current.animation);
      else if(name==QLatin1String("loop_seam")) next=MotionCleanup::blendLoopSeam(*current.animation);
      else if(name==QLatin1String("floor"))
      {
        // the retarget puts the first frame of the source at standing height;
        // move the played frames so the body touches the floor of frame 1
        if(current.animation->frames<2) continue;
        next=FloorFit::fit(*current.animation,1);
      }
      else if(name==QLatin1String("plant_hands"))
      {
        // a crawl: the hands of the all-fours frames on the floor; a clip that
        // is never on all fours is not changed and the step is not listed
        if(current.animation->frames<2) continue;
        const HandPlant::Measure m=HandPlant::measure(*current.animation,1);
        if(!m.ok() || !m.onAllFours() || m.handGap<=FloorFit::TOLERANCE) continue;
        HandPlant::Options plant;
        plant.limits=options.limits;
        next=HandPlant::plant(*current.animation,plant);
      }
      else next=ownStart ? MotionCleanup::insertStartPose(*current.animation,*ownStart)
                         : MotionCleanup::insertStartPose(*current.animation);
      if(!next.ok())
      {
        result.error=QObject::tr("The step %1 failed: %2").arg(name,next.error);
        return result;
      }
      current=std::move(next);
      result.steps.append(name);
    }

    const QString invalid=Retarget::validate(*current.animation,true);
    if(!invalid.isEmpty())
    {
      result.error=QObject::tr("The result is not a valid animation: %1").arg(invalid);
      return result;
    }
    result.animation=std::move(current.animation);
    return result;
  }
}
