/*
 * PinglyMotion - fingers in the hand's own words (see handaxes.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "handaxes.h"

#include <QJsonArray>
#include <QQuaternion>

#include <algorithm>
#include <cmath>
#include <limits>

#include "animation.h"
#include "bvhnode.h"
#include "constants.h"
#include "jointinfo.h"

namespace
{
  using HandPose::Side;
  using HandPose::fingerCount;
  using HandPose::partCount;

  constexpr double PI = 3.14159265358979323846;
  constexpr double TO_DEGREES = 180.0 / PI;

  // the twist axis is called twist only when it lies this close to the finger's length
  // (the cosine); the thumb's base joint lies at a slant to every axis
  constexpr double TWIST_SHARE = 0.6;

  const char* const FINGER_WORDS[fingerCount] = {"thumb", "index", "middle", "ring", "pinky"};

  QVector3D offsetOf(const BVHNode* node)
  {
    return node ? QVector3D(float(node->offset[0]), float(node->offset[1]), float(node->offset[2])) : QVector3D();
  }

  QString wristName(Side side)
  {
    return side == Side::Left ? QStringLiteral("lHand") : QStringLiteral("rHand");
  }

  // the End Site after a node, or nullptr
  BVHNode* endOf(BVHNode* node)
  {
    if (!node) return nullptr;
    for (int i = 0; i < node->numChildren(); ++i)
      if (node->child(i)->type == BVH_END) return node->child(i);
    return nullptr;
  }

  // the finger's tip as seen from joint "part" (0 to 2) in the open hand, in
  // that joint's own axes (which are the wrist's: a BVH rest pose has no turns)
  QVector3D restTip(Animation* animation, Side side, int finger, int part)
  {
    QVector3D tip;
    for (int p = part + 1; p < partCount; ++p)
      tip += offsetOf(HandPose::node(animation, HandPose::jointName(side, finger * partCount + p)));
    BVHNode* last = HandPose::node(animation, HandPose::jointName(side, finger * partCount + partCount - 1));
    if (BVHNode* end = endOf(last)) tip += offsetOf(end);
    else if (part == partCount - 1) tip = offsetOf(last);   // no End Site: the last bone's own direction
    return tip;
  }

  // a vector without its part along "normal" (a unit vector)
  QVector3D flatTo(const QVector3D& v, const QVector3D& normal)
  {
    return v - QVector3D::dotProduct(v, normal) * normal;
  }

  QVector3D axisVector(int axis)
  {
    return axis == 0 ? QVector3D(1, 0, 0) : (axis == 1 ? QVector3D(0, 1, 0) : QVector3D(0, 0, 1));
  }

  double angleBetween(const QQuaternion& a, const QQuaternion& b)
  {
    const double dot = std::min(1.0, std::abs(double(QQuaternion::dotProduct(a.normalized(), b.normalized()))));
    return 2.0 * std::acos(dot) * TO_DEGREES;
  }


  double round1(double v) { return std::round(v * 10.0) / 10.0; }

  // the wrist's world matrix and the world position of a finger's tip
  QVector3D worldTip(Animation* animation, Side side, int finger, const QHash<BVHNode*, QMatrix4x4>& world)
  {
    BVHNode* last = HandPose::node(animation, HandPose::jointName(side, finger * partCount + partCount - 1));
    if (!last) return QVector3D();
    if (BVHNode* end = endOf(last))
      if (world.contains(end)) return world.value(end).map(QVector3D());
    return world.value(last).map(QVector3D());
  }

  QVector3D worldJoint(Animation* animation, Side side, int row, const QHash<BVHNode*, QMatrix4x4>& world)
  {
    BVHNode* n = HandPose::node(animation, HandPose::jointName(side, row));
    return n ? world.value(n).map(QVector3D()) : QVector3D();
  }

}

namespace HandAxes
{
  Frame handFrame(Animation* animation, Side side)
  {
    Frame f;
    BVHNode* index1 = HandPose::node(animation, HandPose::jointName(side, 1 * partCount));
    BVHNode* middle1 = HandPose::node(animation, HandPose::jointName(side, 2 * partCount));
    BVHNode* pinky1 = HandPose::node(animation, HandPose::jointName(side, 4 * partCount));
    if (!index1 || !middle1 || !pinky1 || !HandPose::node(animation, wristName(side))) return f;
    f.palm = QVector3D(0, -1, 0);
    f.forward = flatTo(offsetOf(middle1) + restTip(animation, side, 2, 0), f.palm).normalized();
    f.thumbSide = flatTo(flatTo(offsetOf(index1) - offsetOf(pinky1), f.palm), f.forward).normalized();
    f.ok = !f.forward.isNull() && !f.thumbSide.isNull();
    return f;
  }

  JointAxes calibrate(Animation* animation, Side side, int row)
  {
    JointAxes out;
    out.joint = HandPose::jointName(side, row);
    BVHNode* joint = HandPose::node(animation, out.joint);
    const Frame f = handFrame(animation, side);
    if (!joint || !f.ok) return out;
    const RotationLimits limits = animation->getRotationLimits(joint);
    out.minimum = limits.minimum;
    out.maximum = limits.maximum;

    const QVector3D tip = restTip(animation, side, row / partCount, row % partCount);
    const QVector3D along = tip.normalized();
    // the axis that lies closest to the finger's own length turns it around itself (twist) and
    // never counts as the bend or the spread: a splayed finger (the pinky of the rest pose lies
    // about 45 degrees out) also curls on it, but the hand's own hinge is the other axis
    int twistAxis = 0;
    for (int axis = 1; axis < 3; ++axis)
      if (std::abs(along[axis]) > std::abs(along[twistAxis])) twistAxis = axis;
    double bestBend = 0, bestSpread = 0;
    for (int axis = 0; axis < 3; ++axis)
    {
      AxisEffect& e = out.axis[axis];
      const QVector3D moved = QQuaternion::fromAxisAndAngle(axisVector(axis), 10.0f).rotatedVector(tip);
      const QVector3D d = moved - tip;
      const double length = d.length();
      e.twist = std::abs(double(along[axis]));
      if (length > 1.0e-6)
      {
        e.bend = QVector3D::dotProduct(d, f.palm) / length;
        e.spread = QVector3D::dotProduct(d, f.thumbSide) / length;
      }
      const bool twists = axis == twistAxis && e.twist > TWIST_SHARE;
      if (twists) e.word = QStringLiteral("twist");
      else if (std::abs(e.bend) >= std::abs(e.spread)) e.word = e.bend > 0 ? QStringLiteral("bend") : QStringLiteral("back");
      else e.word = e.spread > 0 ? QStringLiteral("spread to thumb") : QStringLiteral("spread to little finger");
      if (axis == twistAxis) continue;
      if (std::abs(e.bend) > std::abs(bestBend))
      {
        bestBend = e.bend;
        out.bendAxis = axis;
      }
      if (std::abs(e.spread) > std::abs(bestSpread))
      {
        bestSpread = e.spread;
        out.spreadAxis = axis;
      }
    }
    out.bendSign = bestBend >= 0 ? 1 : -1;
    out.spreadSign = bestSpread >= 0 ? 1 : -1;
    return out;
  }

  const QVector<HandPose::Preset>& presets()
  {
    static const QVector<HandPose::Preset> list = [] {
      JointInfo info;
      if (!info.load(Constants::pinglyMotionDataPath() + QStringLiteral("/firestorm")).ok()) return QVector<HandPose::Preset>();
      return HandPose::presets(info);
    }();
    return list;
  }

  const HandPose::Preset* closed()
  {
    const QVector<HandPose::Preset>& list = presets();
    const int i = HandPose::presetIndex(list, QString::fromLatin1(HandPose::closedPreset));
    return i < 0 ? nullptr : &list[i];
  }

  double coupling(Side side, int finger)
  {
    const HandPose::Preset* c = closed();
    if (!c || finger < 0 || finger >= fingerCount) return 0.0;
    const HandPose::Hand& hand = c->hand(side);
    const double middle = angleBetween(QQuaternion(), HandPose::turnOf(hand[finger * partCount + 1]));
    const double outer = angleBetween(QQuaternion(), HandPose::turnOf(hand[finger * partCount + 2]));
    if (middle < 1.0 || outer < 1.0) return 0.0;
    return outer / middle;
  }

  QString guideTable(Animation* animation)
  {
    auto share = [](double v) { return QString::number(qRound(std::abs(v) * 100.0)) + "%"; };
    auto range = [](double lo, double hi) { return QString("%1 to %2").arg(qRound(lo)).arg(qRound(hi)); };
    QStringList lines;
    lines << "| Joint | X: + turn does | Y: + turn does | Z: + turn does | Bend to the palm | Spread to the thumb side | Range X / Y / Z |"
          << "|---|---|---|---|---|---|---|";
    const char* const AXES = "XYZ";
    for (Side side : {Side::Left, Side::Right})
      for (int row = 0; row < HandPose::jointCount; ++row)
      {
        const JointAxes j = calibrate(animation, side, row);
        if (j.bendAxis < 0) continue;
        QStringList cells{j.joint};
        for (int axis = 0; axis < 3; ++axis)
        {
          const AxisEffect& e = j.axis[axis];
          QString text = e.word;
          // a mixed turn (the thumb) says how much of each
          if (e.word != QLatin1String("twist") && std::min(std::abs(e.bend), std::abs(e.spread)) > 0.3)
            text = QString("%1 %2, %3 %4").arg(e.bend > 0 ? "bend" : "back", share(e.bend),
                                               e.spread > 0 ? "to thumb" : "to little finger", share(e.spread));
          cells << text;
        }
        cells << QString("%1%2").arg(j.bendSign > 0 ? "+" : "-").arg(AXES[j.bendAxis])
              << QString("%1%2").arg(j.spreadSign > 0 ? "+" : "-").arg(AXES[j.spreadAxis])
              << QString("%1 / %2 / %3").arg(range(j.minimum.x(), j.maximum.x()), range(j.minimum.y(), j.maximum.y()),
                                              range(j.minimum.z(), j.maximum.z()));
        lines << "| " + cells.join(" | ") + " |";
      }
    lines << QString() << "Coupling in the closed preset (Tight Grip), the outer joint's bend for each degree of the middle joint's:";
    QStringList couplings;
    for (int finger = 0; finger < fingerCount; ++finger)
      couplings << QString("%1 %2").arg(FINGER_WORDS[finger]).arg(coupling(Side::Left, finger), 0, 'f', 2);
    lines << couplings.join(", ") + ".";
    return lines.join('\n') + '\n';
  }

  const QStringList& thumbWords()
  {
    static const QStringList words{"rest", "close", "out", "across"};
    return words;
  }

  HandPose::Hand makeHand(Animation* animation, Side side, const HandPose::Hand& current, const HandRequest& request, QString& error)
  {
    const Frame f = handFrame(animation, side);
    if (!f.ok)
    {
      error = "This skeleton has no Bento finger joints.";
      return current;
    }
    HandPose::Hand hand = current;
    if (!request.preset.isEmpty())
    {
      const int i = HandPose::presetIndex(presets(), request.preset);
      if (i < 0)
      {
        error = "Unknown preset.";
        return current;
      }
      hand = presets()[i].hand(side);
    }
    const HandPose::Preset* full = closed();
    if (!full)
    {
      error = "The hand presets (data/firestorm) could not be read.";
      return current;
    }
    const HandPose::Hand& grip = full->hand(side);
    for (int finger = 0; finger < fingerCount; ++finger)
      if (request.bend[finger] >= 0)
      {
        // with a thumb word the thumb's base joint is the word's; the bend curls the two outer joints
        if (finger == 0 && !request.thumb.isEmpty())
        {
          for (int part = 1; part < partCount; ++part)
            hand[part] = HandPose::blend(grip[part], request.bend[finger] / 100.0);
        }
        else hand = HandPose::withBend(hand, grip, finger, request.bend[finger]);
      }

    if (!request.thumb.isEmpty())
    {
      if (request.thumb == QLatin1String("rest")) hand[0] = QVector3D(0, 0, 0);
      else
      {
        const QVector3D tip = restTip(animation, side, 0, 0);
        QVector3D target;
        if (request.thumb == QLatin1String("close")) target = f.forward * 0.95f + f.thumbSide * 0.3f;
        else if (request.thumb == QLatin1String("out")) target = f.thumbSide * 0.97f + f.forward * 0.26f;
        else if (request.thumb == QLatin1String("across"))
        {
          // over the palm to the little finger's base, a little into the palm
          BVHNode* thumb1 = HandPose::node(animation, HandPose::jointName(side, 0));
          BVHNode* pinky1 = HandPose::node(animation, HandPose::jointName(side, 4 * partCount));
          target = flatTo(offsetOf(pinky1) - offsetOf(thumb1), f.palm).normalized() + f.palm * 0.5f;
        }
        else
        {
          error = "Unknown thumb word.";
          return current;
        }
        hand[0] = HandPose::anglesOf(QQuaternion::rotationTo(tip.normalized(), target.normalized()));
      }
      for (int axis = 0; axis < 3; ++axis) hand[0][axis] = float(std::round(hand[0][axis] * 10.0) / 10.0) + 0.0f;
    }

    if (request.setSpread)
    {
      // index and pinky by the full angle, ring by half, middle not; away from the middle finger
      const double fan[fingerCount] = {0.0, 1.0, 0.0, -0.5, -1.0};
      for (int finger = 1; finger < fingerCount; ++finger)
      {
        const JointAxes j = calibrate(animation, side, finger * partCount);
        if (j.spreadAxis < 0) continue;
        hand[finger * partCount][j.spreadAxis] = float(j.spreadSign * fan[finger] * request.spread) + 0.0f;
      }
    }
    return hand;
  }

  HandPose::Hand readFrame(Animation* animation, Side side, int frame)
  {
    HandPose::Hand hand = HandPose::openHand();
    for (int i = 0; i < HandPose::jointCount; ++i)
      if (BVHNode* joint = HandPose::node(animation, HandPose::jointName(side, i))) hand[i] = joint->frameData(frame).rotation();
    return hand;
  }

  double spreadOf(Animation* animation, Side side, const HandPose::Hand& hand)
  {
    // the sideways turn of the index and pinky base joints, read from the axis that spreads them
    // (in the base joint's channel order it is turned first, before the bend, so it is the spread
    // whatever the bend); index towards the thumb side and pinky away from it count as wider
    double total = 0.0;
    for (int finger : {1, 4})
    {
      const JointAxes j = calibrate(animation, side, finger * partCount);
      if (j.spreadAxis < 0) return 0.0;
      const double turn = double(j.spreadSign) * double(hand[finger * partCount][j.spreadAxis]);
      total += finger == 1 ? turn : -turn;
    }
    return total / 2.0;
  }

  QJsonObject describeHand(Animation* animation, Side side, int frame, const QHash<BVHNode*, QMatrix4x4>& world)
  {
    QJsonObject out;
    const Frame f = handFrame(animation, side);
    BVHNode* wrist = HandPose::node(animation, wristName(side));
    if (!f.ok || !wrist || !HandPose::node(animation, HandPose::jointName(side, 0))) return out;

    const HandPose::Hand hand = readFrame(animation, side, frame);
    if (const HandPose::Preset* full = closed())
    {
      QJsonObject bend;
      for (int finger = 0; finger < fingerCount; ++finger)
        bend[FINGER_WORDS[finger]] = HandPose::bend(hand, full->hand(side), finger);
      out["bend"] = bend;
    }

    const double spread = spreadOf(animation, side, hand);
    out["spread"] = round1(spread);
    out["spread_word"] = spread < -5.0 ? QStringLiteral("together") : (spread > 8.0 ? QStringLiteral("spread") : QStringLiteral("normal"));

    // the nearest preset: the smallest mean turn between the joints; the open hand counts as one
    QString nearest = QStringLiteral("Open");
    double best = 0.0;
    for (int i = 0; i < HandPose::jointCount; ++i) best += angleBetween(QQuaternion(), HandPose::turnOf(hand[i]));
    best /= HandPose::jointCount;
    for (const HandPose::Preset& preset : presets())
    {
      double mean = 0.0;
      for (int i = 0; i < HandPose::jointCount; ++i)
        mean += angleBetween(HandPose::turnOf(hand[i]), HandPose::turnOf(preset.hand(side)[i]));
      mean /= HandPose::jointCount;
      if (mean < best - 1.0e-9)
      {
        best = mean;
        nearest = preset.name;
      }
    }
    out["nearest_preset"] = nearest;
    // 100 when every joint is the same, 0 at a mean difference of 45 degrees or more
    out["similarity"] = qRound(std::max(0.0, 100.0 * (1.0 - best / 45.0)));

    // contacts, measured on the fingertips in the world
    QVector3D tips[fingerCount];
    for (int finger = 0; finger < fingerCount; ++finger) tips[finger] = worldTip(animation, side, finger, world);
    QJsonArray contacts;
    for (int finger = 1; finger < fingerCount; ++finger)
      if ((tips[0] - tips[finger]).length() < TOUCH)
        contacts.append(QString("thumb tip touches %1 tip").arg(FINGER_WORDS[finger]));
    // a fingertip on the palm: in the wrist's axes, in front of the palm (towards where it faces, less
    // than PALM_DEPTH from the bones), between the wrist and the knuckles, and between the little
    // finger's and the index finger's knuckle (each with PALM_MARGIN to spare)
    const QMatrix4x4& wristWorld = world.value(wrist);
    const QMatrix4x4 toWrist = wristWorld.inverted();
    auto local = [&](const QVector3D& p, double& forward, double& across, double& depth) {
      const QVector3D l = toWrist.map(p);
      forward = QVector3D::dotProduct(l, f.forward);
      across = QVector3D::dotProduct(l, f.thumbSide);
      depth = QVector3D::dotProduct(l, f.palm);
    };
    double knuckleForward = 0, indexAcross = 0, pinkyAcross = 0, ignore = 0, a = 0;
    for (int finger = 1; finger < fingerCount; ++finger)
    {
      double forward = 0;
      local(worldJoint(animation, side, finger * partCount, world), forward, a, ignore);
      knuckleForward += forward / (fingerCount - 1);
      if (finger == 1) indexAcross = a;
      if (finger == 4) pinkyAcross = a;
    }
    for (int finger = 0; finger < fingerCount; ++finger)
    {
      double forward = 0, across = 0, depth = 0;
      local(tips[finger], forward, across, depth);
      if (forward > PALM_MARGIN && forward < knuckleForward + PALM_MARGIN && depth > 0.0 && depth < PALM_DEPTH &&
          across > pinkyAcross - PALM_MARGIN && across < indexAcross + PALM_MARGIN)
        contacts.append(QString("%1 tip on the palm").arg(FINGER_WORDS[finger]));
    }
    out["contacts"] = contacts;

    // crossing: neighbouring fingertips (index to pinky) in the wrong order across the hand
    const QVector3D across = wristWorld.mapVector(f.thumbSide).normalized();
    QJsonArray crossing;
    for (int finger = 1; finger + 1 < fingerCount; ++finger)
    {
      const double gap = QVector3D::dotProduct(tips[finger] - tips[finger + 1], across);
      if (gap < -CROSS) crossing.append(QString("%1 crosses %2").arg(FINGER_WORDS[finger], FINGER_WORDS[finger + 1]));
    }
    out["crossing"] = crossing;
    return out;
  }

  // ------------------------------------------------------------------ C5

  const char* fingerWord(int finger)
  {
    return finger >= 0 && finger < fingerCount ? FINGER_WORDS[finger] : "";
  }

  double bendOf(const JointAxes& axes, const QVector3D& angles)
  {
    return axes.bendAxis < 0 ? 0.0 : double(angles[axes.bendAxis]) * axes.bendSign;
  }

  double spreadOf(const JointAxes& axes, const QVector3D& angles)
  {
    return axes.spreadAxis < 0 ? 0.0 : double(angles[axes.spreadAxis]) * axes.spreadSign;
  }

  Range rangeOf(Animation* animation, Side side, int row, const JointAxes& axes)
  {
    Range out;
    if (axes.bendAxis < 0 || !HandPose::node(animation, axes.joint)) return out;
    const bool thumb = row / partCount == 0;
    const int part = row % partCount;
    double most = thumb ? HUMAN_BEND_THUMB[part] : HUMAN_BEND_FINGER[part];
    const double humanBack = part == 0 ? BACK_BASE : BACK_OUTER;
    double back = 0.0;
    double low = 0.0, high = 0.0;
    for (const HandPose::Preset& preset : presets())
    {
      const QVector3D angles = preset.hand(side)[row];
      most = std::max(most, bendOf(axes, angles));
      back = std::max(back, -bendOf(axes, angles));
      low = std::min(low, spreadOf(axes, angles));
      high = std::max(high, spreadOf(axes, angles));
    }
    out.bend = most + RANGE_MARGIN;
    out.back = std::max(humanBack, back + RANGE_MARGIN);
    if (thumb && axes.spreadAxis >= 0 && axes.spreadAxis != axes.bendAxis)
    {
      out.spreadLow = low - THUMB_SPREAD;
      out.spreadHigh = high + THUMB_SPREAD;
    }
    out.ok = true;
    return out;
  }
}
