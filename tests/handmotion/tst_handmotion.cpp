/*
 * PinglyMotion - tests of living hands (src/handmotion.*)
 *
 * The curves from numbers alone (moods, cascade, speed, lag, loop, limits, the same
 * result every run), the key frames, and the whole route on real library clips:
 * every finger joint of both hands gets keys, frame 1 keeps its pose, the fingers
 * really move over time and curl the way the Tight Grip preset does.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include <QtTest>

#include <cmath>
#include <memory>

#include "animation.h"
#include "bvh.h"
#include "bvhnode.h"
#include "handaxes.h"
#include "handmotion.h"

using HandMotion::HandFrame;
using HandMotion::Mood;
using HandPose::Side;

namespace
{
  double mean(const std::vector<HandFrame>& frames, int finger)
  {
    double sum = 0;
    for (size_t f = 1; f < frames.size(); ++f) sum += frames[f].bend[size_t(finger)];
    return sum / double(frames.size() - 1);
  }

  QString library(const QString& file) { return QStringLiteral(PINGLYMOTION_SOURCE_DIR "/library/") + file; }
}

class HandMotionTest : public QObject
{
  Q_OBJECT

  private slots:
    void moodFromTags();
    void seedIsTheSameEveryRun();
    void keyFramesAboutSixASecond();
    void restingHandCurlsFromIndexToPinky();
    void fastArmsMakeAFirmOrAnOpenHand();
    void fingersFollowTheArmLate();
    void loopHasNoJump();
    void staysInsideTheLimits();
    void sameInputSameHandsAndTheHandsDiffer();
    void libraryClipGetsLivingHands();
    void figureWithoutFingersSaysSo();
};

void HandMotionTest::moodFromTags()
{
  QCOMPARE(HandMotion::moodOf({"walk", "slow", "calm"}), Mood::Relaxed);
  QCOMPARE(HandMotion::moodOf({}), Mood::Relaxed);
  QCOMPARE(HandMotion::moodOf({"run", "fast"}), Mood::Firm);
  QCOMPARE(HandMotion::moodOf({"fight", "angry"}), Mood::Firm);
  QCOMPARE(HandMotion::moodOf({"dance", "music"}), Mood::Open);
  // a wave is open even in a fast clip; a happy jump is firm (jump before happy)
  QCOMPARE(HandMotion::moodOf({"wave", "jump"}), Mood::Open);
  QCOMPARE(HandMotion::moodOf({"jump", "happy"}), Mood::Firm);
  QCOMPARE(HandMotion::moodOf({"Talk"}), Mood::Open);
  QCOMPARE(HandMotion::moodName(Mood::Relaxed), QString("relaxed"));
  QCOMPARE(HandMotion::moodName(Mood::Firm), QString("firm"));
  QCOMPARE(HandMotion::moodName(Mood::Open), QString("open"));
}

void HandMotionTest::seedIsTheSameEveryRun()
{
  // FNV-1a, 32 bits: fixed numbers, never qHash (which changes between runs)
  QCOMPARE(HandMotion::seedOf(QStringLiteral("a")), 0xe40c292cu);
  QCOMPARE(HandMotion::seedOf(QStringLiteral("cmu-07-04")), HandMotion::seedOf(QStringLiteral("cmu-07-04")));
  QVERIFY(HandMotion::seedOf(QStringLiteral("cmu-07-04")) != HandMotion::seedOf(QStringLiteral("cmu-07-05")));
}

void HandMotionTest::keyFramesAboutSixASecond()
{
  QCOMPARE(HandMotion::keyFrames(11, 30), (std::vector<int>{1, 6, 10}));
  QCOMPARE(HandMotion::keyFrames(12, 30), (std::vector<int>{1, 6, 11}));
  QCOMPARE(HandMotion::keyFrames(4, 10), (std::vector<int>{1, 3}));
  QCOMPARE(HandMotion::keyFrames(2, 30), (std::vector<int>{1}));
  QVERIFY(HandMotion::keyFrames(1, 30).empty());
  const std::vector<int> keys = HandMotion::keyFrames(114, 30);
  QCOMPARE(keys.front(), 1);
  QCOMPARE(keys.back(), 113);
  QCOMPARE(int(keys.size()), 24);
}

void HandMotionTest::restingHandCurlsFromIndexToPinky()
{
  const std::vector<double> still(91, 0.0);
  const std::vector<HandFrame> hand = HandMotion::curves(still, 30, Mood::Relaxed, 7, Side::Left);
  QCOMPARE(int(hand.size()), 91);
  // frame 0 is the reference pose: left at 0
  for (int finger = 0; finger < HandPose::fingerCount; ++finger) QCOMPARE(hand[0].bend[size_t(finger)], 0.0);
  QCOMPARE(hand[0].spread, 0.0);
  // a soft, half-open hand: the middle near 24 percent; index < middle < ring < pinky, the thumb less
  QVERIFY(std::abs(mean(hand, 2) - 24.0) < 2.0);
  QVERIFY(mean(hand, 1) < mean(hand, 2));
  QVERIFY(mean(hand, 2) < mean(hand, 3));
  QVERIFY(mean(hand, 3) < mean(hand, 4));
  QVERIFY(mean(hand, 0) < mean(hand, 1));
  // it is never frozen: each finger changes a little over the clip
  for (int finger = 0; finger < HandPose::fingerCount; ++finger)
  {
    double low = 100, high = 0;
    for (size_t f = 1; f < hand.size(); ++f)
    {
      low = std::min(low, hand[f].bend[size_t(finger)]);
      high = std::max(high, hand[f].bend[size_t(finger)]);
    }
    QVERIFY2(high - low > 1.0, qPrintable(QString("finger %1 hardly moves").arg(finger)));
    QVERIFY2(high - low < 12.0, qPrintable(QString("finger %1 moves too much at rest").arg(finger)));
  }
}

void HandMotionTest::fastArmsMakeAFirmOrAnOpenHand()
{
  const std::vector<double> still(61, 0.0);
  const std::vector<double> fast(61, 400.0);
  const double relaxedRest = mean(HandMotion::curves(still, 30, Mood::Relaxed, 1, Side::Right), 2);
  const double firmFast = mean(HandMotion::curves(fast, 30, Mood::Firm, 1, Side::Right), 2);
  const double openFast = mean(HandMotion::curves(fast, 30, Mood::Open, 1, Side::Right), 2);
  const double openRest = mean(HandMotion::curves(still, 30, Mood::Open, 1, Side::Right), 2);
  QVERIFY2(firmFast > relaxedRest + 30.0, qPrintable(QString::number(firmFast)));   // a near fist in a run
  QVERIFY(openFast < openRest);                                                      // a wave opens the hand
  QVERIFY(openFast < relaxedRest);
  // a closing hand draws its fingers together; an open one fans them
  const std::vector<HandFrame> firm = HandMotion::curves(fast, 30, Mood::Firm, 1, Side::Right);
  const std::vector<HandFrame> open = HandMotion::curves(fast, 30, Mood::Open, 1, Side::Right);
  QVERIFY(firm[40].spread < open[40].spread);
  QVERIFY(firm[40].spread <= -14.0);
}

void HandMotionTest::fingersFollowTheArmLate()
{
  // the arm rests, then moves fast from frame 31 on (firm mood): the hand closes over a few
  // frames, not at once, and is nearly there after half a second
  std::vector<double> speed(91, 0.0);
  for (size_t f = 31; f < speed.size(); ++f) speed[f] = 360.0;
  const std::vector<HandFrame> hand = HandMotion::curves(speed, 30, Mood::Firm, 3, Side::Left);
  const double before = hand[30].bend[2];
  const double first = hand[31].bend[2];
  const double later = hand[46].bend[2];
  const double settled = hand[85].bend[2];
  QVERIFY2(first < before + 10.0, "the fingers jumped with the arm");
  QVERIFY(later > before + 20.0);
  QVERIFY(std::abs(settled - later) < 8.0);
}

void HandMotionTest::loopHasNoJump()
{
  // a steady clip: the last frame meets the first again (whole waves, warmed-up lag)
  for (Mood mood : {Mood::Relaxed, Mood::Firm, Mood::Open})
  {
    const std::vector<double> speed(121, 150.0);
    const std::vector<HandFrame> hand = HandMotion::curves(speed, 30, mood, 11, Side::Right);
    for (int finger = 0; finger < HandPose::fingerCount; ++finger)
      QVERIFY2(std::abs(hand[120].bend[size_t(finger)] - hand[1].bend[size_t(finger)]) < 1.0,
               qPrintable(QString("finger %1 jumps at the loop").arg(finger)));
    QVERIFY(std::abs(hand[120].spread - hand[1].spread) < 1.0);
  }
}

void HandMotionTest::staysInsideTheLimits()
{
  // wild input: huge, negative and broken speeds, a bad frame rate
  std::vector<double> speed(50);
  for (size_t f = 0; f < speed.size(); ++f) speed[f] = (f % 3 == 0) ? 1.0e9 : (f % 3 == 1 ? -500.0 : std::nan(""));
  for (double fps : {30.0, 0.0, -5.0, 1.0})
    for (Mood mood : {Mood::Relaxed, Mood::Firm, Mood::Open})
    {
      const std::vector<HandFrame> hand = HandMotion::curves(speed, fps, mood, 5, Side::Left);
      for (size_t f = 1; f < hand.size(); ++f)
      {
        for (double bend : hand[f].bend) QVERIFY(std::isfinite(bend) && bend >= HandMotion::bendMin && bend <= HandMotion::bendMax);
        QVERIFY(std::isfinite(hand[f].spread) && hand[f].spread >= HandMotion::spreadLow && hand[f].spread <= HandMotion::spreadHigh + 1e-9);
      }
    }
  QVERIFY(HandMotion::curves({}, 30, Mood::Relaxed, 1, Side::Left).empty());
  QCOMPARE(int(HandMotion::curves({0.0}, 30, Mood::Relaxed, 1, Side::Left).size()), 1);
}

void HandMotionTest::sameInputSameHandsAndTheHandsDiffer()
{
  std::vector<double> speed(80);
  for (size_t f = 0; f < speed.size(); ++f) speed[f] = 200.0 + 150.0 * std::sin(f * 0.2);
  const std::vector<HandFrame> a = HandMotion::curves(speed, 30, Mood::Relaxed, 42, Side::Left);
  const std::vector<HandFrame> b = HandMotion::curves(speed, 30, Mood::Relaxed, 42, Side::Left);
  const std::vector<HandFrame> right = HandMotion::curves(speed, 30, Mood::Relaxed, 42, Side::Right);
  bool differs = false;
  for (size_t f = 0; f < a.size(); ++f)
  {
    for (int finger = 0; finger < HandPose::fingerCount; ++finger)
    {
      QCOMPARE(a[f].bend[size_t(finger)], b[f].bend[size_t(finger)]);
      if (std::abs(a[f].bend[size_t(finger)] - right[f].bend[size_t(finger)]) > 0.5) differs = true;
    }
  }
  QVERIFY2(differs, "both hands move exactly alike");
}

void HandMotionTest::libraryClipGetsLivingHands()
{
  QVERIFY2(!HandAxes::presets().isEmpty(), "the hand presets in bin/data/firestorm could not be read");
  const HandPose::Preset closed = HandAxes::presets()[HandPose::presetIndex(HandAxes::presets(), HandPose::closedPreset)];

  for (const char* file : {"cmu/cmu_07_04.bvh", "mesh2motion/m2m_zombie-yell.bvh"})
  {
    BVH bvh;
    Animation anim(&bvh, library(QString::fromLatin1(file)));
    const int frames = anim.getNumberOfFrames();
    QVERIFY2(frames > 30, file);
    QVERIFY(!HandMotion::hasFingerMotion(&anim));
    const HandPose::Hand restLeft = HandPose::read(&anim, Side::Left);

    // the arms of a walk or an angry clip move
    double moved = 0;
    for (double s : HandMotion::armSpeeds(&anim, Side::Left)) moved += s;
    QVERIFY2(moved > 0, file);

    anim.setDirty(false);
    const HandMotion::Result made = HandMotion::apply(&anim, Mood::Relaxed, HandMotion::seedOf(QString::fromLatin1(file)));
    QVERIFY2(made.ok(), qPrintable(made.error));
    const std::vector<int> keys = HandMotion::keyFrames(frames, anim.fps());
    QCOMPARE(made.frames, int(keys.size()));
    QCOMPARE(made.keys, 30 * int(keys.size()));
    QVERIFY(anim.dirty());
    QVERIFY(HandMotion::hasFingerMotion(&anim));

    // every finger joint of both hands: frame 0 and the key frames, nothing else
    for (Side side : {Side::Left, Side::Right})
      for (int row = 0; row < HandPose::jointCount; ++row)
      {
        BVHNode* node = HandPose::node(&anim, HandPose::jointName(side, row));
        QVERIFY(node);
        QCOMPARE(node->numKeyframes(), int(keys.size()) + 1);
        QVERIFY(node->isKeyframe(0));
      }

    // frame 1 (index 0) keeps its pose
    anim.setFrame(0);
    QVERIFY(HandPose::same(HandPose::read(&anim, Side::Left), restLeft));

    // the fingers curl the way Tight Grip does (the index finger's mid joint) and move over time
    for (Side side : {Side::Left, Side::Right})
    {
      const int mid = 1 * HandPose::partCount + 1;
      double low = 1e9, high = -1e9;
      for (int f : keys)
      {
        anim.setFrame(f);
        const HandPose::Hand hand = HandPose::read(&anim, side);
        QVERIFY(HandPose::changed(hand));
        const double z = hand[size_t(mid)].z();
        QVERIFY2(z * closed.hand(side)[size_t(mid)].z() > 0, qPrintable(QString("%1: the index curls the wrong way at frame %2").arg(file).arg(f)));
        low = std::min(low, z);
        high = std::max(high, z);
      }
      QVERIFY2(high - low > 1.0, qPrintable(QString("%1: the fingers do not move").arg(file)));
    }

    // the same clip again gives exactly the same hands
    BVH bvh2;
    Animation again(&bvh2, library(QString::fromLatin1(file)));
    QVERIFY(HandMotion::apply(&again, Mood::Relaxed, HandMotion::seedOf(QString::fromLatin1(file))).ok());
    for (int f : keys)
    {
      anim.setFrame(f);
      again.setFrame(f);
      QVERIFY(HandPose::same(HandPose::read(&anim, Side::Right), HandPose::read(&again, Side::Right)));
    }
  }
}

void HandMotionTest::figureWithoutFingersSaysSo()
{
  QVERIFY(!HandMotion::apply(nullptr, Mood::Relaxed, 1).ok());
  QVERIFY(!HandMotion::hasFingerMotion(nullptr));
  QVERIFY(HandMotion::armSpeeds(nullptr, Side::Left).empty());
}

QTEST_MAIN(HandMotionTest)
#include "tst_handmotion.moc"
