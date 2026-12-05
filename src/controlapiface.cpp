/*
 * PinglyMotion control interface - set_face (WP-27 part 1): a face expression
 * in words (smile, eyes_closed, look_left, happy ...) with a strength, instead
 * of the Bento face joints with three numbers each. The expressions and their
 * sums are in src/facepose.*; this file reads the request and makes the keys.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>

#include <cmath>

#include "animation.h"
#include "bvhnode.h"
#include "controlapi.h"
#include "easing.h"
#include "facepose.h"
#include "usersettings.h"

// in src/controlapi.cpp: the movement into a key, as the easing tiles set it
void controlSetEasingInto(Animation* animation, BVHNode* node, int frame, Easing::Preset preset);

namespace
{
  // what each part of the face shows at a frame, for the answers
  QJsonObject faceNow(Animation* animation, int frame, const QList<FacePose::Part>& setNow)
  {
    const QHash<QString, QVector3D> face = FacePose::read(animation, frame);
    QJsonObject now;
    for (FacePose::Part part : FacePose::allParts())
    {
      const FacePose::Reading reading = FacePose::readPart(face, part);
      QJsonObject entry;
      entry["expression"] = reading.key;
      if (reading.strength > 0) entry["strength"] = reading.strength;
      entry["set_now"] = setNow.contains(part);
      now[FacePose::partKey(part)] = entry;
    }
    const FacePose::Reading mood = FacePose::readMood(face);
    if (!mood.key.isEmpty()) now["mood"] = QJsonObject{{"expression", mood.key}, {"strength", mood.strength}};
    return now;
  }
}

// blink and look_at (WP-27 part 3): the face over a range of frames
QJsonObject ControlApi::setFaceOverTime(const QJsonObject& request)
{
  const bool blinking = request.contains("blink");
  if (blinking && request.contains("look_at")) return fail("Give either \"blink\" or \"look_at\", not both.");
  for (const char* other : {"expression", "reset", "strength"})
    if (request.contains(other))
      return fail(QString("\"%1\" goes with an expression, not with \"%2\". Send them in two calls.").arg(other, blinking ? "blink" : "look_at"));

  Animation* animation = m_host->animation();
  const int frames = animation->getNumberOfFrames();
  const bool protect = UserSettings::protectFirstFrame();
  const int firstAllowed = protect ? 2 : 1;

  // the range, in frame numbers from 1: the whole animation (from frame 2 when frame 1 is protected)
  int from = firstAllowed;
  int to = frames;
  for (const char* key : {"from", "to"})
  {
    if (!request.contains(key)) continue;
    const QJsonValue v = request.value(key);
    const int frame = v.toInt(0);
    if (!v.isDouble() || v.toDouble() != frame || frame < 1 || frame > frames)
      return fail(QString("\"%1\" must be a whole number from 1 to %2.").arg(key).arg(frames));
    (QString(key) == "from" ? from : to) = frame;
  }
  if (protect && from < 2)
    return fail("Frame 1 is protected: it holds the reference pose that Second Life compares the other frames against. Start at frame 2 or later, or turn off Edit > Lock the first frame.");
  if (from > to) return fail(QString("\"from\" (%1) must not be after \"to\" (%2).").arg(from).arg(to));

  QJsonObject answer;
  if (blinking)
  {
    const QJsonValue mode = request.value("blink");
    const FacePose::BlinkTiming timing = FacePose::blinkTiming(animation->fps());
    if (mode.isBool() && mode.toBool())
    {
      // one blink, from "frame" (default the current frame)
      if (request.contains("from") || request.contains("to")) return fail("\"blink\": true is one blink at \"frame\". For blinks over a range use \"blink\": \"repeat\" with \"from\" and \"to\".");
      if (const ControlResult frameSet = applyFrame(request); !frameSet.ok()) return fail(frameSet.error);
      if (const ControlResult editable = checkNotProtected(); !editable.ok()) return fail(editable.error);
      const int start = animation->getFrame();
      const int after = FacePose::blink(animation, start);
      if (after < 0)
        return fail(QString("A blink takes %1 frames here (at %2 frames per second); from frame %3 it would run past the last frame (%4). Pick an earlier frame.")
                      .arg(timing.length() + 1).arg(animation->fps()).arg(start + 1).arg(frames));
      m_host->refresh();
      answer = ok();
      answer["blinks"] = QJsonArray{start + 1};
      answer["frames"] = QJsonArray{start + 1, after};
    }
    else if (mode.isString() && mode.toString() == "repeat")
    {
      if (request.contains("frame")) return fail("\"blink\": \"repeat\" uses \"from\" and \"to\", not \"frame\".");
      double seconds = 4.0;
      if (request.contains("every"))
      {
        const QJsonValue e = request.value("every");
        if (!e.isDouble() || e.toDouble() < 1.0 || e.toDouble() > 30.0) return fail("\"every\" must be a number of seconds from 1 to 30 (default 4).");
        seconds = e.toDouble();
      }
      const QList<int> starts = FacePose::blinkStarts(from - 1, to - 1, animation->fps(), seconds);
      if (starts.isEmpty())
        return fail(QString("Frames %1 to %2 are too few for a blink spread over time; give a longer range (a blink takes %3 frames, the first starts after about %4 seconds).")
                      .arg(from).arg(to).arg(timing.length() + 1).arg(seconds / 4.0, 0, 'g', 2));
      FacePose::blinkRange(animation, from - 1, to - 1, seconds);
      m_host->refresh();
      answer = ok();
      QJsonArray list;
      for (int s : starts) list << s + 1;
      answer["blinks"] = list;
      answer["every"] = seconds;
      answer["frames"] = QJsonArray{from, to};
    }
    else return fail("\"blink\" must be true (one blink at \"frame\") or \"repeat\" (blinks every few seconds from \"from\" to \"to\").");
    answer["blink_frames"] = timing.length() + 1;
    answer["note"] = "A blink closes the lids over about 0.07 seconds, keeps them closed a moment and opens them over about 0.12 seconds; "
                     "the lids are as they were before and after. Blinks spread over time are a little irregular, so the face looks alive.";
  }
  else
  {
    // look_at: "camera" (straight ahead of the eyes at the first frame) or a point [x, y, z] in inches
    if (request.contains("frame")) return fail("\"look_at\" uses \"from\" and \"to\", not \"frame\".");
    const QJsonValue target = request.value("look_at");
    QVector3D point;
    if (target.isString() && target.toString() == "camera") point = FacePose::cameraPoint(animation, from - 1);
    else if (target.isArray() && target.toArray().size() == 3 && target.toArray().at(0).isDouble() && target.toArray().at(1).isDouble() &&
             target.toArray().at(2).isDouble())
    {
      const QJsonArray a = target.toArray();
      point = QVector3D(float(a.at(0).toDouble()), float(a.at(1).toDouble()), float(a.at(2).toDouble()));
      for (int i = 0; i < 3; ++i)
        if (!std::isfinite(point[i]) || std::abs(point[i]) > 100000.0f) return fail("\"look_at\" numbers must be inches between -100000 and 100000.");
    }
    else return fail("\"look_at\" must be \"camera\" or a point [x, y, z] in inches, in the same space as joint_positions.");
    int missed = 0;
    const int keyed = FacePose::lookAt(animation, from - 1, to - 1, point, &missed);
    m_host->refresh();
    answer = ok();
    answer["frames"] = QJsonArray{from, to};
    answer["frames_keyed"] = keyed;
    answer["point"] = QJsonArray{qRound(point.x() * 100.0) / 100.0, qRound(point.y() * 100.0) / 100.0, qRound(point.z() * 100.0) / 100.0};
    if (missed > 0) answer["out_of_reach"] = missed;
    answer["note"] = QString("The eyes keep looking at the point while the head moves: a key every quarter second and on the last frame. "
                             "They turn at most 30 degrees%1.").arg(missed > 0 ? "; where the point is further to the side the eyes stop at that limit" : "");
  }
  answer["face"] = faceNow(animation, animation->getFrame(), {});
  return answer;
}

QJsonObject ControlApi::setFace(const QJsonObject& request)
{
  if (request.contains("blink") || request.contains("look_at")) return setFaceOverTime(request);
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
  else return fail("Give \"expression\" (a word or a list of words: " + FacePose::keys().join(", ") + "), \"reset\": true, \"blink\" (true or \"repeat\") or \"look_at\" (\"camera\" or [x, y, z]).");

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
  answer["face"] = faceNow(animation, frame, used);

  QJsonObject joints;
  for (const FacePose::Write& write : writes)
    if (!missing.contains(write.joint)) joints[write.joint] = QJsonArray{write.angles.x(), write.angles.y(), write.angles.z()};
  answer["applied"] = joints;
  answer["note"] = "Face expressions turn the Bento face joints. Each Bento head is weighted by its maker, so the same expression looks "
                   "stronger or weaker on each head: tune it with strength. A head's own expression HUD can play over it in Second Life.";
  return answer;
}
