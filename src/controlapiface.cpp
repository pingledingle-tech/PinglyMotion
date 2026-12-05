/*
 * PinglyMotion control interface - set_face (WP-27 part 1): a face expression
 * in words (smile, eyes_closed, look_left, happy ...) with a strength, instead
 * of the Bento face joints with three numbers each. The expressions and their
 * sums are in src/facepose.*; this file reads the request and makes the keys.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>

#include "animation.h"
#include "bvhnode.h"
#include "controlapi.h"
#include "easing.h"
#include "facepose.h"

// in src/controlapi.cpp: the movement into a key, as the easing tiles set it
void controlSetEasingInto(Animation* animation, BVHNode* node, int frame, Easing::Preset preset);

QJsonObject ControlApi::setFace(const QJsonObject& request)
{
  // "expression": one word or a list of words, each for other parts of the face
  QStringList words;
  const QJsonValue value = request.value("expression");
  if (value.isString()) words << value.toString();
  else if (value.isArray() && !value.toArray().isEmpty())
  {
    for (const QJsonValue& v : value.toArray())
    {
      if (!v.isString()) return fail("\"expression\" must be a word or a list of words.");
      words << v.toString();
    }
  }
  else if (request.contains("reset"))
  {
    if (!request.value("reset").isBool() || !request.value("reset").toBool()) return fail("\"reset\" must be true.");
  }
  else return fail("Give \"expression\" (a word or a list of words: " + FacePose::keys().join(", ") + ") or \"reset\": true.");

  if (request.contains("reset") && !words.isEmpty()) return fail("Give either \"expression\" or \"reset\", not both.");

  int strength = 100;
  if (request.contains("strength"))
  {
    const QJsonValue s = request.value("strength");
    if (!s.isDouble() || s.toDouble() < 0 || s.toDouble() > 100) return fail("\"strength\" must be a number from 0 (no change from neutral) to 100 (the full expression).");
    strength = qRound(s.toDouble());
  }

  // every word is checked before anything changes, so a mistake changes nothing
  FacePose::Writes writes;
  QList<FacePose::Part> used;
  QStringList applied;
  for (const QString& word : words)
  {
    const int index = FacePose::indexOf(word);
    if (index < 0) return fail("Unknown expression \"" + word + "\". Use one of: " + FacePose::keys().join(", ") + ".");
    const FacePose::Expression& expression = FacePose::expressions().at(index);
    for (FacePose::Part part : expression.parts)
    {
      if (used.contains(part))
        return fail("Two expressions set the " + FacePose::partKey(part) + ". Give one expression per part of the face (mouth, eyes, brows, look).");
      used << part;
    }
    writes += FacePose::writes(expression, strength);
    applied << expression.key;
  }
  if (words.isEmpty())
  {
    used = FacePose::allParts();
    writes = FacePose::resetWrites(used);
  }

  if (const ControlResult frameSet = applyFrame(request); !frameSet.ok()) return fail(frameSet.error);
  if (const ControlResult editable = checkNotProtected(); !editable.ok()) return fail(editable.error);

  Animation* animation = m_host->animation();
  const int frame = animation->getFrame();

  // a new key gets the default easing (Slow both ends), as set_pose and set_hand do
  QList<BVHNode*> newKeys;
  QStringList missing;
  for (const FacePose::Write& write : writes)
  {
    BVHNode* node = HandPose::node(animation, write.joint);
    if (!node) missing << write.joint;
    else if (!node->isKeyframe(frame)) newKeys << node;
  }
  const int changed = HandPose::apply(animation, writes);
  for (BVHNode* node : newKeys)
    if (node->isKeyframe(frame)) controlSetEasingInto(animation, node, frame, Easing::defaultPreset());
  m_host->refresh();

  QJsonObject answer = ok();
  answer["frame"] = frame + 1;
  answer["expressions"] = QJsonArray::fromStringList(applied);
  answer["strength"] = words.isEmpty() ? 0 : strength;
  answer["joints_keyed"] = changed;
  if (!missing.isEmpty()) answer["missing_joints"] = QJsonArray::fromStringList(missing);

  // what each part of the face shows now
  const QHash<QString, QVector3D> face = FacePose::read(animation, frame);
  QJsonObject now;
  for (FacePose::Part part : FacePose::allParts())
  {
    const FacePose::Reading reading = FacePose::readPart(face, part);
    QJsonObject entry;
    entry["expression"] = reading.key;
    if (reading.strength > 0) entry["strength"] = reading.strength;
    entry["set_now"] = used.contains(part);
    now[FacePose::partKey(part)] = entry;
  }
  answer["face"] = now;

  QJsonObject joints;
  for (const FacePose::Write& write : writes)
    if (!missing.contains(write.joint)) joints[write.joint] = QJsonArray{write.angles.x(), write.angles.y(), write.angles.z()};
  answer["applied"] = joints;
  answer["note"] = "Face expressions turn the Bento face joints. Each Bento head is weighted by its maker, so the same expression looks "
                   "stronger or weaker on each head: tune it with strength. A head's own expression HUD can play over it in Second Life.";
  return answer;
}
