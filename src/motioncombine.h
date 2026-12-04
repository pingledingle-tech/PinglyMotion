/*
 * PinglyMotion - put two motions together by body part (text to motion, part 1)
 *
 * A sentence such as "sits and waves" seldom has one clip in the library, but
 * it often has two: a clip that sits and a clip that waves. This takes the
 * whole body from the first clip (the base: hip, legs and whatever is not
 * chosen) and the chosen body parts from the second (the top: for example
 * both arms), and makes one animation on the Second Life skeleton:
 *
 *  1. both clips at 30 frames a second (MotionCleanup::resample)
 *  2. a start pose in frame 1 of a clip (all turns zero) is left out
 *  3. the length: that of the base, of the top, of the longer clip, or a
 *     number of seconds; the shorter clip repeats with a soft seam
 *     (MotionCleanup::blendLoopSeam) or holds its last pose
 *  4. the turns of the chosen joints come from the top, matched by their
 *     Second Life names (hip and lShldr are the same as mPelvis and
 *     mShoulderLeft), converted between the rotation orders of the files
 *  5. the chosen clean-up steps: foot lock, in place, loop seam, start pose
 *
 * Both clips must be on the Second Life skeleton (library clips are; use
 * import_motion first for a file from another program). Joints are moved by
 * turns only: the hip's place and height always come from the base.
 *
 * Nothing here reads files, starts programs or sends anything anywhere: the
 * control command combine_motion (src/controlapicombine.cpp) reads the clips,
 * and tests/motioncombine checks every rule.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef MOTIONCOMBINE_H
#define MOTIONCOMBINE_H

#include "animfile.h"
#include "footlock.h"

#include <QString>
#include <QStringList>

#include <optional>

namespace MotionCombine
{
  // the body parts the top clip can give, by name, in this order
  enum class Part { Arms, LeftArm, RightArm, Hands, Head, Spine, Legs };
  const QStringList& partNames();        // "arms", "left_arm", "right_arm", "hands", "head", "spine", "legs"
  std::optional<Part> partFromName(const QString& name);

  // the Second Life joints (m names) of a part on the full skeleton: a part is
  // its first joints and everything below them (fingers belong to the arms and
  // the hands, the eyes and face to the head); the spine is only the joints
  // between hip and neck
  bool jointInPart(const AnimFile::Animation& anim,int joint,Part part);

  enum class Length { Base, Top, Longest };
  enum class Shorter { Loop, Hold };

  constexpr int DEFAULT_BLEND=8;        // frames of the soft seam when a clip repeats
  constexpr int MAX_BLEND=60;
  constexpr double MIN_SECONDS=0.5;
  constexpr double MAX_SECONDS=60.0;    // longer than Second Life plays; check_animation says so

  struct Options
  {
    QList<Part> parts={Part::Arms};     // what comes from the top
    Length length=Length::Base;
    double seconds=0.0;                 // above 0: this length in seconds, wins over length
    Shorter shorter=Shorter::Loop;
    int blendFrames=DEFAULT_BLEND;      // soft seam when a clip repeats; 0: none
    bool footLock=false;                // planted feet do not slide (src/footlock.h)
    bool inPlace=false;                 // remove the travel of the hip over the ground
    bool loopSeam=false;                // ease the end into the first frame
    bool startPose=true;                // a start pose at frame 1, the motion from frame 2
    FootLock::LimitTable limits;        // joint limits for foot lock (bin/data/SL.lim); empty: none
  };

  struct Result
  {
    std::optional<AnimFile::Animation> animation;  // the base's skeleton, BVH, 30 fps
    QString error;                                 // empty when it worked

    QStringList fromTop;        // Second Life names of the joints that came from the top, in the base's order
    QStringList missingInTop;   // joints of the chosen parts that the top does not have (they keep the base)
    bool baseStartPoseLeftOut=false;
    bool topStartPoseLeftOut=false;
    int baseFrames=0;           // motion frames used from each clip (30 fps, without a start pose)
    int topFrames=0;
    double baseRepeats=1.0;     // how often each clip plays in the result (1.5: once and a half)
    double topRepeats=1.0;
    QStringList steps;          // the clean-up steps done, in order: foot_lock, in_place, loop_seam, start_pose

    bool ok() const { return animation.has_value(); }
  };

  // both clips as read from BVH files (AnimFile::parseBvh), on the Second Life skeleton
  Result combine(const AnimFile::Animation& base,const AnimFile::Animation& top,const Options& options=Options());
}

#endif
