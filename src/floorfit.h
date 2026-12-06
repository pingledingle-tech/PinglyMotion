/*
 * PinglyMotion - put the feet on the floor (floor fit)
 *
 * Second Life plays the hip of every frame relative to the hip of frame 1:
 * frame 1 stands at standing height, and every other frame goes up or down
 * by its difference from frame 1. A clip whose first frame of motion is not
 * standing straight (a crawl, a kneel, a squat, a walk with bent knees) and
 * whose start pose took the hip height of that frame then floats, and one
 * whose hip starts too low sinks. The retarget of another skeleton
 * (src/retarget.cpp) puts the first frame of the source at the standing
 * height of Second Life, so every text-to-motion clip that did not start
 * standing came out floating or sinking.
 *
 * fit() moves the hip of the played frames (from firstFrame on) up or down by
 * one amount, the same for every frame, so the lowest point of the body over
 * the clip touches the floor that frame 1 stands on: the floor under the
 * soles when the legs hang straight down from the hip of frame 1, the same
 * floor check_animation uses (src/animcheck.cpp). The body points and how
 * far each is above the floor when it touches it (a knee on the floor has
 * its joint about 2 inches up) are in floorfit.cpp. A dip that lasts fewer
 * than MIN_DIP_FRAMES frames is not taken as the floor, so one bad frame
 * does not lift the whole clip. Turns are never changed; nothing else moves.
 *
 * Only per-frame data (Format::Bvh) on the Second Life skeleton (hip, thighs,
 * shins and feet by their Second Life names) in inches is handled; the input
 * is not changed. Used by the import (src/motionimport.cpp, step "floor") and
 * the folder tool tools/motion2sl_bvh.cpp (--floor-only, --report).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef FLOORFIT_H
#define FLOORFIT_H

#include "animfile.h"
#include "motioncleanup.h"

#include <QString>

namespace FloorFit
{
  // a dip under the floor must last this many frames to count as the floor
  constexpr int MIN_DIP_FRAMES=3;
  // a clip whose lowest point is less than this far from the floor counts as on the floor (inches)
  constexpr double TOLERANCE=1.0;

  struct Measure
  {
    double gap=0.0;       // lowest point over the played frames above the floor (inches); negative: under it
    int lowestFrame=-1;   // the frame (0-based) of that lowest point
    QString lowestPart;   // the body part that is lowest there: feet, ankle, knee, hand, elbow, hip, chest or head
    QString error;        // empty when it worked

    bool ok() const { return error.isEmpty(); }
    bool floating() const { return ok() && gap>TOLERANCE; }
    bool sinking() const { return ok() && gap<-TOLERANCE; }
  };

  // how far the lowest point of the played frames (firstFrame to the last) is
  // from the floor of frame 1
  Measure measure(const AnimFile::Animation& anim,int firstFrame=1);

  // the same animation with the hip of frames firstFrame..last moved up or
  // down so that gap becomes 0. shift gets the amount (inches, + is up).
  MotionCleanup::Result fit(const AnimFile::Animation& anim,int firstFrame=1,double* shift=nullptr);
}

#endif
