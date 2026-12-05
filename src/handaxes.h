/*
 * PinglyMotion - fingers in the hand's own words (WP-02, part C: C1 to C3)
 *
 * The finger joints turn around the program's X, Y and Z axes, and which of
 * them bends a finger, which spreads it and which twists it, and with which
 * sign, differs between the hands and between the thumb and the four fingers
 * (docs/ASSISTANT_GUIDE.md, calibration table). An AI that sets 30 joints
 * with three numbers each gets the signs wrong. This module turns the
 * skeleton into the hand's own directions and works in them:
 *
 *  - C1, calibrate(): for every finger joint and axis, how far a + turn moves
 *    the tip towards the palm (bend), towards the thumb side (spread) or turns
 *    the finger around its own length (twist), measured on the skeleton itself
 *    in the open hand; with the joint's limits and how the outer joint follows
 *    the middle joint in the closed preset (the coupling);
 *  - C2, makeHand(): the hand that set_hand asks for, from a preset, a bend
 *    per finger (0 to 100, the same as the Hands tab's Bend each finger:
 *    100 is Tight Grip), a spread in degrees and a thumb word;
 *  - C3, describeHand(): the numbers describe_pose adds per hand: bend per
 *    finger, spread, the nearest preset and how alike, the contacts (thumb tip
 *    to a fingertip, a fingertip on the palm) and crossing fingers.
 *
 * The hand's directions, in the wrist joint's own axes (in the open hand
 * every finger joint has those same axes, because a BVH skeleton has no turn
 * in its rest pose):
 *  - palm: the wrist's -Y, the way describe_pose's "palm" faces;
 *  - forward: from the wrist to the middle fingertip, flat to the palm;
 *  - thumb side: from the little finger's base to the index finger's base,
 *    flat to the palm and square to forward.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef HANDAXES_H
#define HANDAXES_H

#include <QHash>
#include <QJsonObject>
#include <QMatrix4x4>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QVector3D>

#include "handpose.h"

class Animation;
class BVHNode;

namespace HandAxes
{
  using HandPose::Side;

  // the hand's directions in the wrist's own axes (unit vectors); ok is false
  // when the skeleton lacks the finger joints
  struct Frame
  {
    QVector3D palm, forward, thumbSide;
    bool ok = false;
  };
  Frame handFrame(Animation* animation, Side side);

  // ------------------------------------------------------------------ C1

  // what a + turn of 10 degrees around one axis does to the tip of the finger
  // (the End Site after joint 3), as shares of the tip's move: towards the
  // palm (bend, negative is backwards), towards the thumb side (spread,
  // negative is towards the little finger) and along the finger (the rest);
  // twist is how close the axis lies to the finger's own length (1: the
  // finger turns around itself, the tip hardly moves)
  struct AxisEffect
  {
    double bend = 0, spread = 0, twist = 0;
    QString word;      // "bend", "back", "spread to thumb", "spread to little finger" or "twist"
  };
  struct JointAxes
  {
    QString joint;               // mHandIndex2Left
    AxisEffect axis[3];          // X, Y, Z
    int bendAxis = -1;           // the axis that bends most (0, 1, 2), -1 when the joint is missing
    int bendSign = 0;            // +1 or -1: the sign that bends towards the palm
    int spreadAxis = -1;
    int spreadSign = 0;          // the sign that moves the tip towards the thumb side
    QVector3D minimum, maximum;  // the joint's limits (SL.lim)
  };
  JointAxes calibrate(Animation* animation, Side side, int row);

  // the outer joint's bend divided by the middle joint's in the closed preset,
  // per finger (thumb included); 0 when either does not bend
  double coupling(Side side, int finger);

  // the nine presets of the Hands tab (bin/data/firestorm), read once; empty
  // when the data folder cannot be read
  const QVector<HandPose::Preset>& presets();
  // the closed preset (Tight Grip), or nullptr
  const HandPose::Preset* closed();

  // the table of docs/ASSISTANT_GUIDE.md "Hand axes" (Markdown, one row per
  // joint of the left and the right hand), made from calibrate() on the
  // skeleton of animation
  QString guideTable(Animation* animation);

  // ------------------------------------------------------------------ C2

  // the thumb words of set_hand: rest (every angle 0, as the open hand),
  // close (against the side of the index finger, pointing along the fingers),
  // out (straight out to the thumb side, flat to the palm, as in Thumbs Up)
  // and across (over the palm towards the base of the little finger)
  const QStringList& thumbWords();

  // the four base joints' spread: index towards the thumb side by the full
  // angle, middle not, ring by half, pinky by the full angle, both away
  // from the middle; degrees
  inline constexpr double SPREAD_MIN = -15.0;
  inline constexpr double SPREAD_MAX = 25.0;
  // the four base joints' sideways axes on this skeleton (calibrate()), for
  // HandPose::withSpread() and HandPose::spread(); the Hands tab's Spread the
  // fingers slider gets them from the window
  HandPose::SpreadAxes spreadAxes(Animation* animation, Side side);

  struct HandRequest
  {
    QString preset;                 // empty: start from the hand as it is
    int bend[HandPose::fingerCount] = {-1, -1, -1, -1, -1};   // -1: leave as it is
    bool setSpread = false;
    double spread = 0;
    QString thumb;                  // empty: leave as it is
  };
  // the new hand; error is set (and the hand unchanged) on a bad request
  HandPose::Hand makeHand(Animation* animation, Side side, const HandPose::Hand& current,
                          const HandRequest& request, QString& error);

  // ------------------------------------------------------------------ C3

  // contact limits in the program's units (inches): a thumb tip within TOUCH
  // of a fingertip touches it; a fingertip lies on the palm when, in the
  // wrist's axes, it is in front of the palm by less than PALM_DEPTH and
  // between the wrist and the knuckles and between the little finger's and
  // the index finger's knuckle, each with PALM_MARGIN to spare; two
  // neighbouring fingertips whose order across the hand turns round by more
  // than CROSS are crossed. Measured on the presets: the Okay thumb and index
  // tips are 0.5 apart, the Tight Grip fingertips 0.9 to 1.7 in front of the palm.
  inline constexpr double TOUCH = 0.8;
  inline constexpr double PALM_DEPTH = 2.2;
  inline constexpr double PALM_MARGIN = 0.3;
  inline constexpr double CROSS = 0.15;

  // the hand's angles at a 0-based frame; a joint the skeleton lacks reads 0
  HandPose::Hand readFrame(Animation* animation, Side side, int frame);

  // the spread of a hand in degrees, as set_hand's "spread" means it: the mean
  // of the index base joint's sideways turn towards the thumb side and the
  // pinky's away from it (0 in the open hand)
  double spreadOf(Animation* animation, Side side, const HandPose::Hand& hand);

  // the C3 part of describe_pose's hand: bend, spread, spread_word,
  // nearest_preset, similarity, contacts and crossing; empty when the
  // skeleton lacks the finger joints
  QJsonObject describeHand(Animation* animation, Side side, int frame, const QHash<BVHNode*, QMatrix4x4>& world);

  // ------------------------------------------------------------------ C5

  // the words of the fingers, "thumb" to "pinky"
  const char* fingerWord(int finger);

  // How far a finger joint may go before check_animation warns (C5), in
  // degrees: "bend" towards the palm and "back" away from it, measured on
  // the joint's bend axis (calibrate()); for the thumb also its spread axis.
  // bend is the larger of the human range (docs/ASSISTANT_GUIDE.md, finger
  // guide) and the furthest a Hands tab preset goes, plus RANGE_MARGIN; back
  // is BACK_BASE or BACK_OUTER, or the furthest preset plus RANGE_MARGIN when
  // that is more; the thumb's spread is the presets' span plus THUMB_SPREAD
  // on both sides. So a preset never warns.
  inline constexpr double HUMAN_BEND_THUMB[3] = {61.0, 61.0, 81.0};    // base, middle, outer
  inline constexpr double HUMAN_BEND_FINGER[3] = {87.0, 107.0, 70.0};
  inline constexpr double BACK_BASE = 30.0;      // base joints bend back about this far
  inline constexpr double BACK_OUTER = 10.0;     // the middle and outer joints hardly bend back
  inline constexpr double THUMB_SPREAD = 30.0;   // the thumb's sideways turn beyond the presets
  inline constexpr double RANGE_MARGIN = 15.0;
  struct Range
  {
    double bend = 0, back = 0;                   // both positive
    double spreadLow = 0, spreadHigh = 0;        // thumb only; 0 and 0 for the fingers
    bool ok = false;                             // false when the joint is missing
  };
  Range rangeOf(Animation* animation, Side side, int row, const JointAxes& axes);

  // the bend (towards the palm, negative is backwards) and the spread
  // (towards the thumb side) of one joint's angles, in degrees
  double bendOf(const JointAxes& axes, const QVector3D& angles);
  double spreadOf(const JointAxes& axes, const QVector3D& angles);
}

#endif
