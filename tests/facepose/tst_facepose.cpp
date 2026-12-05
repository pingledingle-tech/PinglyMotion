/*
 * PinglyMotion automatic tests: ready-made face expressions (WP-27 part 1, src/facepose.*)
 *
 *  - the table: every joint is in the skeleton, belongs to the expression's
 *    parts and stays inside bin/data/SL.lim; the right side is the mirror image
 *    of the left (the winks are each other's mirror; both eyes look the same way);
 *  - strength and reading back: 0 is neutral, 100 the full expression, and a
 *    frame reads back as the expression and strength that made it;
 *  - parts: an expression sets every joint of its parts and nothing else;
 *  - the skin: on the program's own Ruth2 v4 and Max bodies, Smile lifts both
 *    lip corners, Frown lowers them, Open mouth lowers the chin, Eyes closed
 *    lowers the upper lids, Wink left moves only the left lid, Brows raised
 *    lifts the brows, Angry brows pull the inner brows down and together, and
 *    Look left / Look up turn both eyes that way. Nothing outside the face moves.
 *
 * Distances are inches, in the head's own axes (X the figure's left, Y up, Z forward).
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

#include <memory>

#include "animation.h"
#include "avatarskin.h"
#include "bvh.h"
#include "bvhnode.h"
#include "constants.h"
#include "facepose.h"
#include "posedescribe.h"
#include "skeletonwalk.h"

using FacePose::Part;

namespace
{
  struct Limits { QVector3D min, max; };

  // bin/data/SL.lim: "name weight AXIS min max AXIS min max AXIS min max"
  QHash<QString, Limits> readLimits()
  {
    QHash<QString, Limits> out;
    QFile file(Constants::pinglyMotionDataPath() + "/SL.lim");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return out;
    QTextStream in(&file);
    while (!in.atEnd())
    {
      const QStringList f = in.readLine().simplified().split(' ', Qt::SkipEmptyParts);
      if (f.size() < 11) continue;
      Limits l;
      for (int i = 2; i + 2 < f.size(); i += 3)
      {
        const int axis = f[i] == "X" ? 0 : f[i] == "Y" ? 1 : 2;
        l.min[axis] = f[i + 1].toFloat();
        l.max[axis] = f[i + 2].toFloat();
      }
      out[f[0]] = l;
    }
    return out;
  }

  const FacePose::Expression& expression(const char* key)
  {
    const int i = FacePose::indexOf(key);
    Q_ASSERT(i >= 0);
    return FacePose::expressions().at(i);
  }

  bool same(const QVector3D& a, const QVector3D& b, float tolerance = 0.01f)
  {
    return (a - b).length() <= tolerance;
  }

  // how the vertices on a joint moved, in the head's axes
  struct Moved
  {
    int count = 0;
    QVector3D mean;
  };
}

class FacePoseTest : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();

    void tableJointsAreInTheSkeleton();
    void tableStaysInsideTheLimits();
    void tableIsMirrored();
    void keysAndNamesAreFound();
    void strengthScalesTheTurn();
    void framesReadBack();
    void expressionsSetOnlyTheirParts();
    void moodsSetThreeParts();

    void smileLiftsTheLipCorners_data();
    void smileLiftsTheLipCorners();
    void frownLowersTheLipCorners_data();
    void frownLowersTheLipCorners();
    void openMouthLowersTheChin_data();
    void openMouthLowersTheChin();
    void eyesClosedLowersTheUpperLids_data();
    void eyesClosedLowersTheUpperLids();
    void winkLeftMovesOnlyTheLeftLid_data();
    void winkLeftMovesOnlyTheLeftLid();
    void browsRaisedLiftsTheBrows();
    void angryBrowsPullTogether();
    void lookTurnsBothEyes_data();
    void lookTurnsBothEyes();
    void nothingOutsideTheFaceMoves();

    // part 3: the face over time
    void moodsReadBack();
    void applyAtKeepsTheFrame();
    void blinkTimingFollowsTheSpeed();
    void blinkClosesAndOpensAgain();
    void blinkStartsAreFixedAndSpread();
    void blinkRangeMakesTheBlinks();
    void eyesPointAtThePoint_data();
    void eyesPointAtThePoint();
    void lookAtKeepsTheEyesOnTheCamera();
    void lookAtSavesAndOpensAgain();

  private:
    void apply(const FacePose::Writes& writes);
    void skinWith(AvatarSkin& skin, const FacePose::Writes& writes);
    Moved movedOn(const AvatarSkin& skin, const QString& joint, bool eyes = false) const;
    AvatarSkin* body(const QString& which);

    std::unique_ptr<BVH> m_bvh;
    std::unique_ptr<Animation> m_anim;
    AvatarSkin m_ruth;
    AvatarSkin m_max;
    QHash<BVHNode*, QMatrix4x4> m_rest;
    QMatrix4x4 m_headTurnBack;
};

void FacePoseTest::initTestCase()
{
  m_bvh = std::make_unique<BVH>();
  m_anim = std::make_unique<Animation>(m_bvh.get());
  QVERIFY(m_ruth.load(Constants::pinglyMotionDataPath(), AvatarSkin::RuthBody).ok());
  QVERIFY(m_max.load(Constants::pinglyMotionDataPath(), AvatarSkin::MaxBody).ok());
}

void FacePoseTest::cleanupTestCase()
{
  m_anim.reset();
  m_bvh.reset();
}

void FacePoseTest::init()
{
  m_anim->setFrame(1);
  apply(FacePose::resetWrites(FacePose::allParts()));
  m_rest = PoseDescribe::worldTransforms(m_anim.get(), m_anim->getFrame());
  // the head's own axes: undo the head's turn in the start pose
  BVHNode* head = SkeletonWalk::findNode(m_anim->getMotion(), "head", false);
  QVERIFY(head);
  m_headTurnBack = m_rest.value(head);
  m_headTurnBack.setColumn(3, QVector4D(0, 0, 0, 1));
  m_headTurnBack = m_headTurnBack.inverted();
}

void FacePoseTest::apply(const FacePose::Writes& writes)
{
  HandPose::apply(m_anim.get(), writes);
}

AvatarSkin* FacePoseTest::body(const QString& which)
{
  return which == "Max" ? &m_max : &m_ruth;
}

// the skin bent by the face writes on frame 1, against the neutral face of init()
void FacePoseTest::skinWith(AvatarSkin& skin, const FacePose::Writes& writes)
{
  apply(writes);
  const QHash<BVHNode*, QMatrix4x4> pose = PoseDescribe::worldTransforms(m_anim.get(), m_anim->getFrame());
  apply(FacePose::resetWrites(FacePose::allParts()));
  QVector<QMatrix4x4> matrices;
  for (int k = 0; k < skin.jointNames().size(); ++k)
  {
    QMatrix4x4 m;
    m.translate(skin.restPosition(k));
    BVHNode* node = SkeletonWalk::findNode(m_anim->getMotion(), skin.jointNames()[k], false);
    if (node && pose.contains(node))
    {
      // the skin's rest pose sits elsewhere than the skeleton's world (the pelvis at 0):
      // move the joint's change of the world over to the skin's place
      QMatrix4x4 shift;
      shift.translate(skin.restPosition(k) - m_rest.value(node).map(QVector3D()));
      m = shift * pose.value(node) * m_rest.value(node).inverted() * shift.inverted() * m;
    }
    matrices << m;
  }
  skin.skin(matrices);
}

// the mean move of the vertices that follow the joint by half or more, in the head's axes;
// with eyes, the vertices of the eyeballs in front of the eye's middle instead
Moved FacePoseTest::movedOn(const AvatarSkin& skin, const QString& joint, bool eyes) const
{
  Moved out;
  const int j = skin.jointNames().indexOf(joint);
  if (j < 0) return out;
  for (const AvatarSkin::Part& part : skin.parts())
  {
    if (part.eye != eyes) continue;
    QVector3D middle;
    if (eyes)
    {
      for (const QVector3D& v : part.restVertices) middle += v;
      middle /= float(qMax(1, int(part.restVertices.size())));
    }
    for (int i = 0; i < part.vertices.size(); ++i)
    {
      float weight = 0.0f;
      for (int k = 0; k < AvatarSkin::INFLUENCES; ++k)
        if (part.influenceJoints[i * AvatarSkin::INFLUENCES + k] == j) weight += part.influenceWeights[i * AvatarSkin::INFLUENCES + k];
      if (weight < 0.5f) continue;
      if (eyes && part.restVertices[i].z() < middle.z() + 0.2f) continue;
      out.mean += m_headTurnBack.mapVector(part.vertices[i] - part.restVertices[i]);
      ++out.count;
    }
  }
  if (out.count) out.mean /= float(out.count);
  return out;
}

void FacePoseTest::tableJointsAreInTheSkeleton()
{
  for (Part part : FacePose::allParts())
    for (const QString& joint : FacePose::partJoints(part))
      QVERIFY2(HandPose::node(m_anim.get(), joint), qPrintable(joint));
  for (const FacePose::Expression& e : FacePose::expressions())
    for (auto it = e.angles.begin(); it != e.angles.end(); ++it)
    {
      Part part;
      QVERIFY2(FacePose::partOf(it.key(), &part), qPrintable(e.key + " " + it.key()));
      QVERIFY2(e.parts.contains(part), qPrintable(e.key + " " + it.key()));
    }
  // the eyes and the alternative eyes are joints with their own face name
  QVERIFY(FacePose::partJoints(Part::Look).contains("mFaceEyeAltLeft"));
}

void FacePoseTest::tableStaysInsideTheLimits()
{
  const QHash<QString, Limits> limits = readLimits();
  QVERIFY(limits.contains("mFaceLipCornerLeft"));
  for (const FacePose::Expression& e : FacePose::expressions())
    for (auto it = e.angles.begin(); it != e.angles.end(); ++it)
    {
      QVERIFY2(limits.contains(it.key()), qPrintable(it.key()));
      const Limits l = limits.value(it.key());
      for (int axis = 0; axis < 3; ++axis)
        QVERIFY2(it.value()[axis] >= l.min[axis] && it.value()[axis] <= l.max[axis],
                 qPrintable(QString("%1 %2 axis %3: %4").arg(e.key, it.key()).arg(axis).arg(it.value()[axis])));
    }
}

void FacePoseTest::tableIsMirrored()
{
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    if (e.key.startsWith("wink") || e.parts.contains(Part::Look)) continue;
    for (auto it = e.angles.begin(); it != e.angles.end(); ++it)
    {
      const QString other = FacePose::otherSide(it.key());
      if (other == it.key())
      {
        // a joint in the middle only nods: no turn to one side
        QVERIFY2(qFuzzyIsNull(it.value().y()) && qFuzzyIsNull(it.value().z()), qPrintable(e.key + " " + it.key()));
        continue;
      }
      QVERIFY2(e.angles.contains(other), qPrintable(e.key + " " + other));
      QVERIFY2(same(e.angles.value(other), FacePose::mirrored(it.value())), qPrintable(e.key + " " + it.key()));
    }
  }
  // the two winks are each other's mirror image
  const FacePose::Expression& left = expression("wink_left");
  const FacePose::Expression& right = expression("wink_right");
  QCOMPARE(left.angles.size(), 2);
  QCOMPARE(right.angles.size(), 2);
  for (auto it = left.angles.begin(); it != left.angles.end(); ++it)
  {
    QVERIFY(it.key().endsWith("Left"));
    QVERIFY(same(right.angles.value(FacePose::otherSide(it.key())), FacePose::mirrored(it.value())));
  }
  // both eyes (and the alternative eyes) look the same way
  for (const char* key : {"look_left", "look_right", "look_up", "look_down"})
  {
    const FacePose::Expression& e = expression(key);
    QCOMPARE(e.angles.size(), 4);
    for (const QString& joint : FacePose::partJoints(Part::Look)) QVERIFY(same(e.angles.value(joint), e.angles.value("mEyeLeft")));
  }
}

void FacePoseTest::keysAndNamesAreFound()
{
  QSet<QString> keys, names;
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    QVERIFY2(!keys.contains(e.key), qPrintable(e.key));
    QVERIFY2(!names.contains(e.name.toLower()), qPrintable(e.name));
    keys << e.key;
    names << e.name.toLower();
    QCOMPARE(FacePose::expressions().at(FacePose::indexOf(e.key)).key, e.key);
    QCOMPARE(FacePose::expressions().at(FacePose::indexOf(e.name.toUpper())).key, e.key);
  }
  QCOMPARE(FacePose::indexOf("jazz face"), -1);
  QCOMPARE(FacePose::keys().size(), FacePose::expressions().size());
  QCOMPARE(FacePose::keys().first(), QString("smile"));
  QCOMPARE(FacePose::otherSide("mFaceLipCornerLeft"), QString("mFaceLipCornerRight"));
  QCOMPARE(FacePose::otherSide("mFaceEyebrowInnerRight"), QString("mFaceEyebrowInnerLeft"));
  QCOMPARE(FacePose::otherSide("mFaceJaw"), QString("mFaceJaw"));
}

void FacePoseTest::strengthScalesTheTurn()
{
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    const FacePose::Writes none = FacePose::writes(e, 0);
    const FacePose::Writes full = FacePose::writes(e, 100);
    const FacePose::Writes half = FacePose::writes(e, 50);
    QCOMPARE(none.size(), full.size());
    for (int i = 0; i < full.size(); ++i)
    {
      QVERIFY(same(none[i].angles, QVector3D()));
      QVERIFY2(same(full[i].angles, e.angles.value(full[i].joint)), qPrintable(e.key + " " + full[i].joint));
      // half the way along the shortest turn: close to half of each angle for these small turns
      QVERIFY2(same(half[i].angles, full[i].angles / 2.0f, 1.0f), qPrintable(e.key + " " + half[i].joint));
    }
  }
  // out of range is cut to 0 and 100
  QVERIFY(FacePose::writes(expression("smile"), 150) == FacePose::writes(expression("smile"), 100));
}

void FacePoseTest::framesReadBack()
{
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    if (e.mood() || e.angles.isEmpty()) continue;
    for (int strength : {30, 60, 100})
    {
      init();
      apply(FacePose::writes(e, strength));
      const FacePose::Reading r = FacePose::readPart(FacePose::read(m_anim.get(), m_anim->getFrame()), e.parts.first());
      QVERIFY2(r.key == e.key, qPrintable(QString("%1 at %2 read as %3").arg(e.key).arg(strength).arg(r.key)));
      QVERIFY2(qAbs(r.strength - strength) <= 1, qPrintable(QString("%1 at %2 read as %3").arg(e.key).arg(strength).arg(r.strength)));
      QCOMPARE(r.name, e.name);
    }
  }
  init();
  const QHash<QString, QVector3D> neutral = FacePose::read(m_anim.get(), m_anim->getFrame());
  for (Part part : FacePose::allParts()) QCOMPARE(FacePose::readPart(neutral, part).key, QString("neutral"));
  // a turn no expression makes reads as the user's own
  BVHNode* jaw = HandPose::node(m_anim.get(), "mFaceJaw");
  m_anim->setRotation(jaw, 0, 20, 0);
  const FacePose::Reading own = FacePose::readPart(FacePose::read(m_anim.get(), m_anim->getFrame()), Part::Mouth);
  QCOMPARE(own.key, QString("own"));
  QCOMPARE(own.name, QString("Your own"));
}

void FacePoseTest::expressionsSetOnlyTheirParts()
{
  // a smile, then eyes closed and a look: the mouth still smiles
  apply(FacePose::writes(expression("smile"), 100));
  apply(FacePose::writes(expression("eyes_closed"), 100));
  apply(FacePose::writes(expression("look_left"), 100));
  QHash<QString, QVector3D> face = FacePose::read(m_anim.get(), m_anim->getFrame());
  QCOMPARE(FacePose::readPart(face, Part::Mouth).key, QString("smile"));
  QCOMPARE(FacePose::readPart(face, Part::Eyes).key, QString("eyes_closed"));
  QCOMPARE(FacePose::readPart(face, Part::Look).key, QString("look_left"));
  QCOMPARE(FacePose::readPart(face, Part::Brows).key, QString("neutral"));
  // a frown in place of the smile leaves nothing of the smile (the cheeks go back to 0)
  apply(FacePose::writes(expression("frown"), 100));
  face = FacePose::read(m_anim.get(), m_anim->getFrame());
  QCOMPARE(FacePose::readPart(face, Part::Mouth).key, QString("frown"));
  QVERIFY(same(face.value("mFaceCheekUpperLeft"), QVector3D()));
  QCOMPARE(FacePose::readPart(face, Part::Eyes).key, QString("eyes_closed"));
  // every write of an expression is a joint of its parts, each joint once
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    QSet<QString> seen;
    int expected = 0;
    for (Part part : e.parts) expected += FacePose::partJoints(part).size();
    for (const FacePose::Write& w : FacePose::writes(e, 100))
    {
      Part part;
      QVERIFY(FacePose::partOf(w.joint, &part) && e.parts.contains(part));
      QVERIFY(!seen.contains(w.joint));
      seen << w.joint;
    }
    QCOMPARE(seen.size(), expected);
  }
}

void FacePoseTest::moodsSetThreeParts()
{
  const QList<Part> face = {Part::Mouth, Part::Eyes, Part::Brows};
  for (const char* key : {"happy", "sad", "angry", "surprised", "neutral"})
  {
    QVERIFY(expression(key).mood());
    QCOMPARE(expression(key).parts, face);
  }
  apply(FacePose::writes(expression("look_up"), 100));
  apply(FacePose::writes(expression("surprised"), 100));
  QHash<QString, QVector3D> f = FacePose::read(m_anim.get(), m_anim->getFrame());
  QCOMPARE(FacePose::readPart(f, Part::Eyes).key, QString("wide_eyes"));
  QCOMPARE(FacePose::readPart(f, Part::Brows).key, QString("brows_raised"));
  QCOMPARE(FacePose::readPart(f, Part::Look).key, QString("look_up"));
  apply(FacePose::writes(expression("sad"), 100));
  f = FacePose::read(m_anim.get(), m_anim->getFrame());
  QCOMPARE(FacePose::readPart(f, Part::Mouth).key, QString("frown"));
  QCOMPARE(FacePose::readPart(f, Part::Brows).key, QString("sad_brows"));
  apply(FacePose::writes(expression("neutral"), 100));
  f = FacePose::read(m_anim.get(), m_anim->getFrame());
  for (Part part : face) QCOMPARE(FacePose::readPart(f, part).key, QString("neutral"));
  QCOMPARE(FacePose::readPart(f, Part::Look).key, QString("look_up"));
}

static void bodies()
{
  QTest::addColumn<QString>("which");
  QTest::newRow("Ruth2") << "Ruth2";
  QTest::newRow("Max") << "Max";
}

void FacePoseTest::smileLiftsTheLipCorners_data() { bodies(); }
void FacePoseTest::smileLiftsTheLipCorners()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("smile"), 100));
  const Moved left = movedOn(skin, "mFaceLipCornerLeft");
  const Moved right = movedOn(skin, "mFaceLipCornerRight");
  QVERIFY2(left.count > 5 && right.count > 5, qPrintable(QString("%1 %2").arg(left.count).arg(right.count)));
  QVERIFY2(left.mean.y() > 0.15f && right.mean.y() > 0.15f, qPrintable(QString("%1 %2").arg(left.mean.y()).arg(right.mean.y())));
  // out to each side
  QVERIFY2(left.mean.x() > 0.0f && right.mean.x() < 0.0f, qPrintable(QString("%1 %2").arg(left.mean.x()).arg(right.mean.x())));
  // the same lift on both sides
  QVERIFY(qAbs(left.mean.y() - right.mean.y()) < 0.05f);
  // a big smile lifts more
  skinWith(skin, FacePose::writes(expression("big_smile"), 100));
  QVERIFY(movedOn(skin, "mFaceLipCornerLeft").mean.y() > left.mean.y() + 0.1f);
  // half strength lifts less
  skinWith(skin, FacePose::writes(expression("smile"), 50));
  const float half = movedOn(skin, "mFaceLipCornerLeft").mean.y();
  QVERIFY2(half > 0.05f && half < left.mean.y() - 0.05f, qPrintable(QString::number(half)));
}

void FacePoseTest::frownLowersTheLipCorners_data() { bodies(); }
void FacePoseTest::frownLowersTheLipCorners()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("frown"), 100));
  const Moved left = movedOn(skin, "mFaceLipCornerLeft");
  const Moved right = movedOn(skin, "mFaceLipCornerRight");
  QVERIFY(left.count > 5 && right.count > 5);
  QVERIFY2(left.mean.y() < -0.15f && right.mean.y() < -0.15f, qPrintable(QString("%1 %2").arg(left.mean.y()).arg(right.mean.y())));
}

void FacePoseTest::openMouthLowersTheChin_data() { bodies(); }
void FacePoseTest::openMouthLowersTheChin()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("open_mouth"), 100));
  // Ruth2 puts the lower lip on the jaw's child bones, Max on the jaw itself; both turn with the jaw
  const QString lower = which == "Max" ? "mFaceJaw" : "mFaceLipLowerCenter";
  const Moved lip = movedOn(skin, lower);
  QVERIFY2(lip.count > 3, qPrintable(QString::number(lip.count)));
  QVERIFY2(lip.mean.y() < -0.3f, qPrintable(QString::number(lip.mean.y())));
  // the upper lip stays
  QVERIFY(qAbs(movedOn(skin, "mFaceLipUpperCenter").mean.y()) < 0.01f);
  // a shout opens it wider
  skinWith(skin, FacePose::writes(expression("shout"), 100));
  QVERIFY(movedOn(skin, lower).mean.y() < lip.mean.y() - 0.2f);
}

void FacePoseTest::eyesClosedLowersTheUpperLids_data() { bodies(); }
void FacePoseTest::eyesClosedLowersTheUpperLids()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("eyes_closed"), 100));
  for (const char* lid : {"mFaceEyeLidUpperLeft", "mFaceEyeLidUpperRight"})
  {
    const Moved m = movedOn(skin, lid);
    QVERIFY2(m.count > 3, lid);
    QVERIFY2(m.mean.y() < -0.2f, qPrintable(QString("%1 %2").arg(lid).arg(m.mean.y())));
  }
  for (const char* lid : {"mFaceEyeLidLowerLeft", "mFaceEyeLidLowerRight"})
    QVERIFY2(movedOn(skin, lid).mean.y() > 0.03f, lid);
  // wide eyes lift the upper lids
  skinWith(skin, FacePose::writes(expression("wide_eyes"), 100));
  QVERIFY(movedOn(skin, "mFaceEyeLidUpperLeft").mean.y() > 0.05f);
}

void FacePoseTest::winkLeftMovesOnlyTheLeftLid_data() { bodies(); }
void FacePoseTest::winkLeftMovesOnlyTheLeftLid()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("wink_left"), 100));
  QVERIFY(movedOn(skin, "mFaceEyeLidUpperLeft").mean.y() < -0.2f);
  const Moved right = movedOn(skin, "mFaceEyeLidUpperRight");
  QVERIFY(right.count > 3);
  QVERIFY(right.mean.length() < 1e-4f);
  // the left lid is on the figure's left (+X)
  const int j = skin.jointNames().indexOf("mFaceEyeLidUpperLeft");
  QVERIFY(skin.restPosition(j).x() > 0.5f);
  skinWith(skin, FacePose::writes(expression("wink_right"), 100));
  QVERIFY(movedOn(skin, "mFaceEyeLidUpperRight").mean.y() < -0.2f);
  QVERIFY(movedOn(skin, "mFaceEyeLidUpperLeft").mean.length() < 1e-4f);
}

// Max weights no skin to the brows, so the brows are measured on Ruth2
void FacePoseTest::browsRaisedLiftsTheBrows()
{
  skinWith(m_ruth, FacePose::writes(expression("brows_raised"), 100));
  for (const char* brow : {"mFaceEyebrowInnerLeft", "mFaceEyebrowInnerRight", "mFaceEyebrowCenterLeft", "mFaceEyebrowCenterRight"})
  {
    const Moved m = movedOn(m_ruth, brow);
    QVERIFY2(m.count > 0, brow);
    QVERIFY2(m.mean.y() > 0.1f, qPrintable(QString("%1 %2").arg(brow).arg(m.mean.y())));
  }
}

void FacePoseTest::angryBrowsPullTogether()
{
  skinWith(m_ruth, FacePose::writes(expression("angry_brows"), 100));
  const Moved left = movedOn(m_ruth, "mFaceEyebrowInnerLeft");
  const Moved right = movedOn(m_ruth, "mFaceEyebrowInnerRight");
  QVERIFY2(left.mean.y() < -0.08f && right.mean.y() < -0.08f, qPrintable(QString("%1 %2").arg(left.mean.y()).arg(right.mean.y())));
  // towards the middle: the left brow to -X, the right to +X
  QVERIFY2(left.mean.x() < -0.03f && right.mean.x() > 0.03f, qPrintable(QString("%1 %2").arg(left.mean.x()).arg(right.mean.x())));
  // sad brows lift the inner ends
  skinWith(m_ruth, FacePose::writes(expression("sad_brows"), 100));
  QVERIFY(movedOn(m_ruth, "mFaceEyebrowInnerLeft").mean.y() > 0.1f);
}

void FacePoseTest::lookTurnsBothEyes_data() { bodies(); }
void FacePoseTest::lookTurnsBothEyes()
{
  QFETCH(QString, which);
  AvatarSkin& skin = *body(which);
  skinWith(skin, FacePose::writes(expression("look_left"), 100));
  for (const char* eye : {"mEyeLeft", "mEyeRight"})
  {
    const Moved m = movedOn(skin, eye, true);
    QVERIFY2(m.count > 3, eye);
    // the front of the eye goes to the figure's left
    QVERIFY2(m.mean.x() > 0.1f, qPrintable(QString("%1 %2").arg(eye).arg(m.mean.x())));
  }
  skinWith(skin, FacePose::writes(expression("look_right"), 100));
  QVERIFY(movedOn(skin, "mEyeLeft", true).mean.x() < -0.1f);
  skinWith(skin, FacePose::writes(expression("look_up"), 100));
  QVERIFY(movedOn(skin, "mEyeRight", true).mean.y() > 0.05f);
  skinWith(skin, FacePose::writes(expression("look_down"), 100));
  QVERIFY(movedOn(skin, "mEyeRight", true).mean.y() < -0.05f);
}

void FacePoseTest::nothingOutsideTheFaceMoves()
{
  for (AvatarSkin* skin : {&m_ruth, &m_max})
  {
    for (const char* key : {"happy", "surprised", "shout", "look_left"})
    {
      skinWith(*skin, FacePose::writes(expression(key), 100));
      int still = 0;
      for (const AvatarSkin::Part& part : skin->parts())
        for (int i = 0; i < part.vertices.size(); ++i)
        {
          bool onFace = false;
          for (int k = 0; k < AvatarSkin::INFLUENCES; ++k)
          {
            const int j = part.influenceJoints[i * AvatarSkin::INFLUENCES + k];
            const QString name = j >= 0 && j < skin->jointNames().size() ? skin->jointNames()[j] : QString();
            if (part.influenceWeights[i * AvatarSkin::INFLUENCES + k] > 0.0f && (name.startsWith("mFace") || name.startsWith("mEye"))) onFace = true;
          }
          if (onFace) continue;
          QVERIFY2((part.vertices[i] - part.restVertices[i]).length() < 1e-3f, key);
          ++still;
        }
      QVERIFY(still > 9000);
    }
  }
}

// ---------------------------------------------------------------- part 3

namespace
{
  // a fresh animation of "frames" frames at "fps", every face joint neutral
  struct Fresh
  {
    BVH bvh;
    std::unique_ptr<Animation> anim;
    Fresh(int frames, int fps)
    {
      anim = std::make_unique<Animation>(&bvh);
      anim->setNumberOfFrames(frames);
      anim->setFPS(fps);
      anim->setFrame(0);
    }
    BVHNode* node(const QString& name) const { return HandPose::node(anim.get(), name); }
  };

  // where an eye joint looks at a frame: its +Z axis in the world
  QVector3D gaze(Animation* anim, int frame, const QString& eye)
  {
    const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(anim, frame);
    return world.value(HandPose::node(anim, eye)).mapVector(QVector3D(0, 0, 1)).normalized();
  }
  QVector3D eyePlace(Animation* anim, int frame, const QString& eye)
  {
    return PoseDescribe::worldTransforms(anim, frame).value(HandPose::node(anim, eye)).map(QVector3D());
  }
  double degreesBetween(const QVector3D& a, const QVector3D& b)
  {
    return std::acos(qBound(-1.0, double(QVector3D::dotProduct(a.normalized(), b.normalized())), 1.0)) * 57.29577951308232;
  }
}

void FacePoseTest::moodsReadBack()
{
  for (const FacePose::Expression& e : FacePose::expressions())
  {
    if (!e.mood() || e.angles.isEmpty()) continue;
    for (int strength : {100, 60, 25})
    {
      QHash<QString, QVector3D> face;
      for (const FacePose::Write& w : FacePose::writes(e, strength)) face[w.joint] = w.angles;
      const FacePose::Reading r = FacePose::readMood(face);
      QCOMPARE(r.key, e.key);
      QCOMPARE(r.strength, strength);
    }
  }
  // a smile alone is no mood, and neither is a neutral face
  QHash<QString, QVector3D> smile;
  for (const FacePose::Write& w : FacePose::writes(FacePose::expressions().at(FacePose::indexOf("smile")), 100)) smile[w.joint] = w.angles;
  QVERIFY(FacePose::readMood(smile).key.isEmpty());
  QVERIFY(FacePose::readMood({}).key.isEmpty());
}

void FacePoseTest::applyAtKeepsTheFrame()
{
  Fresh f(30, 30);
  f.anim->setFrame(4);
  const FacePose::Writes smile = FacePose::writes(FacePose::expressions().at(FacePose::indexOf("smile")), 100);
  QCOMPARE(FacePose::applyAt(f.anim.get(), 12, smile), smile.size());
  QCOMPARE(f.anim->getFrame(), 4);
  QVERIFY(f.node("mFaceLipCornerLeft")->isKeyframe(12));
  QVERIFY(!f.node("mFaceLipCornerLeft")->isKeyframe(4));
  QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), 12), Part::Mouth).key, QStringLiteral("smile"));
  // outside the animation nothing happens
  QCOMPARE(FacePose::applyAt(f.anim.get(), 30, smile), 0);
  QCOMPARE(FacePose::applyAt(f.anim.get(), -1, smile), 0);
}

void FacePoseTest::blinkTimingFollowsTheSpeed()
{
  const FacePose::BlinkTiming t30 = FacePose::blinkTiming(30);
  QCOMPARE(t30.close, 2);
  QCOMPARE(t30.hold, 1);
  QCOMPARE(t30.open, 4);
  QCOMPARE(t30.length(), 7);
  const FacePose::BlinkTiming t45 = FacePose::blinkTiming(45);
  QCOMPARE(t45.close, 3);
  QCOMPARE(t45.hold, 1);
  QCOMPARE(t45.open, 5);
  // a slow animation still closes and opens over one frame each
  const FacePose::BlinkTiming t5 = FacePose::blinkTiming(5);
  QCOMPARE(t5.close, 1);
  QCOMPARE(t5.hold, 0);
  QCOMPARE(t5.open, 1);
}

void FacePoseTest::blinkClosesAndOpensAgain()
{
  Fresh f(60, 30);
  // half-closed lids before, wide eyes after, and a stray lid key inside the blink
  const FacePose::Writes half = FacePose::writes(FacePose::expressions().at(FacePose::indexOf("half_closed")), 100);
  const FacePose::Writes wide = FacePose::writes(FacePose::expressions().at(FacePose::indexOf("wide_eyes")), 100);
  FacePose::applyAt(f.anim.get(), 10, half);
  FacePose::applyAt(f.anim.get(), 13, wide);
  FacePose::applyAt(f.anim.get(), 17, wide);
  f.anim->setFrame(3);
  QCOMPARE(FacePose::blink(f.anim.get(), 10), 18);
  QCOMPARE(f.anim->getFrame(), 3);
  BVHNode* lid = f.node("mFaceEyeLidUpperLeft");
  // keys at 10 (as before), 12 and 13 (closed), 17 (as it was there); nothing else inside
  QCOMPARE(lid->keyframeList(), (QList<int>{0, 10, 12, 13, 17}));
  QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), 10), Part::Eyes).key, QStringLiteral("half_closed"));
  QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), 12), Part::Eyes).key, QStringLiteral("eyes_closed"));
  QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), 13), Part::Eyes).key, QStringLiteral("eyes_closed"));
  QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), 17), Part::Eyes).key, QStringLiteral("wide_eyes"));
  // the mouth was not touched
  QCOMPARE(f.node("mFaceJaw")->keyframeList(), QList<int>{0});
  // a blink that would end on or after the last frame changes nothing
  QCOMPARE(FacePose::blink(f.anim.get(), 53), -1);
  QCOMPARE(lid->keyframeList(), (QList<int>{0, 10, 12, 13, 17}));
  QCOMPARE(FacePose::blink(f.anim.get(), 52), 60);
}

void FacePoseTest::blinkStartsAreFixedAndSpread()
{
  const QList<int> starts = FacePose::blinkStarts(0, 899, 30, 4.0);
  // the same frames every time
  QCOMPARE(FacePose::blinkStarts(0, 899, 30, 4.0), starts);
  // 30 seconds at one blink in about 4 seconds
  QVERIFY2(starts.size() >= 5 && starts.size() <= 12, qPrintable(QString::number(starts.size())));
  QVERIFY(starts.first() >= 30 && starts.first() <= 90);
  int shortest = 100000, longest = 0;
  for (int i = 1; i < starts.size(); ++i)
  {
    const int gap = starts[i] - starts[i - 1];
    shortest = qMin(shortest, gap);
    longest = qMax(longest, gap);
    QVERIFY2(gap >= 72 && gap <= 168, qPrintable(QStringLiteral("gap %1").arg(gap)));
  }
  // not all the same gap: it should look alive
  QVERIFY(longest - shortest >= 10);
  QVERIFY(starts.last() + FacePose::blinkTiming(30).length() <= 899);
  // inside the range only
  for (int s : FacePose::blinkStarts(100, 400, 30, 2.0)) QVERIFY(s >= 100 && s + 7 <= 400);
  // too short for a blink
  QVERIFY(FacePose::blinkStarts(10, 16, 30, 4.0).isEmpty());
}

void FacePoseTest::blinkRangeMakesTheBlinks()
{
  Fresh f(300, 30);
  const QList<int> starts = FacePose::blinkStarts(0, 299, 30, 3.0);
  QVERIFY(!starts.isEmpty());
  QCOMPARE(FacePose::blinkRange(f.anim.get(), 0, 299, 3.0), starts.size());
  for (int s : starts)
  {
    QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), s + 2), Part::Eyes).key, QStringLiteral("eyes_closed"));
    QCOMPARE(FacePose::readPart(FacePose::read(f.anim.get(), s + 7), Part::Eyes).key, QStringLiteral("neutral"));
  }
}

void FacePoseTest::eyesPointAtThePoint_data()
{
  QTest::addColumn<QVector3D>("headTurn");
  QTest::addColumn<QVector3D>("offset");
  QTest::newRow("straight") << QVector3D() << QVector3D(0, 0, 80);
  QTest::newRow("point to the left") << QVector3D() << QVector3D(25, 0, 80);
  QTest::newRow("point below") << QVector3D() << QVector3D(0, -20, 80);
  QTest::newRow("head turned left") << QVector3D(0, 20, 0) << QVector3D(0, 0, 80);
  QTest::newRow("head down and to the right") << QVector3D(15, -15, 0) << QVector3D(10, 10, 80);
}

void FacePoseTest::eyesPointAtThePoint()
{
  QFETCH(QVector3D, headTurn);
  QFETCH(QVector3D, offset);
  Fresh f(10, 30);
  f.anim->setFrame(2);
  HandPose::apply(f.anim.get(), {{"head", headTurn}});
  const QVector3D point = eyePlace(f.anim.get(), 2, "mEyeLeft") + offset;
  for (const QString& eye : FacePose::partJoints(Part::Look))
  {
    bool reached = false;
    const QVector3D turn = FacePose::eyeTurnToward(f.anim.get(), 2, eye, point, 30.0, &reached);
    QVERIFY2(reached, qPrintable(eye));
    HandPose::apply(f.anim.get(), {{eye, turn}});
    const QVector3D want = point - eyePlace(f.anim.get(), 2, eye);
    const double off = degreesBetween(gaze(f.anim.get(), 2, eye), want);
    QVERIFY2(off < 0.5, qPrintable(QStringLiteral("%1 is %2 degrees off").arg(eye).arg(off)));
  }
  // a point behind the head is out of reach, and the turn stays inside the limit
  bool reached = true;
  const QVector3D behind = FacePose::eyeTurnToward(f.anim.get(), 2, "mEyeLeft", point - QVector3D(0, 0, 200), 30.0, &reached);
  QVERIFY(!reached);
  QVERIFY(std::abs(behind.x()) <= 30.0f && std::abs(behind.y()) <= 30.0f);
}

void FacePoseTest::lookAtKeepsTheEyesOnTheCamera()
{
  Fresh f(61, 30);
  // the head turns from straight to 25 degrees to the figure's left over the animation
  f.anim->setFrame(60);
  HandPose::apply(f.anim.get(), {{"head", QVector3D(0, 25, 0)}});
  f.anim->setFrame(0);
  const QVector3D camera = FacePose::cameraPoint(f.anim.get(), 0);
  // straight ahead of the eyes, 80 inches away
  const QVector3D eyes = (eyePlace(f.anim.get(), 0, "mEyeLeft") + eyePlace(f.anim.get(), 0, "mEyeRight")) / 2.0f;
  QVERIFY(qAbs((camera - eyes).z() - 80.0f) < 0.01f && qAbs((camera - eyes).x()) < 0.01f && qAbs((camera - eyes).y()) < 0.01f);
  // a stray Look key inside the range goes
  FacePose::applyAt(f.anim.get(), 9, FacePose::writes(FacePose::expressions().at(FacePose::indexOf("look_up")), 100));
  int missed = -1;
  // a key every quarter second (8 frames at 30 per second) and on the last frame
  QCOMPARE(FacePose::lookAt(f.anim.get(), 0, 60, camera, &missed), 9);
  QCOMPARE(missed, 0);
  QCOMPARE(f.node("mEyeLeft")->keyframeList(), (QList<int>{0, 8, 16, 24, 32, 40, 48, 56, 60}));
  // on the keys the eyes look at the camera (in between the keys blend, a little off)
  for (int frame : {0, 24, 60})
    for (const QString& eye : {QStringLiteral("mEyeLeft"), QStringLiteral("mFaceEyeAltRight")})
    {
      const double off = degreesBetween(gaze(f.anim.get(), frame, eye), camera - eyePlace(f.anim.get(), frame, eye));
      QVERIFY2(off < 0.5, qPrintable(QStringLiteral("frame %1, %2: %3 degrees off").arg(frame).arg(eye).arg(off)));
    }
  // the head turned left, so at the end the eyes turn back to the right (a negative Y)
  QVERIFY(FacePose::read(f.anim.get(), 60).value("mEyeLeft").y() < -15.0f);
  // nothing else got keys
  QCOMPARE(f.node("mFaceEyeLidUpperLeft")->keyframeList(), QList<int>{0});
}

void FacePoseTest::lookAtSavesAndOpensAgain()
{
  Fresh f(40, 30);
  FacePose::applyAt(f.anim.get(), 5, FacePose::writes(FacePose::expressions().at(FacePose::indexOf("happy")), 60));
  QVERIFY(FacePose::blink(f.anim.get(), 20) > 0);
  FacePose::lookAt(f.anim.get(), 0, 39, FacePose::cameraPoint(f.anim.get(), 0) + QVector3D(10, 0, 0));
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString file = dir.filePath(QStringLiteral("face.dingle"));
  const Animation::SaveResult saved = f.anim->saveBVH(file);
  QVERIFY2(saved.ok(), qPrintable(saved.error));
  BVH bvh2;
  Animation opened(&bvh2, file);
  for (int frame : {0, 5, 22, 39})
  {
    const QHash<QString, QVector3D> was = FacePose::read(f.anim.get(), frame);
    const QHash<QString, QVector3D> now = FacePose::read(&opened, frame);
    for (auto it = was.begin(); it != was.end(); ++it)
      QVERIFY2((now.value(it.key()) - it.value()).length() < 0.05f, qPrintable(QStringLiteral("frame %1, %2").arg(frame).arg(it.key())));
  }
  QCOMPARE(FacePose::readMood(FacePose::read(&opened, 5)).key, QStringLiteral("happy"));
  QCOMPARE(FacePose::readMood(FacePose::read(&opened, 5)).strength, 60);
  QCOMPARE(FacePose::readPart(FacePose::read(&opened, 22), Part::Eyes).key, QStringLiteral("eyes_closed"));
}

QTEST_MAIN(FacePoseTest)
#include "tst_facepose.moc"
