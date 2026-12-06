/*
 * PinglyMotion – foot lock for imported motion (issue #17)
 *
 * Motion from video capture slides: a foot that stands on the floor drifts
 * a few centimetres while it should stay put. Foot lock fixes that on the
 * data model of the parser (src/animfile.h), with no window and no disk:
 *
 *  1. findContacts()  the frames where each foot is planted: its ankle is
 *                     less than CONTACT_HEIGHT above the floor and moves
 *                     slower than CONTACT_SPEED. The floor is the lowest
 *                     ankle height of both feet in the clip (as in
 *                     describe_motion). Runs shorter than
 *                     MIN_CONTACT_FRAMES are not a contact, and neither is
 *                     one whose ankle strays more than MAX_CONTACT_DRIFT
 *                     from its middle (a foot dragged on purpose).
 *  2. lockFeet()      pins the ankle at one world position for each contact
 *                     (the mean of where it was), solves the leg (thigh and
 *                     shin) with an exact two-bone IK (src/twobone.h) so it reaches the pin,
 *                     and keeps the foot's own turn in the world, so the
 *                     sole stays as it was. The knee stays in the plane it
 *                     had in the clip, so it keeps pointing the same way.
 *                     The pin is blended in and out over blendFrames frames
 *                     on each side. Every other joint, and every frame
 *                     outside the contacts and their blends, is unchanged.
 *  3. liftGlides()    a foot that glides flat along the floor (heel and toe
 *                     both within GLIDE_HEIGHT of where they stand when
 *                     planted, moving faster than GLIDE_SPEED, for at least
 *                     GLIDE_DISTANCE) is lifted in a low arc over that
 *                     stretch, so it steps instead of skating. The arc
 *                     follows the distance the foot has covered: no lift
 *                     before it moves, the highest point halfway, and down
 *                     again where it arrives; LIFT_SHARE of the distance,
 *                     between LIFT_MIN and LIFT_MAX. The sole keeps its turn
 *                     in the world. lockFeet() runs it after the lock
 *                     (Options::liftGlides).
 *
 * The two-bone IK here is analytic and works on the file's channels; the
 * program's IK solver (src/iktree.*) works on the joint tree of the 3D view
 * and needs a loaded scene, which an import has not got yet.
 *
 * Joint limits: given a limits table (bin/data/SL.lim, see parseLimits()),
 * every changed angle of the thigh, shin and foot stays inside its limits,
 * or where the clip itself was already outside, no further out than the clip.
 *
 * The legs are found by name (the classic lThigh/lShin/lFoot or the Second
 * Life mHipLeft/mKneeLeft/mAnkleLeft, see Retarget::slChain()). Only
 * per-frame data is handled (Format::Bvh), like src/motioncleanup.*.
 *
 * Suggested place in an import: after MotionCleanup::resample() and
 * smooth(), before inPlace() (a walk in place has feet that slide by design).
 * The import window (src/importoptions.*) and the control command
 * import_motion use it there; Edit > Keep the feet still runs it on the open
 * animation (src/footlockopen.*).
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef FOOTLOCK_H
#define FOOTLOCK_H

#include "animfile.h"
#include "motioncleanup.h"
#include "twobone.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>
#include <QVector3D>

namespace FootLock
{
  // all thresholds in one place (metres and seconds; converted with metersPerUnit)
  // ankle above the floor, m: 2 inches, the contact height of describe_motion
  // and check_animation (src/motiondescribe.cpp, src/animcheck.cpp)
  constexpr double CONTACT_HEIGHT=2.0*0.0254;
  constexpr double CONTACT_SPEED=0.2;      // ankle speed, m/s (below check_animation's 0.5 m/s slide)
  constexpr double METERS_PER_UNIT=0.0254; // Second Life BVH files are in inches
  constexpr int MIN_CONTACT_FRAMES=3;
  // a stretch whose ankle strays further than this from its middle (m, about
  // 3 inches) is a foot dragged on purpose (a crawl, a slide), not a planted
  // foot: it is not held, because pinning it would pull the leg far away
  constexpr double MAX_CONTACT_DRIFT=0.075;
  constexpr int DEFAULT_BLEND_FRAMES=4;    // on each side of a contact
  constexpr int MAX_BLEND_FRAMES=30;
  // a glide: heel and toe within this of their planted height (m, 3/4 inch) ...
  constexpr double GLIDE_HEIGHT=0.75*0.0254;
  // ... moving faster than this along the floor (m/s) ...
  constexpr double GLIDE_SPEED=0.25;
  // ... over at least this distance (m, 2 inches)
  constexpr double GLIDE_DISTANCE=0.05;
  // the arc of a lifted glide: this share of its distance, within LIFT_MIN to LIFT_MAX (m)
  constexpr double LIFT_SHARE=0.3;
  constexpr double LIFT_MIN=0.025;
  constexpr double LIFT_MAX=0.06;

  // the limits of one joint in degrees, index 0, 1, 2 = X, Y, Z rotation
  // (src/twobone.h, shared with the hand hold of two figures)
  using Limits=TwoBone::Limits;
  using LimitTable=TwoBone::LimitTable;

  // the text of a limits file (bin/data/SL.lim: name, weight, then three
  // times axis, minimum, maximum); lines that do not fit are skipped
  LimitTable parseLimits(const QByteArray& text);

  // the limits of the program (bin/data/SL.lim, Constants::limitsFilePath()),
  // read once; empty when the file is missing or bigger than 1 MB
  const LimitTable& programLimits();

  struct Options
  {
    double metersPerUnit=METERS_PER_UNIT;
    double contactHeight=CONTACT_HEIGHT;
    double contactSpeed=CONTACT_SPEED;
    int minContactFrames=MIN_CONTACT_FRAMES;
    int blendFrames=DEFAULT_BLEND_FRAMES;   // 0 to MAX_BLEND_FRAMES
    int firstFrame=0;                       // frames before it (a start pose) are kept
    LimitTable limits;                      // empty: no limits
    bool liftGlides=true;                   // lockFeet() also lifts gliding feet
  };

  // one stretch where a foot glides flat along the floor
  struct Glide
  {
    int first=0;          // the frame it starts moving and the frame it arrives
    int last=0;
    double distance=0.0;  // along the floor, in units of the file
  };

  struct Glides
  {
    QVector<Glide> left,right;
    QString error;        // empty when it worked

    bool ok() const { return error.isEmpty(); }
    int count() const { return int(left.size()+right.size()); }
  };

  // one planted stretch of one foot
  struct Contact
  {
    int first=0;          // first and last frame, both inside the contact
    int last=0;
    QVector3D pin;        // where the ankle is held, in world units of the file
    double drift=0.0;     // how far the ankle strays from the pin along the floor (units of the file)
  };

  struct Contacts
  {
    QVector<Contact> left,right;
    double floor=0.0;     // the floor height (world Y) in units of the file
    QString error;        // empty when it worked

    bool ok() const { return error.isEmpty(); }
  };

  Contacts findContacts(const AnimFile::Animation& anim,const Options& options=Options());

  // the whole clean-up step: find the contacts and lock the feet. A clip with
  // no contact comes back unchanged.
  MotionCleanup::Result lockFeet(const AnimFile::Animation& anim,const Options& options=Options());

  // step 3 on its own: where the feet glide, and lifting them. A clip with no
  // glide (or no planted foot to measure the floor by) comes back unchanged.
  Glides findGlides(const AnimFile::Animation& anim,const Options& options=Options());
  MotionCleanup::Result liftGlides(const AnimFile::Animation& anim,const Options& options=Options());

  // helper, also for the tests: where a joint is in the world in one frame
  QVector3D worldPosition(const AnimFile::Animation& anim,int joint,int frame);
}

#endif
