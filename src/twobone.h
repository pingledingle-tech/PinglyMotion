/*
 * PinglyMotion - the exact two-bone limb solve, shared by foot lock and the
 * hand hold of two figures
 *
 * A limb of three joints (thigh, shin, foot or upper arm, forearm, hand) is
 * moved so that the end joint reaches a target, on the data model of the
 * parser (src/animfile.h), one frame at a time:
 *
 *  1. the middle joint (knee, elbow) bends in the plane it already has, so
 *     that top to end has the length of top to target;
 *  2. the whole limb swings about the top joint onto the target;
 *  3. the end joint gets the turn in the world it is given (the foot's sole,
 *     the hand's turn), so it does not tilt with the limb.
 *
 * Every written angle is the one nearest to the clip's own (whole turns of
 * 360 degrees added) and stays inside the joint's limits; where the clip was
 * already outside, no further out than the clip. A limb whose bones lie in
 * one line bends about the axis the caller gives (the knee's minus X, the
 * elbow's plus or minus Y).
 *
 * src/footlock.* (WP-12) and src/figurehold.* (WP-19) use it; the program's
 * own IK solver (src/iktree.*) works on the joint tree of the 3D view.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef TWOBONE_H
#define TWOBONE_H

#include "animfile.h"

#include <QHash>
#include <QQuaternion>
#include <QString>
#include <QVector3D>

#include <vector>

namespace TwoBone
{
  constexpr double PI=3.14159265358979323846;
  // a limb is held back from being quite straight (share of its two bones)
  constexpr double REACH_SHARE=0.995;

  // the limits of one joint in degrees, index 0, 1, 2 = X, Y, Z rotation
  struct Limits
  {
    float minimum[3]={-180.0f,-180.0f,-180.0f};
    float maximum[3]={180.0f,180.0f,180.0f};
  };
  using LimitTable=QHash<QString,Limits>;

  // three joints, each the parent of the next; -1 when not found
  struct Limb
  {
    int top=-1;
    int middle=-1;
    int end=-1;

    bool found() const { return top>=0 && middle>=0 && end>=0; }
  };

  // the value indices of a joint's rotation channels in file order and their
  // axes (0 X, 1 Y, 2 Z), when it has exactly three different ones
  bool rotationChannels(const AnimFile::Joint& joint,int index[3],int axis[3]);

  // the limb whose three joints have these Second Life chain names (for
  // example "thigh.L", "calf.L", "foot.L"; Retarget::slChain()), each the
  // parent of the next, the top one not the root, all with three turn channels
  Limb findLimb(const AnimFile::Animation& anim,const QString& top,const QString& middle,const QString& end);

  // world turns and positions of all joints in one frame, channels in file
  // order (the same as the program and src/retarget.cpp), in units of the file
  void forward(const AnimFile::Animation& anim,int frame,std::vector<QQuaternion>& world,std::vector<QVector3D>& pos);

  // write a local turn to a joint's rotation channels in frame of out: the
  // angles nearest to anim's own in that frame, inside the limits
  void writeTurn(AnimFile::Animation& out,const AnimFile::Animation& anim,int joint,int frame,const QQuaternion& local,
                 const LimitTable& limits);

  // move the limb in frame of out so its end joint reaches target (world
  // units of the file). world and pos are forward() of out in that frame;
  // endWorld is the turn in the world the end joint gets; straightAxis the
  // bend axis (world) when the limb is straight
  void solve(AnimFile::Animation& out,const AnimFile::Animation& anim,const Limb& limb,int frame,const QVector3D& target,
             const QQuaternion& endWorld,const QVector3D& straightAxis,const std::vector<QQuaternion>& world,
             const std::vector<QVector3D>& pos,const LimitTable& limits);

  // the share of the way to toTarget (at most weight) that the limb can
  // follow from where its end is now, along that line, without being longer
  // than REACH_SHARE of its two bones; 0 when it cannot follow at all
  float reachable(const Limb& limb,const std::vector<QVector3D>& pos,const QVector3D& toTarget,float weight);

  // smooth 0 to 1 for x from 0 to 1 (3x² - 2x³)
  float smoothstep(float x);
}

#endif
