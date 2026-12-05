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
}
