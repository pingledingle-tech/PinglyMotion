/*
 * PinglyMotion control interface - set_hand (WP-02, task C2): a hand in hand
 * words (a preset, a bend per finger, a spread, a thumb word) instead of 30
 * joints with three numbers each. The sums are in src/handaxes.*; this file
 * reads the request and makes the keys.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>

#include "animation.h"
#include "bvhnode.h"
#include "controlapi.h"
#include "easing.h"
#include "handaxes.h"
#include "posedescribe.h"

// in src/controlapi.cpp: the movement into a key, as the easing tiles set it
void controlSetEasingInto(Animation* animation, BVHNode* node, int frame, Easing::Preset preset);

namespace
{
  const char* const FINGER_KEYS[HandPose::fingerCount] = {"thumb", "index", "middle", "ring", "pinky"};

  bool readPercent(const QJsonValue& value, int& out)
  {
    if (!value.isDouble()) return false;
    const double v = value.toDouble();
    if (v < 0 || v > 100) return false;
    out = qRound(v);
    return true;
  }
}

QJsonObject ControlApi::setHand(const QJsonObject& request)
{
  const QString which = request.value("hand").toString();
  if (which != QLatin1String("left") && which != QLatin1String("right") && which != QLatin1String("both"))
    return fail("\"hand\" must be left, right or both.");

  HandAxes::HandRequest wanted;
  bool anything = false;
  if (request.contains("preset"))
  {
    wanted.preset = request.value("preset").toString();
    if (HandPose::presetIndex(HandAxes::presets(), wanted.preset) < 0)
    {
      QStringList names;
      for (const HandPose::Preset& p : HandAxes::presets()) names << p.name;
      return fail("Unknown preset. Use one of: " + names.join(", ") + ".");
    }
    anything = true;
  }
  if (request.contains("bend"))
  {
    const QJsonValue bend = request.value("bend");
    int all = 0;
    if (readPercent(bend, all))
      for (int& b : wanted.bend) b = all;
    else if (bend.isObject() && !bend.toObject().isEmpty())
    {
      const QJsonObject each = bend.toObject();
      for (auto it = each.begin(); it != each.end(); ++it)
      {
        int finger = 0;
        while (finger < HandPose::fingerCount && it.key() != QLatin1String(FINGER_KEYS[finger])) ++finger;
        if (finger == HandPose::fingerCount) return fail("\"bend\" knows thumb, index, middle, ring and pinky; not \"" + it.key() + "\".");
        if (!readPercent(it.value(), wanted.bend[finger])) return fail("Each bend must be a number from 0 (straight) to 100 (Tight Grip).");
      }
    }
    else return fail("\"bend\" must be a number from 0 (straight) to 100 (Tight Grip), or {\"index\":70, ...} per finger.");
    anything = true;
  }
  if (request.contains("spread"))
  {
    const QJsonValue spread = request.value("spread");
    if (!spread.isDouble() || spread.toDouble() < HandAxes::SPREAD_MIN || spread.toDouble() > HandAxes::SPREAD_MAX)
      return fail(QString("\"spread\" must be degrees from %1 (fingers pressed together) to %2 (spread wide); 0 is straight, as the open hand.")
                    .arg(HandAxes::SPREAD_MIN).arg(HandAxes::SPREAD_MAX));
    wanted.setSpread = true;
    wanted.spread = spread.toDouble();
    anything = true;
  }
  if (request.contains("thumb"))
  {
    wanted.thumb = request.value("thumb").toString();
    if (!HandAxes::thumbWords().contains(wanted.thumb))
      return fail("\"thumb\" must be one of: " + HandAxes::thumbWords().join(", ") + ".");
    anything = true;
  }
  if (!anything) return fail("Give at least one of preset, bend, spread and thumb.");

  QString error;
  if (const ControlResult frameSet = applyFrame(request); !frameSet.ok()) return fail(frameSet.error);
  if (const ControlResult editable = checkNotProtected(); !editable.ok()) return fail(editable.error);

  Animation* animation = m_host->animation();
  const int frame = animation->getFrame();
  QList<HandPose::Side> sides;
  if (which != QLatin1String("right")) sides << HandPose::Side::Left;
  if (which != QLatin1String("left")) sides << HandPose::Side::Right;

  // every hand is made before anything changes, so a mistake changes nothing
  HandPose::Writes writes;
  for (HandPose::Side side : sides)
  {
    const HandPose::Hand now = HandAxes::readFrame(animation, side, frame);
    const HandPose::Hand hand = HandAxes::makeHand(animation, side, now, wanted, error);
    if (!error.isEmpty()) return fail(error);
    QList<int> rows;
    for (int i = 0; i < HandPose::jointCount; ++i) rows << i;
    writes += HandPose::handWrites(side, hand, rows, false);
  }

  // a new key gets the default easing (Slow both ends), as set_pose does
  QList<BVHNode*> newKeys;
  for (const HandPose::Write& write : writes)
    if (BVHNode* node = HandPose::node(animation, write.joint))
      if (!node->isKeyframe(frame)) newKeys << node;
  HandPose::apply(animation, writes);
  for (BVHNode* node : newKeys)
    if (node->isKeyframe(frame)) controlSetEasingInto(animation, node, frame, Easing::defaultPreset());
  m_host->refresh();

  QJsonObject answer = ok();
  answer["frame"] = frame + 1;
  const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(animation, frame);
  QJsonObject hands;
  for (HandPose::Side side : sides)
  {
    QJsonObject entry = HandAxes::describeHand(animation, side, frame, world);
    QJsonObject applied;
    for (const HandPose::Write& write : writes)
      if (HandPose::indexOf(write.joint) >= 0 && write.joint.endsWith(side == HandPose::Side::Left ? "Left" : "Right"))
        applied[write.joint] = QJsonArray{write.angles.x(), write.angles.y(), write.angles.z()};
    entry["applied"] = applied;
    hands[side == HandPose::Side::Left ? "lHand" : "rHand"] = entry;
  }
  answer["hands"] = hands;
  answer["note"] = "Hand poses move the Bento finger joints: mesh hands follow them. The old hand_pose of the .anim file is not used.";
  return answer;
}
