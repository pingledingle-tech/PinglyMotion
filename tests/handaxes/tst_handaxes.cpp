/*
 * PinglyMotion - tests of the fingers in the hand's own words (WP-02 part C,
 * src/handaxes.*): the calibration in the hand's axes (C1) and its table in
 * docs/ASSISTANT_GUIDE.md, the hands set_hand makes (C2), and the hand
 * numbers describe_pose gives (C3). All on the program's own skeleton
 * (bin/data/SLFemale.bvh, a new animation's start pose).
 *
 * Make the guide table again after a change:
 *   PINGLYMOTION_UPDATE_GUIDE=1 build/tests/handaxes/pinglymotion_handaxes_tests
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QJsonArray>
#include <QtTest>

#include <memory>

#include "animation.h"
#include "bvh.h"
#include "bvhnode.h"
#include "handaxes.h"
#include "posedescribe.h"

using HandPose::Side;

namespace
{
  const char* const BEGIN_MARK = "<!-- hand-axes-table:begin -->";
  const char* const END_MARK = "<!-- hand-axes-table:end -->";

  int row(int finger, int part) { return finger * HandPose::partCount + part; }

  // a hand's angles put on frame 2 of the animation, read back as describe_pose does
  QJsonObject described(Animation* anim, Side side, const HandPose::Hand& hand)
  {
    anim->setFrame(1);
    QList<int> rows;
    for (int i = 0; i < HandPose::jointCount; ++i) rows << i;
    HandPose::apply(anim, HandPose::handWrites(side, hand, rows, false));
    return HandAxes::describeHand(anim, side, 1, PoseDescribe::worldTransforms(anim, 1));
  }

  // the fingertip in the wrist's axes, as forward, thumb side and palm side shares
  QVector3D tipInHand(Animation* anim, Side side, int finger)
  {
    const auto world = PoseDescribe::worldTransforms(anim, anim->getFrame());
    BVHNode* wrist = HandPose::node(anim, side == Side::Left ? "lHand" : "rHand");
    BVHNode* last = HandPose::node(anim, HandPose::jointName(side, row(finger, 2)));
    BVHNode* end = last;
    for (int i = 0; i < last->numChildren(); ++i)
      if (last->child(i)->type == BVH_END) end = last->child(i);
    const QVector3D local = world.value(wrist).inverted().map(world.value(end).map(QVector3D()));
    const HandAxes::Frame f = HandAxes::handFrame(anim, side);
    return QVector3D(QVector3D::dotProduct(local, f.forward), QVector3D::dotProduct(local, f.thumbSide),
                     QVector3D::dotProduct(local, f.palm));
  }
}

class HandAxesTest : public QObject
{
  Q_OBJECT

  private slots:
    void init();
    void cleanup();
    void handFrameOfTheSkeleton();
    void fourFingersBendOnZWithOppositeSigns();
    void thumbAxesAreMirrored();
    void couplingOfTheClosedPreset();
    void guideTableIsUpToDate();
    void bendMatchesTheHandsTab();
    void spreadFansTheFingers();
    void thumbWordsMoveTheTip();
    void rightHandIsTheMirrorOfTheLeft();
    void badRequestsChangeNothing();
    void describeReadsThePresets();
    void describeFindsContacts();
    void describeFindsCrossingFingers();

  private:
    std::unique_ptr<BVH> m_bvh;
    std::unique_ptr<Animation> m_anim;
};

void HandAxesTest::init()
{
  m_bvh = std::make_unique<BVH>();
  m_anim = std::make_unique<Animation>(m_bvh.get());
  QVERIFY(m_anim->getNumberOfFrames() > 3);
  QVERIFY2(!HandAxes::presets().isEmpty(), "the hand presets in bin/data/firestorm could not be read");
}

void HandAxesTest::cleanup()
{
  m_anim.reset();
  m_bvh.reset();
}

// the palm faces the wrist's -Y; forward runs to the middle fingertip; the thumb side
// is the figure's forward on the left hand in the start pose (palm down, arm out to +x)
void HandAxesTest::handFrameOfTheSkeleton()
{
  for (Side side : {Side::Left, Side::Right})
  {
    const HandAxes::Frame f = HandAxes::handFrame(m_anim.get(), side);
    QVERIFY(f.ok);
    QCOMPARE(f.palm, QVector3D(0, -1, 0));
    QVERIFY(f.forward.x() * (side == Side::Left ? 1 : -1) > 0.99f);
    QVERIFY(f.thumbSide.z() > 0.99f);
    QVERIFY(qAbs(QVector3D::dotProduct(f.forward, f.thumbSide)) < 1e-5f);
  }
}

// C1: the four fingers bend on Z (negative on the left, positive on the right, as the
// calibration table and the Hands tab say), spread on Y and twist on X, at every joint
void HandAxesTest::fourFingersBendOnZWithOppositeSigns()
{
  for (Side side : {Side::Left, Side::Right})
    for (int finger = 1; finger < HandPose::fingerCount; ++finger)
      for (int part = 0; part < HandPose::partCount; ++part)
      {
        const HandAxes::JointAxes j = HandAxes::calibrate(m_anim.get(), side, row(finger, part));
        QCOMPARE(j.bendAxis, 2);
        QCOMPARE(j.bendSign, side == Side::Left ? -1 : 1);
        QCOMPARE(j.spreadAxis, 1);
        QCOMPARE(j.axis[0].word, QString("twist"));
        QCOMPARE(j.axis[2].word, QString(side == Side::Left ? "back" : "bend"));
        // the limits are the joint's own (SL.lim): a base joint bends 90 and goes back 45
        if (part == 0) QCOMPARE(side == Side::Left ? j.minimum.z() : j.maximum.z(), side == Side::Left ? -90.0f : 90.0f);
      }
  // the spread sign: towards the thumb side is +Y on the left index finger, and the other way on the right
  QCOMPARE(HandAxes::calibrate(m_anim.get(), Side::Left, row(1, 0)).spreadSign,
           -HandAxes::calibrate(m_anim.get(), Side::Right, row(1, 0)).spreadSign);
}

// C1: the thumb bends towards the palm on Z and spreads on Y like the fingers, with its
// own limits of 90 each way; the right thumb is the left one mirrored (the signs turn
// round on Y and Z, not on X), within 0.15 of a share: the skeleton's two thumb bases
// are not placed exactly as mirror images

void HandAxesTest::thumbAxesAreMirrored()
{
  for (int part = 0; part < HandPose::partCount; ++part)
  {
    const HandAxes::JointAxes l = HandAxes::calibrate(m_anim.get(), Side::Left, row(0, part));
    const HandAxes::JointAxes r = HandAxes::calibrate(m_anim.get(), Side::Right, row(0, part));
    QCOMPARE(l.bendAxis, 2);
    QCOMPARE(l.spreadAxis, 1);
    QCOMPARE(l.axis[0].word, QString("twist"));
    QCOMPARE(l.bendAxis, r.bendAxis);
    QCOMPARE(l.spreadAxis, r.spreadAxis);
    QCOMPARE(l.bendSign * (l.bendAxis == 0 ? 1 : -1), r.bendSign);
    for (int axis = 0; axis < 3; ++axis)
    {
      QVERIFY2(qAbs(l.axis[axis].bend - r.axis[axis].bend * (axis == 0 ? 1 : -1)) < 0.15,
               qPrintable(QString("part %1 axis %2: %3 %4").arg(part).arg(axis).arg(l.axis[axis].bend).arg(r.axis[axis].bend)));
      QVERIFY2(qAbs(l.axis[axis].spread - r.axis[axis].spread * (axis == 0 ? 1 : -1)) < 0.15,
               qPrintable(QString("part %1 axis %2: %3 %4").arg(part).arg(axis).arg(l.axis[axis].spread).arg(r.axis[axis].spread)));
    }
    QCOMPARE(l.minimum, QVector3D(-90, -90, -90));
  }
}

// C1: in Tight Grip the outer joint follows the middle joint; human hands give about
// 0.7 (J Orthop Surg Res 2008), Firestorm's preset lies near it for the four fingers
void HandAxesTest::couplingOfTheClosedPreset()
{
  for (int finger = 1; finger < HandPose::fingerCount; ++finger)
  {
    const double c = HandAxes::coupling(Side::Left, finger);
    QVERIFY2(c > 0.3 && c < 1.3, qPrintable(QString("finger %1: %2").arg(finger).arg(c)));
    QVERIFY(qAbs(HandAxes::coupling(Side::Right, finger) - c) < 1e-5);
  }
}

void HandAxesTest::guideTableIsUpToDate()
{
  const QString made = HandAxes::guideTable(m_anim.get());

  QFile file(QStringLiteral(PINGLYMOTION_SOURCE_DIR) + "/docs/ASSISTANT_GUIDE.md");
  QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
  QString guide = QString::fromUtf8(file.readAll());
  file.close();
  const int begin = guide.indexOf(BEGIN_MARK);
  const int end = guide.indexOf(END_MARK);
  QVERIFY2(begin >= 0 && end > begin, "the hand axes markers are missing from docs/ASSISTANT_GUIDE.md");
  const int from = begin + int(strlen(BEGIN_MARK)) + 1;
  const QString inGuide = guide.mid(from, end - from);
  if (qEnvironmentVariableIsSet("PINGLYMOTION_UPDATE_GUIDE"))
  {
    guide.replace(from, end - from, made);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
    file.write(guide.toUtf8());
    qInfo("Hand axes table written to the guide.");
    return;
  }
  QVERIFY(made.contains("| mHandIndex1Left | twist | spread to little finger | back | -Z | -Y |"));
  QVERIFY(made.contains("| mHandIndex1Right | twist | spread to thumb | bend | +Z | +Y |"));
  QVERIFY2(inGuide == made, "The hand axes table in docs/ASSISTANT_GUIDE.md is out of date. Make it again with "
                            "PINGLYMOTION_UPDATE_GUIDE=1 (see the guide). The new table is:\n" + made.toUtf8());
}

// C2: bend 100 is Tight Grip and 0 the open hand, exactly as the Hands tab's sliders
void HandAxesTest::bendMatchesTheHandsTab()
{
  const HandPose::Preset* grip = HandAxes::closed();
  QVERIFY(grip);
  for (Side side : {Side::Left, Side::Right})
  {
    HandAxes::HandRequest closed;
    for (int& b : closed.bend) b = 100;
    QString error;
    const HandPose::Hand hand = HandAxes::makeHand(m_anim.get(), side, HandPose::openHand(), closed, error);
    QVERIFY(error.isEmpty());
    QCOMPARE(HandPose::match(hand, HandAxes::presets(), side), QString("Tight Grip"));

    HandAxes::HandRequest half;
    half.bend[2] = 50;
    const HandPose::Hand halfHand = HandAxes::makeHand(m_anim.get(), side, hand, half, error);
    QCOMPARE(halfHand, HandPose::withBend(hand, grip->hand(side), 2, 50));
    QCOMPARE(HandPose::bend(halfHand, grip->hand(side), 2), 50);
  }
}

// C2: a positive spread moves the index tip towards the thumb side and the pinky tip away;
// the middle finger stays; describe reads the same spread back
void HandAxesTest::spreadFansTheFingers()
{
  for (Side side : {Side::Left, Side::Right})
  {
    m_anim->setFrame(1);
    const QVector3D index0 = tipInHand(m_anim.get(), side, 1);
    const QVector3D middle0 = tipInHand(m_anim.get(), side, 2);
    const QVector3D pinky0 = tipInHand(m_anim.get(), side, 4);
    HandAxes::HandRequest wide;
    wide.setSpread = true;
    wide.spread = 20;
    QString error;
    const HandPose::Hand hand = HandAxes::makeHand(m_anim.get(), side, HandPose::openHand(), wide, error);
    const QJsonObject d = described(m_anim.get(), side, hand);
    QVERIFY(tipInHand(m_anim.get(), side, 1).y() > index0.y() + 1.0f);
    QVERIFY(tipInHand(m_anim.get(), side, 4).y() < pinky0.y() - 0.5f);
    QVERIFY((tipInHand(m_anim.get(), side, 2) - middle0).length() < 1e-4f);
    QCOMPARE(d["spread"].toDouble(), 20.0);
    QCOMPARE(d["spread_word"].toString(), QString("spread"));
  }
}

// C2: the thumb words put the tip where they say, in the hand's own axes
void HandAxesTest::thumbWordsMoveTheTip()
{
  for (Side side : {Side::Left, Side::Right})
  {
    m_anim->setFrame(1);
    const QVector3D rest = tipInHand(m_anim.get(), side, 0);
    QString error;
    auto thumb = [&](const char* word) {
      HandAxes::HandRequest r;
      r.thumb = word;
      const HandPose::Hand hand = HandAxes::makeHand(m_anim.get(), side, HandPose::openHand(), r, error);
      described(m_anim.get(), side, hand);
      return tipInHand(m_anim.get(), side, 0);
    };
    const QVector3D out = thumb("out");
    QVERIFY2(out.y() > rest.y() + 1.0f && out.x() < rest.x(), "out: further to the thumb side, less forward");
    QVERIFY(qAbs(out.z()) < 0.5f);
    const QVector3D close = thumb("close");
    QVERIFY2(close.y() < rest.y() - 0.5f && close.x() > rest.x(), "close: towards the index finger, more forward");
    const QVector3D across = thumb("across");
    QVERIFY2(across.y() < 0.0f && across.z() > 1.0f, "across: past the middle line, in front of the palm");
    QCOMPARE(thumb("rest"), rest);
    QVERIFY(error.isEmpty());
  }
}

// C2: every request gives the mirrored hand on the right (Y and Z turned round)
void HandAxesTest::rightHandIsTheMirrorOfTheLeft()
{
  HandAxes::HandRequest r;
  r.preset = "Relaxed";
  r.bend[1] = 30;
  r.bend[0] = 60;
  r.thumb = "across";
  r.setSpread = true;
  r.spread = -8;
  QString error;
  const HandPose::Hand left = HandAxes::makeHand(m_anim.get(), Side::Left, HandPose::openHand(), r, error);
  const HandPose::Hand right = HandAxes::makeHand(m_anim.get(), Side::Right, HandPose::openHand(), r, error);
  QVERIFY(error.isEmpty());
  const HandPose::Hand mirrored = HandPose::mirrored(left);
  for (int i = 0; i < HandPose::jointCount; ++i)
    QVERIFY2((right[i] - mirrored[i]).length() < 0.11f, qPrintable(HandPose::jointName(Side::Right, i)));
}

void HandAxesTest::badRequestsChangeNothing()
{
  HandPose::Hand start = HandPose::openHand();
  start[4] = QVector3D(1, 2, 3);
  QString error;
  HandAxes::HandRequest r;
  r.preset = "Jazz Hands";
  QCOMPARE(HandAxes::makeHand(m_anim.get(), Side::Left, start, r, error), start);
  QVERIFY(!error.isEmpty());
  error.clear();
  r = HandAxes::HandRequest();
  r.thumb = "sideways";
  QCOMPARE(HandAxes::makeHand(m_anim.get(), Side::Left, start, r, error), start);
  QVERIFY(!error.isEmpty());
}

// C3: every preset is its own nearest preset at 100 %; the open hand reads Open
void HandAxesTest::describeReadsThePresets()
{
  for (Side side : {Side::Left, Side::Right})
  {
    QJsonObject d = described(m_anim.get(), side, HandPose::openHand());
    QCOMPARE(d["nearest_preset"].toString(), QString("Open"));
    QCOMPARE(d["similarity"].toInt(), 100);
    QCOMPARE(d["bend"].toObject()["index"].toInt(), 0);
    for (const HandPose::Preset& preset : HandAxes::presets())
    {
      d = described(m_anim.get(), side, preset.hand(side));
      QCOMPARE(d["nearest_preset"].toString(), preset.name);
      QCOMPARE(d["similarity"].toInt(), 100);
    }
    d = described(m_anim.get(), side, HandAxes::closed()->hand(side));
    const QJsonObject bend = d["bend"].toObject();
    for (const char* finger : {"thumb", "index", "middle", "ring", "pinky"}) QCOMPARE(bend[finger].toInt(), 100);
    QCOMPARE(d["spread_word"].toString(), QString("together"));
  }
}

// C3: the Okay preset's thumb touches the index tip; a fist has its fingertips on the palm,
// not the thumb (which lies over the fingers); the thumb laid across the open palm is on it
void HandAxesTest::describeFindsContacts()
{
  const int okay = HandPose::presetIndex(HandAxes::presets(), "Okay");
  QVERIFY(okay >= 0);
  for (Side side : {Side::Left, Side::Right})
  {
    QJsonObject d = described(m_anim.get(), side, HandPose::openHand());
    QCOMPARE(d["contacts"].toArray(), QJsonArray());
    d = described(m_anim.get(), side, HandAxes::presets()[okay].hand(side));
    QCOMPARE(d["contacts"].toArray(), QJsonArray{"thumb tip touches index tip"});
    d = described(m_anim.get(), side, HandAxes::closed()->hand(side));
    QCOMPARE(d["contacts"].toArray(), (QJsonArray{"index tip on the palm", "middle tip on the palm", "ring tip on the palm",
                                                  "pinky tip on the palm"}));
    HandAxes::HandRequest across;
    across.thumb = "across";
    QString error;
    d = described(m_anim.get(), side, HandAxes::makeHand(m_anim.get(), side, HandPose::openHand(), across, error));
    QCOMPARE(d["contacts"].toArray(), QJsonArray{"thumb tip on the palm"});
  }
}

// C3: the index finger swung towards the little finger and the middle finger towards the
// thumb (both to their limit of 25) cross; no preset crosses its fingers
void HandAxesTest::describeFindsCrossingFingers()
{
  for (Side side : {Side::Left, Side::Right})
  {
    const int sign = HandAxes::calibrate(m_anim.get(), side, row(1, 0)).spreadSign;
    HandPose::Hand hand = HandPose::openHand();
    hand[row(1, 0)][1] = float(-25 * sign);
    hand[row(2, 0)][1] = float(25 * sign);
    QJsonObject d = described(m_anim.get(), side, hand);
    QCOMPARE(d["crossing"].toArray(), QJsonArray{"index crosses middle"});
    for (const HandPose::Preset& preset : HandAxes::presets())
      QCOMPARE(described(m_anim.get(), side, preset.hand(side))["crossing"].toArray(), QJsonArray());
  }
}

QTEST_GUILESS_MAIN(HandAxesTest)
#include "tst_handaxes.moc"
