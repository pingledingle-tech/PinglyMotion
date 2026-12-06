/*
 * PinglyMotion - hands on the floor for a crawl (plant hands)
 *
 * A crawl made for another skeleton, or by a text-to-motion tool, comes out
 * on the Second Life skeleton with the knees on the floor and the hands in
 * the air: the arms of Second Life are short for its legs and back, so a
 * back that stays level leaves the wrists 12 to 16 inches above the floor
 * (measured on every crawl of a 1632-clip text-to-motion library, 6 Dec
 * 2026). plant() fixes that on the data model of the parser
 * (src/animfile.h), with no window and no disk:
 *
 *  1. allFours        the frames where the body is on all fours: the back
 *                     leans more than ALL_FOURS_LEAN from upright, the hip is
 *                     between LOWEST_HIP and ALL_FOURS_HIP of its standing
 *                     height (not sitting or lying), a knee is on the floor
 *                     and both arms reach down (not working in front of the
 *                     chest).
 *                     Only these frames change (with a soft edge), so a clip
 *                     that only goes down to the floor and stands up again
 *                     keeps its standing part, and a clip that is never on
 *                     all fours comes back unchanged.
 *  2. hand paths      each hand's path is moved down, as a whole, until its
 *                     low points touch the floor (the wrist of a flat hand
 *                     is WRIST_CLEARANCE above it, as in src/floorfit.cpp);
 *                     the lift of a hand that steps forward is kept. Where
 *                     a hand rests (low and slow, as the feet in
 *                     src/footlock.h) it is pinned to one spot on the floor
 *                     and laid flat, palm down, fingers forward.
 *  3. back            where the arms cannot reach their spot, the back
 *                     (abdomen and chest) bends forward just enough, and the
 *                     neck bends back by half of it so the head looks ahead.
 *  4. arms            the arms reach the spot with the exact two-bone IK of
 *                     src/twobone.h; the elbow stays in the plane it had.
 *
 * The hip and the legs never move, so the knees and feet stay where the clip
 * and src/floorfit.h put them. Joint limits (bin/data/SL.lim) are kept as in
 * src/footlock.h. Only per-frame data (Format::Bvh) on the Second Life
 * skeleton in inches is handled.
 *
 * Used by the import (src/motionimport.cpp, step "plant_hands"), the control
 * command plant_hands on the open animation, and the folder tool
 * tools/motion2sl_bvh.cpp (--plant-hands, --plant-hands-only).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef HANDPLANT_H
#define HANDPLANT_H

#include "animfile.h"
#include "motioncleanup.h"
#include "twobone.h"

#include <QString>

namespace HandPlant
{
  constexpr double ALL_FOURS_LEAN=50.0;      // degrees from upright (hip to neck)
  constexpr double ALL_FOURS_HIP=0.75;       // share of the standing hip height, at most
  constexpr double LOWEST_HIP=0.35;          // and at least (lower is sitting or lying on the floor)
  constexpr double KNEE_HEIGHT=4.5;          // inches, a knee joint on the floor is no higher
  constexpr double ARMS_DOWN=8.0;            // inches both wrists are below their shoulders, at least
  constexpr double WRIST_CLEARANCE=1.2;      // inches, the wrist of a flat hand (src/floorfit.cpp)
  constexpr double REST_HEIGHT=2.0;          // inches above the hand's own low point
  constexpr double REST_SPEED=8.0;           // inches a second (0.2 m/s, the foot lock's speed): a slower low hand rests
  constexpr int MIN_REST_FRAMES=3;
  constexpr int BLEND_FRAMES=4;
  constexpr double MAX_BEND=80.0;            // degrees the back may bend forward at most

  struct Options
  {
    int firstFrame=1;                  // frames before it (a start pose) are kept
    TwoBone::LimitTable limits;        // empty: no limits
  };

  struct Measure
  {
    int allFoursFrames=0;              // played frames on all fours
    int frames=0;                      // played frames
    double handGap=0.0;                // median wrist height above a flat hand on the floor, over the
                                       // all-fours frames and both hands (inches); 0 is on the floor
    double handSlide=0.0;              // median speed of a resting hand over the floor (inches a second)
    QString error;                     // empty when it worked

    bool ok() const { return error.isEmpty(); }
    bool onAllFours() const { return ok() && allFoursFrames>0; }
  };

  // how the hands of a clip stand: frames on all fours, how high the hands
  // are there and how much a resting hand slides
  Measure measure(const AnimFile::Animation& anim,int firstFrame=1);

  // the whole step: the clip with the hands on the floor wherever it is on
  // all fours. A clip that is never on all fours comes back unchanged.
  // bend gets the largest forward bend of the back (degrees) when not null.
  MotionCleanup::Result plant(const AnimFile::Animation& anim,const Options& options=Options(),double* bend=nullptr);
}

#endif
