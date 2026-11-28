/*
 * PinglyMotion - compare: the difference between two versions of an animation (WP-02, task A2)
 *
 * In the walk test of 26 November 2026 an assistant made three variants of a
 * walk and had to find out by hand what each one changed: it checked the
 * support foot on three frames per step and missed frames it said it had
 * checked. This module checks every frame and every joint of two versions in
 * one go, in the program, so nothing can be left out:
 *
 * - "turned": the joints whose own angles differ, with the largest difference
 *   (as one rotation, in degrees) and the frames where they differ;
 * - "moved": every joint whose world position differs (a joint moves when a
 *   joint above it turns), with the largest distance, the frame and the
 *   difference as x, y, z there; the hip position track ("hip_position")
 *   separately;
 * - "by_frame" and "changed_frames": the largest move on every frame and the
 *   frame ranges where anything differs, so frames that did not change are
 *   proven unchanged, in-between frames (soft transitions) included;
 * - "keys": key frames that only one version has and keys whose easing
 *   (the soft transition into the key) differs;
 * - "pairs": the distance between two joints in both versions, for example
 *   the knees when they pass.
 *
 * Positions are those of joint_positions (src/jointpositions.*): inches in
 * the world, x the figure's left, y up, z forward as in the start pose. A
 * difference counts from 0.5 degrees or 0.1 inches (2.5 mm), below what the
 * eye sees, so rounding in a saved file does not count as a change.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef ANIMCOMPARE_H
#define ANIMCOMPARE_H

#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>

class Animation;
class BVHNode;

namespace AnimCompare
{
  // a joint's own rotation differs from this many degrees on
  constexpr double TURN_FROM = 0.5;
  // a joint's position differs from this many inches on
  constexpr double MOVE_FROM = 0.1;
  // at most this many entries in "moved" and "turned" (the rest is counted)
  constexpr int MAX_LISTED = 40;
  // at most this many frames in each key list
  constexpr int MAX_KEY_FRAMES = 20;

  struct Options
  {
    QString baseName;                           // as the answer names the versions
    QString variantName;
    QList<BVHNode*> joints;                     // of the variant; empty: every joint
    QList<QPair<QString, QString>> pairs;       // joint names
    int from = -1;                              // 0-based; -1: first frame
    int to = -1;                                // 0-based; -1: last frame both have
  };

  // compares "variant" with "base" (differences are variant minus base) on
  // the frames both have; error text in "error" and ok false when the request
  // does not fit (a range past the shorter version)
  QJsonObject compare(Animation* base, Animation* variant, const Options& options);

  // the easing name of the movement into the key at "frame" (0-based), as
  // the keys command gives it: linear, ease-in, ease-out, ease-in-out,
  // ease-out-overshoot, constant or custom
  QString keyEasing(Animation* animation, BVHNode* node, int frame);
}

#endif
