/*
 * PinglyMotion - joint_positions: where every joint is on every frame (WP-02, task A1)
 *
 * describe_pose gives the world position of six points (head, hands, feet,
 * hip) on one frame. To measure a walk (how far apart the knees are when they
 * pass, whether the foot on the floor stays calm) an assistant needs every
 * joint on every frame, the in-between frames that the easing makes included.
 * This module gives exactly that, computed by the program, plus the distance
 * between pairs of joints with its smallest and largest value, so nothing has
 * to be calculated by hand.
 *
 * Positions are the joint centres (the point a joint turns around, so lShin
 * is the knee and lFoot the ankle), in the program's units (inches) in the
 * world: x is the figure's left, y is up and z is forward, as the figure
 * stands in the start pose; the floor is y = 0 (docs/ASSISTANT_GUIDE.md).
 * The same maths as describe_pose and describe_motion
 * (PoseDescribe::worldTransforms). Nothing in the animation or the window
 * changes.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef JOINTPOSITIONS_H
#define JOINTPOSITIONS_H

#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QPair>
#include <QStringList>

class Animation;
class BVHNode;

namespace JointPositions
{
  // at most this many joint positions (joints times frames) in one answer;
  // the whole Second Life skeleton has 133 joints, so this is the whole
  // skeleton for 150 frames, or the classic joints for a 1000-frame clip
  constexpr int MAX_POSITIONS = 20000;
  // at most this many pairs
  constexpr int MAX_PAIRS = 32;

  // what the request asks for, already checked
  struct Request
  {
    QList<BVHNode*> joints;                    // in skeleton order
    QList<QPair<BVHNode*, BVHNode*>> pairs;
    int from = 0;                              // 0-based, inclusive
    int to = 0;                                // 0-based, inclusive
    bool positions = true;                     // false: only the pairs
  };

  // reads "joints", "from", "to", "pairs" and "positions" from a control
  // request; error is empty when it worked. Defaults: every joint, every
  // frame (frame 1 included), positions on.
  struct Parsed
  {
    Request request;
    QString error;
    bool ok() const { return error.isEmpty(); }
  };
  Parsed parse(Animation* animation, const QJsonObject& request);

  // the helpers parse() uses, shared with compare (src/animcompare.*):
  // a list of joint names (empty error when every name is known), a frame
  // range "from"/"to" (1-based in the request, 0-based out, defaults first
  // and last frame) and a list of pairs [["lShin","rShin"], ...]
  QString parseJoints(Animation* animation, const QJsonValue& value, QList<BVHNode*>& out);
  QString parseRange(const QJsonObject& request, int frames, int& from, int& to);
  QString parsePairs(Animation* animation, const QJsonValue& value, QList<QPair<BVHNode*, BVHNode*>>& out);
  // every joint of the skeleton that can be posed (no End Sites), parents first
  QList<BVHNode*> allJoints(Animation* animation);

  // the answer: "positions" (joint name to one [x, y, z] per frame), "pairs"
  // (each with "distance" per frame and "min" and "max" with their frame),
  // "from", "to", "frames", "joints", "units", "axes"
  QJsonObject measure(Animation* animation, const Request& request);
}

#endif
