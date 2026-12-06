/*
 * PinglyMotion - import of motion made by another program (WP-02 task F1, issue #18)
 *
 * The text-to-motion bridge: an outside tool that the user runs (the Kimodo
 * helper in tools/kimodo/, or a hosted service with the user's own account)
 * writes a BVH file. This turns those bytes into an animation on the Second
 * Life skeleton in one call, with no window and no disk, so the control
 * command import_motion (src/controlapi.cpp) and the tests can use it:
 *
 *  1. AnimFile::parseBvh()          read the file
 *  2. Retarget::retarget()          the ready mapping of a known skeleton
 *                                   (SOMA 77, SMPL 22) or the name match
 *  3. the chosen clean-up steps     in the order src/motioncleanup.h and
 *                                   src/footlock.h suggest: resample, smooth,
 *                                   foot lock, in place, loop seam, start pose,
                                   then the floor (src/floorfit.h: the body
                                   touches the floor of frame 1; on by default),
                                   then the hands (src/handplant.h: on all
                                   fours the hands touch the floor; on by
                                   default, and only all-fours frames change)
 *
 * The program calculates, the AI chooses: every step is switched by the
 * caller, and the result says what was matched, left out and done. Nothing
 * here reads files, starts programs or sends anything anywhere.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef MOTIONIMPORT_H
#define MOTIONIMPORT_H

#include "animfile.h"
#include "footlock.h"
#include "retarget.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <optional>

namespace MotionImport
{
  // The defaults are those of the import window (src/importoptions.h):
  // resample and start pose on, because they never change how the motion
  // looks; the steps that change the motion itself are off until chosen.
  struct Options
  {
    bool firstFrameAsRest=false;  // the file starts in its rest pose (T-pose or A-pose)
    bool resample=true;           // to 30 frames a second
    bool smooth=false;            // light smoothing against shake
    bool footLock=false;          // planted feet do not slide
    bool inPlace=false;           // remove the travel of the hip over the ground
    bool loopSeam=false;          // ease the end into the first frame
    bool startPose=true;          // a start pose at frame 1
    bool floor=true;              // the lowest point of the body on the floor of frame 1 (src/floorfit.h)
    bool plantHands=true;         // on all fours the hands touch the floor (src/handplant.h)
    FootLock::LimitTable limits;  // joint limits for foot lock (bin/data/SL.lim); empty: none
  };

  struct Result
  {
    std::optional<AnimFile::Animation> animation;  // on the Second Life skeleton, BVH format
    QString error;                                 // empty when it worked

    // what the source was (also filled when a later step fails, as far as it got)
    Retarget::KnownSkeleton known=Retarget::KnownSkeleton::None;
    bool direct=false;            // already on Second Life joint names
    int sourceJoints=0;           // joints without End Sites
    int sourceFrames=0;
    double sourceFps=0.0;
    int matched=0;                // source joints that drive a Second Life joint
    QStringList ignored;          // source joints left out (names, End Sites not counted)
    float legScale=1.0f;          // Second Life leg length / source leg length
    QStringList steps;            // the clean-up steps done, in order: resample, smooth, foot_lock, in_place, loop_seam, start_pose, floor, plant_hands

    bool ok() const { return animation.has_value(); }
  };

  // bytes of a BVH file, the Second Life skeleton (bin/data/SLFemale.bvh)
  Result convert(const QByteArray& bvh,const AnimFile::Animation& skeleton,const Options& options=Options());

  // the same from a parsed animation (for the tests and the fuzz target)
  Result convert(const AnimFile::Animation& source,const AnimFile::Animation& skeleton,const Options& options=Options());
}

#endif
