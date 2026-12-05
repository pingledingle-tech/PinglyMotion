/*
 * PinglyMotion - ready-made face expressions on the Bento face joints (WP-27)
 *
 * See facepose.h for the axes and the rules. The angles below were chosen
 * from how the skin of the Ruth2 v4 and Max bodies moves when each face joint
 * turns (tests/facepose measures it), and each stays inside bin/data/SL.lim.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "facepose.h"

#include <cmath>

#include "animation.h"
#include "bvhnode.h"
#include "posedescribe.h"
#include "skeletonwalk.h"

namespace FacePose
{
  namespace
  {
    using Angles = QHash<QString, QVector3D>;

    // adds the mirror image of every "...Left" joint as "...Right"
    Angles both(const Angles& leftAndMiddle)
    {
      Angles out = leftAndMiddle;
      for (auto it = leftAndMiddle.begin(); it != leftAndMiddle.end(); ++it)
        if (it.key().endsWith(QLatin1String("Left"))) out[otherSide(it.key())] = mirrored(it.value());
      return out;
    }

    // the same turn on both eyes and on the alternative eyes (where the eyes look)
    Angles eyes(const QVector3D& turn)
    {
      return Angles{{"mEyeLeft", turn}, {"mEyeRight", turn}, {"mFaceEyeAltLeft", turn}, {"mFaceEyeAltRight", turn}};
    }

    Angles merged(std::initializer_list<Angles> parts)
    {
      Angles out;
      for (const Angles& part : parts)
        for (auto it = part.begin(); it != part.end(); ++it) out[it.key()] = it.value();
      return out;
    }

    // ---- mouth (left side and middle; the right side is the mirror image)
    const Angles SMILE = both({{"mFaceLipCornerLeft", {0, 8, 16}}, {"mFaceCheekUpperLeft", {-8, 0, 0}}});
    const Angles BIG_SMILE = both({{"mFaceJaw", {6, 0, 0}}, {"mFaceLipCornerLeft", {0, 12, 24}}, {"mFaceCheekUpperLeft", {-14, 0, 0}},
                                   {"mFaceLipUpperLeft", {-6, 0, 0}}, {"mFaceLipUpperCenter", {-4, 0, 0}}});
    const Angles FROWN = both({{"mFaceLipCornerLeft", {0, -4, -16}}, {"mFaceLipLowerCenter", {-6, 0, 0}}});
    const Angles OPEN = {{"mFaceJaw", {16, 0, 0}}};
    const Angles SHOUT = both({{"mFaceJaw", {28, 0, 0}}, {"mFaceLipCornerLeft", {0, 8, -4}}, {"mFaceLipUpperLeft", {-8, 0, 0}},
                               {"mFaceLipUpperCenter", {-6, 0, 0}}});
    const Angles POUT = both({{"mFaceLipCornerLeft", {0, -14, 0}}, {"mFaceLipUpperCenter", {-4, 0, 0}}, {"mFaceLipLowerCenter", {-4, 0, 0}}});
    const Angles SOFT_FROWN = both({{"mFaceLipCornerLeft", {0, -2, -8}}});

    // ---- eyes (the lids)
    const Angles CLOSED = both({{"mFaceEyeLidUpperLeft", {30, 0, 0}}, {"mFaceEyeLidLowerLeft", {-8, 0, 0}}});
    const Angles HALF_CLOSED = both({{"mFaceEyeLidUpperLeft", {15, 0, 0}}});
    const Angles WIDE = both({{"mFaceEyeLidUpperLeft", {-12, 0, 0}}, {"mFaceEyeLidLowerLeft", {6, 0, 0}}});
    const Angles SQUINT = both({{"mFaceEyeLidUpperLeft", {10, 0, 0}}, {"mFaceEyeLidLowerLeft", {-14, 0, 0}}});
    const Angles WINK_LEFT = {{"mFaceEyeLidUpperLeft", {30, 0, 0}}, {"mFaceEyeLidLowerLeft", {-8, 0, 0}}};
    const Angles WINK_RIGHT = {{"mFaceEyeLidUpperRight", mirrored({30, 0, 0})}, {"mFaceEyeLidLowerRight", mirrored({-8, 0, 0})}};
    const Angles SMILING_EYES = both({{"mFaceEyeLidLowerLeft", {-8, 0, 0}}});
    const Angles SAD_EYES = both({{"mFaceEyeLidUpperLeft", {10, 0, 0}}});
    const Angles ANGRY_EYES = both({{"mFaceEyeLidUpperLeft", {8, 0, 0}}, {"mFaceEyeLidLowerLeft", {-8, 0, 0}}});

    // ---- brows
    const Angles RAISED = both({{"mFaceEyebrowInnerLeft", {-14, 0, 0}}, {"mFaceEyebrowCenterLeft", {-14, 0, 0}},
                                {"mFaceEyebrowOuterLeft", {-12, 0, 0}}, {"mFaceForeheadLeft", {-8, 0, 0}}, {"mFaceForeheadCenter", {-8, 0, 0}}});
    const Angles ANGRY_BROWS = both({{"mFaceEyebrowInnerLeft", {14, -8, 0}}, {"mFaceEyebrowCenterLeft", {8, 0, 0}}, {"mFaceEyebrowOuterLeft", {-4, 0, 0}}});
    const Angles SAD_BROWS = both({{"mFaceEyebrowInnerLeft", {-16, -4, 0}}, {"mFaceEyebrowCenterLeft", {-4, 0, 0}}, {"mFaceEyebrowOuterLeft", {8, 0, 0}}});

    QVector<Expression> makeExpressions()
    {
      const QList<Part> face = {Part::Mouth, Part::Eyes, Part::Brows};
      return {
        {"smile", "Smile", {Part::Mouth}, SMILE},
        {"big_smile", "Big smile", {Part::Mouth}, BIG_SMILE},
        {"frown", "Frown", {Part::Mouth}, FROWN},
        {"open_mouth", "Open mouth", {Part::Mouth}, OPEN},
        {"shout", "Shout", {Part::Mouth}, SHOUT},
        {"pout", "Pout", {Part::Mouth}, POUT},
        {"neutral_mouth", "Neutral mouth", {Part::Mouth}, {}},

        {"eyes_closed", "Eyes closed", {Part::Eyes}, CLOSED},
        {"half_closed", "Half closed", {Part::Eyes}, HALF_CLOSED},
        {"wide_eyes", "Wide eyes", {Part::Eyes}, WIDE},
        {"squint", "Squint", {Part::Eyes}, SQUINT},
        {"wink_left", "Wink left", {Part::Eyes}, WINK_LEFT},
        {"wink_right", "Wink right", {Part::Eyes}, WINK_RIGHT},
        {"eyes_open", "Eyes open", {Part::Eyes}, {}},

        {"brows_raised", "Brows raised", {Part::Brows}, RAISED},
        {"angry_brows", "Angry brows", {Part::Brows}, ANGRY_BROWS},
        {"sad_brows", "Sad brows", {Part::Brows}, SAD_BROWS},
        {"neutral_brows", "Neutral brows", {Part::Brows}, {}},

        {"look_left", "Look left", {Part::Look}, eyes({0, 25, 0})},
        {"look_right", "Look right", {Part::Look}, eyes({0, -25, 0})},
        {"look_up", "Look up", {Part::Look}, eyes({-15, 0, 0})},
        {"look_down", "Look down", {Part::Look}, eyes({15, 0, 0})},
        {"look_ahead", "Look ahead", {Part::Look}, {}},

        {"happy", "Happy", face, merged({SMILE, SMILING_EYES})},
        {"sad", "Sad", face, merged({FROWN, SAD_EYES, SAD_BROWS})},
        {"angry", "Angry", face, merged({SOFT_FROWN, ANGRY_EYES, ANGRY_BROWS})},
        {"surprised", "Surprised", face, merged({Angles{{"mFaceJaw", {14, 0, 0}}}, WIDE, RAISED})},
        {"neutral", "Neutral", face, {}},
      };
    }

    QVector3D blended(const QVector3D& full, int strength)
    {
      const QVector3D a = HandPose::blend(full, qBound(0, strength, 100) / 100.0);
      // whole hundredths of a degree, so a key reads back the same
      return QVector3D(std::round(a.x() * 100.0f) / 100.0f, std::round(a.y() * 100.0f) / 100.0f, std::round(a.z() * 100.0f) / 100.0f);
    }
  }

  QString partKey(Part part)
  {
    switch (part)
    {
      case Part::Mouth: return QStringLiteral("mouth");
      case Part::Eyes: return QStringLiteral("eyes");
      case Part::Brows: return QStringLiteral("brows");
      case Part::Look: return QStringLiteral("look");
    }
    return QString();
  }

  QList<Part> allParts()
  {
    return {Part::Mouth, Part::Eyes, Part::Brows, Part::Look};
  }

  const QStringList& partJoints(Part part)
  {
    static const QStringList mouth = {"mFaceJaw", "mFaceChin", "mFaceLipCornerLeft", "mFaceLipCornerRight",
                                      "mFaceLipUpperLeft", "mFaceLipUpperRight", "mFaceLipUpperCenter",
                                      "mFaceLipLowerLeft", "mFaceLipLowerRight", "mFaceLipLowerCenter",
                                      "mFaceCheekUpperLeft", "mFaceCheekUpperRight", "mFaceCheekLowerLeft", "mFaceCheekLowerRight"};
    static const QStringList lids = {"mFaceEyeLidUpperLeft", "mFaceEyeLidUpperRight", "mFaceEyeLidLowerLeft", "mFaceEyeLidLowerRight"};
    static const QStringList brows = {"mFaceEyebrowInnerLeft", "mFaceEyebrowInnerRight", "mFaceEyebrowCenterLeft", "mFaceEyebrowCenterRight",
                                      "mFaceEyebrowOuterLeft", "mFaceEyebrowOuterRight", "mFaceForeheadLeft", "mFaceForeheadRight",
                                      "mFaceForeheadCenter"};
    static const QStringList look = {"mEyeLeft", "mEyeRight", "mFaceEyeAltLeft", "mFaceEyeAltRight"};
    switch (part)
    {
      case Part::Mouth: return mouth;
      case Part::Eyes: return lids;
      case Part::Brows: return brows;
      case Part::Look: return look;
    }
    return mouth;
  }

  bool partOf(const QString& joint, Part* part)
  {
    for (Part p : allParts())
      if (partJoints(p).contains(joint))
      {
        if (part) *part = p;
        return true;
      }
    return false;
  }

  const QVector<Expression>& expressions()
  {
    static const QVector<Expression> all = makeExpressions();
    return all;
  }

  int indexOf(const QString& keyOrName)
  {
    const QVector<Expression>& all = expressions();
    for (int i = 0; i < all.size(); ++i)
      if (all[i].key.compare(keyOrName, Qt::CaseInsensitive) == 0 || all[i].name.compare(keyOrName, Qt::CaseInsensitive) == 0) return i;
    return -1;
  }

  QStringList keys()
  {
    QStringList out;
    for (const Expression& e : expressions()) out << e.key;
    return out;
  }

  QVector3D mirrored(const QVector3D& angles)
  {
    return HandPose::mirrored(angles);
  }

  QString otherSide(const QString& joint)
  {
    if (joint.endsWith(QLatin1String("Left"))) return joint.left(joint.size() - 4) + QLatin1String("Right");
    if (joint.endsWith(QLatin1String("Right"))) return joint.left(joint.size() - 5) + QLatin1String("Left");
    return joint;
  }

  Writes writes(const Expression& expression, int strength)
  {
    Writes out;
    for (Part part : expression.parts)
      for (const QString& joint : partJoints(part))
        out << Write{joint, expression.angles.contains(joint) ? blended(expression.angles.value(joint), strength) : QVector3D()};
    return out;
  }

  Writes resetWrites(const QList<Part>& parts)
  {
    Writes out;
    for (Part part : parts)
      for (const QString& joint : partJoints(part)) out << Write{joint, QVector3D()};
    return out;
  }

  QHash<QString, QVector3D> read(Animation* animation, int frame)
  {
    QHash<QString, QVector3D> face;
    for (Part part : allParts())
      for (const QString& joint : partJoints(part))
      {
        BVHNode* node = HandPose::node(animation, joint);
        face[joint] = node ? node->frameData(frame).rotation() : QVector3D();
      }
    return face;
  }

  Reading readPart(const QHash<QString, QVector3D>& face, Part part, double tolerance)
  {
    auto error = [&](const Writes& wanted) {
      double worst = 0.0;
      for (const Write& w : wanted)
      {
        const QVector3D d = face.value(w.joint) - w.angles;
        worst = qMax(worst, double(qMax(qAbs(d.x()), qMax(qAbs(d.y()), qAbs(d.z())))));
      }
      return worst;
    };
    if (error(resetWrites({part})) <= tolerance) return {"neutral", "Neutral", 0};

    Reading best{"own", "Your own", 0};
    double bestError = tolerance;
    for (const Expression& e : expressions())
    {
      if (e.parts != QList<Part>{part} || e.angles.isEmpty()) continue;
      for (int s = 1; s <= 100; ++s)
      {
        const double err = error(writes(e, s));
        if (err <= bestError)
        {
          bestError = err;
          best = {e.key, e.name, s};
        }
      }
    }
    return best;
  }

  Reading readMood(const QHash<QString, QVector3D>& face, double tolerance)
  {
    Reading best{QString(), QString(), 0};
    // a neutral face is no mood (a mood at strength 1 is within a degree of it)
    if (readPart(face, Part::Mouth, tolerance).key == QLatin1String("neutral") &&
        readPart(face, Part::Eyes, tolerance).key == QLatin1String("neutral") &&
        readPart(face, Part::Brows, tolerance).key == QLatin1String("neutral"))
      return best;
    double bestError = tolerance;
    for (const Expression& e : expressions())
    {
      if (!e.mood() || e.angles.isEmpty()) continue;
      for (int s = 1; s <= 100; ++s)
      {
        double worst = 0.0;
        for (const Write& w : writes(e, s))
        {
          const QVector3D d = face.value(w.joint) - w.angles;
          worst = qMax(worst, double(qMax(qAbs(d.x()), qMax(qAbs(d.y()), qAbs(d.z())))));
          if (worst > bestError) break;
        }
        if (worst <= bestError)
        {
          bestError = worst;
          best = {e.key, e.name, s};
        }
      }
    }
    return best;
  }

  // ------------------------------------------------------------ the face over time

  int applyAt(Animation* animation, int frame, const Writes& writes)
  {
    if (!animation || frame < 0 || frame >= animation->getNumberOfFrames()) return 0;
    const int was = animation->getFrame();
    animation->setFrame(frame);
    const int done = HandPose::apply(animation, writes);
    animation->setFrame(was);
    return done;
  }

  BlinkTiming blinkTiming(int fps)
  {
    const double f = qMax(1, fps);
    BlinkTiming t;
    t.close = qMax(1, int(std::lround(0.07 * f)));
    t.hold = qMax(0, int(std::lround(0.03 * f)));
    t.open = qMax(1, int(std::lround(0.12 * f)));
    return t;
  }

  int blink(Animation* animation, int start)
  {
    if (!animation) return -1;
    const BlinkTiming t = blinkTiming(animation->fps());
    const int end = start + t.length();
    if (start < 0 || end > animation->getNumberOfFrames() - 1) return -1;

    Writes before, after;
    QList<BVHNode*> lids;
    for (const QString& joint : partJoints(Part::Eyes))
    {
      BVHNode* node = HandPose::node(animation, joint);
      if (!node) continue;
      lids << node;
      before << Write{joint, node->frameData(start).rotation()};
      after << Write{joint, node->frameData(end).rotation()};
    }
    if (lids.isEmpty()) return -1;
    // the lid keys inside the blink go, so nothing pulls the lids elsewhere while it plays
    for (BVHNode* node : lids)
      for (int f = start + 1; f < end; ++f)
        if (node->isKeyframe(f)) node->deleteKeyframe(f);

    const Writes closed = writes(expressions().at(indexOf(QStringLiteral("eyes_closed"))), 100);
    applyAt(animation, start, before);
    applyAt(animation, start + t.close, closed);
    if (t.hold > 0) applyAt(animation, start + t.close + t.hold, closed);
    applyAt(animation, end, after);
    return end + 1;
  }

  QList<int> blinkStarts(int first, int last, int fps, double seconds)
  {
    QList<int> starts;
    const BlinkTiming t = blinkTiming(fps);
    if (first < 0 || last - first < t.length() || seconds <= 0.0) return starts;
    // a small fixed series (a linear congruential generator), not the standard library's
    // random numbers: those may differ between compilers, and the frames must not
    quint32 state = 0x5EED0000u ^ quint32(first * 31 + last * 17 + fps);
    auto next = [&state]() {
      state = state * 1103515245u + 12345u;
      return double((state >> 8) & 0xFFFFu) / 65536.0;
    };
    const double every = qMax(1, fps) * seconds;
    const int least = t.length() + 1;
    // the first blink after a quarter to three quarters of the time; in a short range no later
    // than halfway to the last place a blink fits, so every range with room gets one
    const int room = last - first - t.length();
    int start = first + qBound(0, int(std::lround(every * (0.25 + 0.5 * next()))), room / 2);
    while (start + t.length() <= last)
    {
      starts << start;
      start += qMax(least, int(std::lround(every * (0.6 + 0.8 * next()))));
    }
    return starts;
  }

  int blinkRange(Animation* animation, int first, int last, double seconds)
  {
    if (!animation) return 0;
    int made = 0;
    for (int start : blinkStarts(first, last, animation->fps(), seconds))
      if (blink(animation, start) >= 0) ++made;
    return made;
  }

  namespace
  {
    BVHNode* headNode(Animation* animation)
    {
      if (BVHNode* head = HandPose::node(animation, QStringLiteral("head"))) return head;
      return HandPose::node(animation, QStringLiteral("mHead"));
    }
  }

  QVector3D cameraPoint(Animation* animation, int frame)
  {
    if (!animation) return QVector3D();
    const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(animation, frame);
    QVector3D at;
    BVHNode* left = HandPose::node(animation, QStringLiteral("mEyeLeft"));
    BVHNode* right = HandPose::node(animation, QStringLiteral("mEyeRight"));
    if (left && right) at = (world.value(left).map(QVector3D()) + world.value(right).map(QVector3D())) / 2.0f;
    else if (BVHNode* head = headNode(animation)) at = world.value(head).map(QVector3D());
    return at + QVector3D(0.0f, 0.0f, 80.0f);
  }

  QVector3D eyeTurnToward(Animation* animation, int frame, const QString& eye, const QVector3D& point, double limit, bool* reached)
  {
    if (reached) *reached = false;
    BVHNode* node = HandPose::node(animation, eye);
    if (!node) return QVector3D();
    // the eye's place and axes with its own turn left out: the parents' turns at this frame
    QMatrix4x4 base;
    base.translate(animation->getNode(0)->frameData(frame).position());
    QHash<BVHNode*, QMatrix4x4> world;
    SkeletonWalk::place(animation->getMotion(), base,
                        [frame, node](BVHNode* n) { return n == node ? QVector3D() : n->frameData(frame).rotation(); }, world);
    const QVector3D d = world.value(node).inverted().map(point).normalized();
    if (d.isNull()) return QVector3D();

    // the eye looks along +Z when not turned; X turns it down when positive, Y to the
    // figure's left. Which channel comes first in the file decides the sum.
    int xAt = -1, yAt = -1;
    for (int i = 0; i < node->numChannels; ++i)
    {
      if (node->channelType[i] == BVH_XROT) xAt = i;
      if (node->channelType[i] == BVH_YROT) yAt = i;
    }
    double pitch = 0.0, yaw = 0.0;
    if (xAt < yAt)
    {
      // X is applied last to the forward direction: (sin y, -cos y sin x, cos y cos x)
      yaw = std::asin(qBound(-1.0, double(d.x()), 1.0));
      pitch = std::atan2(-double(d.y()), double(d.z()));
    }
    else
    {
      // Y last: (cos x sin y, -sin x, cos x cos y)
      pitch = std::asin(qBound(-1.0, -double(d.y()), 1.0));
      yaw = std::atan2(double(d.x()), double(d.z()));
    }
    const double toDegrees = 57.29577951308232;
    pitch *= toDegrees;
    yaw *= toDegrees;
    if (reached) *reached = d.z() > 0.0f && std::abs(pitch) <= limit && std::abs(yaw) <= limit;
    auto cut = [limit](double v) { return std::round(qBound(-limit, v, limit) * 100.0) / 100.0; };
    return QVector3D(float(cut(pitch)), float(cut(yaw)), 0.0f);
  }

  int lookAt(Animation* animation, int first, int last, const QVector3D& point, int* outOfReach)
  {
    if (outOfReach) *outOfReach = 0;
    if (!animation) return 0;
    first = qMax(0, first);
    last = qMin(animation->getNumberOfFrames() - 1, last);
    if (last < first) return 0;
    const int step = qMax(1, int(std::lround(animation->fps() * 0.25)));
    QList<int> frames;
    for (int f = first; f < last; f += step) frames << f;
    frames << last;

    // work out every turn first: a key written at one frame changes nothing the
    // parents do, but the order stays easy to follow
    QList<Writes> perFrame;
    for (int f : frames)
    {
      Writes w;
      bool missed = false;
      for (const QString& eye : partJoints(Part::Look))
      {
        if (!HandPose::node(animation, eye)) continue;
        bool reached = false;
        w << Write{eye, eyeTurnToward(animation, f, eye, point, 30.0, &reached)};
        if (!reached) missed = true;
      }
      if (missed && outOfReach) ++*outOfReach;
      perFrame << w;
    }
    // the Look keys inside the range go
    for (const QString& eye : partJoints(Part::Look))
      if (BVHNode* node = HandPose::node(animation, eye))
        for (int f = first; f <= last; ++f)
          if (node->isKeyframe(f) && !frames.contains(f)) node->deleteKeyframe(f);
    int made = 0;
    for (int i = 0; i < frames.size(); ++i)
      if (applyAt(animation, frames[i], perFrame[i]) > 0) ++made;
    return made;
  }

  // ------------------------------------------------------------ the face in words

  namespace
  {
    QString strengthText(const Reading& r)
    {
      return r.strength > 0 && r.strength < 100 ? QStringLiteral(" %1 percent").arg(r.strength) : QString();
    }
  }

  QString summary(const QHash<QString, QVector3D>& face)
  {
    QStringList parts;
    const Reading mood = readMood(face);
    QList<Part> left = allParts();
    if (!mood.key.isEmpty())
    {
      parts << mood.name.toLower() + QStringLiteral(" face") + strengthText(mood);
      left = {Part::Look};
    }
    for (Part part : left)
    {
      const Reading r = readPart(face, part);
      if (r.key == QLatin1String("neutral")) continue;
      if (r.key == QLatin1String("own")) parts << partKey(part) + QStringLiteral(" own shape");
      else parts << r.name.toLower() + strengthText(r);
    }
    return parts.isEmpty() ? QStringLiteral("neutral face") : parts.join(QStringLiteral("; "));
  }

  QJsonObject describe(Animation* animation, int frame)
  {
    const QHash<QString, QVector3D> face = read(animation, frame);
    QJsonObject out;
    for (Part part : allParts())
    {
      const Reading r = readPart(face, part);
      QJsonObject entry{{"expression", r.key}};
      if (r.strength > 0) entry["strength"] = r.strength;
      out[partKey(part)] = entry;
    }
    const Reading mood = readMood(face);
    if (!mood.key.isEmpty()) out["mood"] = QJsonObject{{"expression", mood.key}, {"strength", mood.strength}};
    out["summary"] = summary(face);
    return out;
  }

  QJsonArray changes(Animation* animation, int from, int to, int most)
  {
    QJsonArray out;
    if (!animation) return out;
    from = qMax(0, from);
    to = qMin(animation->getNumberOfFrames() - 1, to);
    QString current;
    int start = from;
    bool anything = false;
    int stretches = 0;
    auto close = [&](int last) {
      ++stretches;
      if (out.size() < most) out << QJsonObject{{"from", start + 1}, {"to", last + 1}, {"summary", current}};
    };
    for (int f = from; f <= to; ++f)
    {
      const QString now = summary(read(animation, f));
      if (now != QLatin1String("neutral face")) anything = true;
      if (f == from) current = now;
      else if (now != current)
      {
        close(f - 1);
        current = now;
        start = f;
      }
    }
    if (to >= from) close(to);
    if (!anything) return QJsonArray();
    if (stretches > most) out << QJsonObject{{"note", QStringLiteral("%1 more changes; ask for a shorter range with from and to").arg(stretches - most)}};
    return out;
  }
}
