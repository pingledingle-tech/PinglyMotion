/*
 * PinglyMotion - two figures held together: one figure's hand on a joint of
 * the other figure (WP-19)
 *
 * Couple, hug and dance poses miss when the two bodies have different shapes:
 * a hand that should rest on the partner's shoulder floats in the air or goes
 * into the body. The hold fixes that on the data model of the parser
 * (src/animfile.h), with no window:
 *
 *  1. the spot: where the held hand should be in every frame, in the scene.
 *     Spot::OnJoint is the other figure's joint itself; Spot::WhereItIs is the
 *     place of the hand in one chosen frame, measured from that joint, which
 *     then moves and turns with the joint (a hand on the back stays on the
 *     back while the partner sways).
 *  2. the arm: for every frame of the stretch the upper arm and the forearm
 *     of the held hand bend with the exact two-bone solve (src/twobone.h) so
 *     the wrist reaches the spot. The elbow stays in the plane it had, the
 *     hand keeps its own turn in the world, every angle stays inside the
 *     joint limits. A spot out of reach is followed as far as the arm is long,
 *     along the line to the spot, and counted.
 *  3. the edges: the hold blends in and out over blendFrames frames on each
 *     side of the stretch; outside it nothing changes.
 *
 * The figures stand in one scene: Placement says where (the sideways place of
 * src/figures.h, the avatar scale and the lift that puts frame 1's hip at
 * standing height, as src/animationview.cpp draws them). Frame f of the held
 * figure meets frame f of the other one, or the other's last frame when it is
 * shorter: the 3D view plays them so.
 *
 * Arms and target joints are found by name (the classic lShldr/lForeArm/lHand
 * or the Second Life mShoulderLeft/mElbowLeft/mWristLeft, Retarget::slChain()).
 * Only per-frame data is handled (Format::Bvh, as BVH::snapshot() gives it).
 *
 * On an open animation (src/figureholdopen.h) only the changed arm gets new
 * keys, merged as Edit > Keep the feet still does (src/footlockopen.h).
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef FIGUREHOLD_H
#define FIGUREHOLD_H

#include "animfile.h"
#include "twobone.h"

#include <QString>
#include <QVector3D>

#include <optional>

namespace FigureHold
{
  constexpr int DEFAULT_BLEND_FRAMES=4;   // on each side of the stretch
  constexpr int MAX_BLEND_FRAMES=30;
  // a wrist this close to its spot counts as there (units of the file; inches: 0.025 mm)
  constexpr float REACHED=1e-3f;
  // a frame whose wrist ends further than this from the spot is out of reach (inches: 1.27 cm)
  constexpr float OUT_OF_REACH=0.5f;

  enum class Hand { Left, Right };
  enum class Spot { OnJoint, WhereItIs };

  // where a figure stands in the scene: scene = (sideways, 0, 0) + scale * (file + (0, lift, 0))
  struct Placement
  {
    float sideways=0.0f;
    float lift=0.0f;
    float scale=1.0f;

    QVector3D toScene(const QVector3D& file) const;
    QVector3D toFile(const QVector3D& scene) const;
  };

  struct Options
  {
    Hand hand=Hand::Right;
    // the joint of the other figure, by its name in the file ("mShoulderLeft")
    // or by its chain name ("upperarm.L", Retarget::slChain())
    QString target;
    Spot spot=Spot::OnJoint;
    int spotFrame=0;                  // Spot::WhereItIs: the frame the spot is measured in
    int firstFrame=1;                 // the stretch, both ends inside; frame 0 is the start pose
    int lastFrame=-1;                 // -1: the last frame
    int blendFrames=DEFAULT_BLEND_FRAMES;   // 0 to MAX_BLEND_FRAMES
    Placement held;                   // the figure whose hand is held
    Placement other;                  // the figure that is held on to
    TwoBone::LimitTable limits;       // empty: no limits
  };

  struct Result
  {
    std::optional<AnimFile::Animation> animation;   // the held figure after the hold
    int held=0;          // frames whose wrist was moved toward the spot (blends included)
    int outOfReach=0;    // frames of the stretch whose wrist could not reach the spot
    QString error;       // empty when it worked

    bool ok() const { return error.isEmpty() && animation.has_value(); }
  };

  // the chain names of a hand's arm: "upperarm.L", "lowerarm.L", "hand.L"
  QString armChain(Hand hand,int part);

  // index of the joint a target names (file name first, then chain name), or -1
  int findTarget(const AnimFile::Animation& anim,const QString& target);

  // where a joint is in the scene in one frame
  QVector3D jointInScene(const AnimFile::Animation& anim,const Placement& placement,int joint,int frame);

  // where the hand should be in each frame of the held figure (index = frame), in the scene;
  // empty when options do not fit the two animations (see hold() for the error)
  std::vector<QVector3D> spots(const AnimFile::Animation& held,const AnimFile::Animation& other,const Options& options);

  // the whole step: hold the hand on the other figure
  Result hold(const AnimFile::Animation& held,const AnimFile::Animation& other,const Options& options);
}

#endif
