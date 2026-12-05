/*
 * PinglyMotion - tests of BPM help for dances (WP-23, src/beatgrid.*,
 * src/beatgriddialog.*)
 *
 * Exact answers for the beat arithmetic (frames per beat, the beat frames,
 * the nearest beat, tap tempo), the grid kept in a .dingle file and lost in a
 * BVH file, Edit > Put keys on the beat on the wave example (keys moved,
 * keys that stay, order kept, one step for Undo), the beat lines and the
 * snapping of a dragged key on the timeline, and the Beat grid window.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include <QtTest>

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QImage>
#include <QJsonArray>
#include <QLabel>
#include <QLocale>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QTemporaryDir>

#include "animation.h"
#include "beatgrid.h"
#include "beatgriddialog.h"
#include "bvh.h"
#include "bvhnode.h"
#include "constants.h"
#include "dingle.h"
#include "jointgroups.h"
#include "menuspec.h"
#include "timeline.h"
#include "timelinelook.h"
#include "timelinerows.h"
#include "timelineview.h"
#include "undohistory.h"

class TestBeatGrid : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void framesPerBeat();
    void beatFrames();
    void nearestBeat();
    void tapTempo();
    void extensions();
    void keptInDingleNotInBvh();
    void putKeysOnBeat();
    void putKeysKeepOrder();
    void putKeysIsOneUndoStep();
    void messages();
    void timelineSnaps();
    void timelineDragSnaps();
    void timelineDrawsBeats();
    void dialogDefaults();
    void dialogTapAndSize();
    void dialogKeyboard();
};

namespace
{
  QString wavePath() { return QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/wave.dingle"); }

  void setUpJoints(Animation& anim)
  {
    Constants::setNumParts(BVH::countNodes(anim.getMotion()) + 1);
    QStringList names;
    for (int t = 0; t < Constants::numParts(); ++t) names << anim.getPartName(t);
    JointGroups::setTracks(names);
  }

  int trackOf(Animation& anim, const QString& name)
  {
    for (int t = 0; t < Constants::numParts(); ++t)
      if (anim.getPartName(t) == name) return t;
    return -1;
  }

  QList<int> keysOf(Animation& anim, const QString& name)
  {
    return anim.getNode(trackOf(anim, name))->keyframeList();
  }

  BeatGrid::Grid grid(double bpm, int firstBeat = 1, int beatsPerBar = 4, bool snap = true)
  {
    BeatGrid::Grid g;
    g.bpm = bpm;
    g.firstBeat = firstBeat;
    g.beatsPerBar = beatsPerBar;
    g.snap = snap;
    return g;
  }

  const QStringList armJoints = {QStringLiteral("rCollar"), QStringLiteral("rShldr"), QStringLiteral("rForeArm"), QStringLiteral("rHand")};
}

void TestBeatGrid::initTestCase()
{
  QStandardPaths::setTestModeEnabled(true);
  QLocale::setDefault(QLocale::c());
}

void TestBeatGrid::framesPerBeat()
{
  QCOMPARE(BeatGrid::framesPerBeat(120.0, 30), 15.0);
  QCOMPARE(BeatGrid::framesPerBeat(128.0, 30), 14.0625);
  QCOMPARE(BeatGrid::framesPerBeat(60.0, 24), 24.0);
  // off, out of range or no frame rate: no beat at all
  QCOMPARE(BeatGrid::framesPerBeat(0.0, 30), 0.0);
  QCOMPARE(BeatGrid::framesPerBeat(10.0, 30), 0.0);
  QCOMPARE(BeatGrid::framesPerBeat(301.0, 30), 0.0);
  QCOMPARE(BeatGrid::framesPerBeat(120.0, 0), 0.0);
  QVERIFY(!BeatGrid::Grid().on());
  QVERIFY(grid(20.0).on());
  QVERIFY(grid(300.0).on());
}

void TestBeatGrid::beatFrames()
{
  // 120 BPM at 30 frames a second: every 15 frames from frame 1 (frame 0 is the reference frame)
  QCOMPARE(BeatGrid::beatFrames(grid(120.0), 30, 61), (QVector<int>{1, 16, 31, 46}));
  QCOMPARE(BeatGrid::beatFrames(grid(120.0), 30, 62), (QVector<int>{1, 16, 31, 46, 61}));
  // 128 BPM: 14.0625 frames a beat, each beat rounded to its nearest frame, so it never drifts
  QCOMPARE(BeatGrid::beatFrames(grid(128.0), 30, 72), (QVector<int>{1, 15, 29, 43, 57, 71}));
  QCOMPARE(BeatGrid::beatFrame(grid(128.0), 30, 64), 1 + 900);
  // the first beat moved to frame 10
  QCOMPARE(BeatGrid::beatFrames(grid(120.0, 10), 30, 61), (QVector<int>{10, 25, 40, 55}));
  // off: no beats
  QVERIFY(BeatGrid::beatFrames(BeatGrid::Grid(), 30, 61).isEmpty());
  // bars: every fourth beat, or every third in a waltz
  QVERIFY(BeatGrid::startsBar(grid(120.0), 0));
  QVERIFY(!BeatGrid::startsBar(grid(120.0), 1));
  QVERIFY(!BeatGrid::startsBar(grid(120.0), 3));
  QVERIFY(BeatGrid::startsBar(grid(120.0), 4));
  QVERIFY(BeatGrid::startsBar(grid(120.0, 1, 3), 3));
  QVERIFY(BeatGrid::startsBar(grid(120.0, 1, 1), 5));
}

void TestBeatGrid::nearestBeat()
{
  const BeatGrid::Grid g = grid(120.0);   // beats 1, 16, 31, 46
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 0, 61), 1);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 1, 61), 1);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 8, 61), 1);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 9, 61), 16);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 16, 61), 16);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 23, 61), 16);   // a tie goes to the earlier beat
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 24, 61), 31);
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 60, 61), 46);   // beat 61 is past the end
  QCOMPARE(BeatGrid::nearestBeat(g, 30, 60, 62), 61);
  const BeatGrid::Grid h = grid(128.0);   // beats 1, 15, 29, 43, 57
  QCOMPARE(BeatGrid::nearestBeat(h, 30, 20, 61), 15);
  QCOMPARE(BeatGrid::nearestBeat(h, 30, 22, 61), 15);
  QCOMPARE(BeatGrid::nearestBeat(h, 30, 23, 61), 29);
  QCOMPARE(BeatGrid::nearestBeat(h, 30, 30, 61), 29);
  QCOMPARE(BeatGrid::nearestBeat(h, 30, 40, 61), 43);
  // off: the frame itself
  QCOMPARE(BeatGrid::nearestBeat(BeatGrid::Grid(), 30, 22, 61), 22);
  // a first beat past the end: the frame itself
  QCOMPARE(BeatGrid::nearestBeat(grid(120.0, 70), 30, 22, 61), 22);
}

void TestBeatGrid::tapTempo()
{
  QCOMPARE(BeatGrid::bpmFromTaps({}), 0.0);
  QCOMPARE(BeatGrid::bpmFromTaps({1000}), 0.0);
  QCOMPARE(BeatGrid::bpmFromTaps({0, 500, 1000, 1500}), 120.0);
  QCOMPARE(BeatGrid::bpmFromTaps({0, 469, 938, 1406, 1875}), 128.0);
  // uneven taps: the average gap, to one decimal
  QCOMPARE(BeatGrid::bpmFromTaps({0, 480, 1020, 1500}), 120.0);
  QCOMPARE(BeatGrid::bpmFromTaps({0, 700}), 85.7);
  // a pause of more than two seconds starts again
  QCOMPARE(BeatGrid::bpmFromTaps({0, 1000, 4000, 4500, 5000}), 120.0);
  // only the last eight taps count
  QCOMPARE(BeatGrid::bpmFromTaps({0, 1000, 2000, 2500, 3000, 3500, 4000, 4500, 5000, 5500}), 120.0);
  // kept inside the range the dialog takes
  QCOMPARE(BeatGrid::bpmFromTaps({0, 100}), BeatGrid::maxBpm);
  QCOMPARE(BeatGrid::bpmFromTaps({0, 1900, 3800}), 31.6);
}

void TestBeatGrid::extensions()
{
  QJsonObject other{{QStringLiteral("pinglymotion.exampleNotes"), QJsonObject{{QStringLiteral("task"), QStringLiteral("x")}}}};
  const QJsonObject with = BeatGrid::withGrid(other, grid(128.0, 5, 3, false));
  QCOMPARE(with.value(QStringLiteral("pinglymotion.exampleNotes")), other.value(QStringLiteral("pinglymotion.exampleNotes")));
  const QJsonObject entry = with.value(QLatin1String(BeatGrid::extensionKey)).toObject();
  QCOMPARE(entry.value(QStringLiteral("bpm")).toDouble(), 128.0);
  QCOMPARE(entry.value(QStringLiteral("firstBeat")).toInt(), 5);
  QCOMPARE(entry.value(QStringLiteral("beatsPerBar")).toInt(), 3);
  QCOMPARE(entry.value(QStringLiteral("snap")).toBool(), false);
  QVERIFY(BeatGrid::fromExtensions(with) == grid(128.0, 5, 3, false));
  // an off grid takes the entry away and leaves the rest
  const QJsonObject without = BeatGrid::withGrid(with, BeatGrid::Grid());
  QVERIFY(!without.contains(QLatin1String(BeatGrid::extensionKey)));
  QCOMPARE(without, other);
  // broken entries: off, or the default for one broken value
  auto read = [](const QJsonObject& entry) { return BeatGrid::fromExtensions(QJsonObject{{QLatin1String(BeatGrid::extensionKey), entry}}); };
  QVERIFY(!read(QJsonObject{{QStringLiteral("bpm"), QStringLiteral("120")}}).on());
  QVERIFY(!read(QJsonObject{{QStringLiteral("bpm"), 5000}}).on());
  QVERIFY(!read(QJsonObject{{QStringLiteral("bpm"), 0}}).on());
  QVERIFY(!BeatGrid::fromExtensions(QJsonObject{{QLatin1String(BeatGrid::extensionKey), 120}}).on());
  const BeatGrid::Grid partly = read(QJsonObject{{QStringLiteral("bpm"), 100}, {QStringLiteral("firstBeat"), 2.5},
                                                {QStringLiteral("beatsPerBar"), 99}, {QStringLiteral("snap"), QStringLiteral("no")}});
  QVERIFY(partly == grid(100.0, 1, 4, true));
}

void TestBeatGrid::keptInDingleNotInBvh()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("wave beat.dingle"));
  {
    BVH bvh;
    Animation anim(&bvh, wavePath());
    QVERIFY(!BeatGrid::of(&anim).on());
    anim.setExtensions(BeatGrid::withGrid(anim.extensions(), grid(128.0, 3, 3, false)));
    const Animation::SaveResult saved = anim.saveBVH(path);
    QVERIFY2(saved.ok(), qPrintable(saved.error));
  }
  BVH bvh;
  Animation reopened(&bvh, path);
  QVERIFY(BeatGrid::of(&reopened) == grid(128.0, 3, 3, false));
  // the wave's own notes are still there
  QVERIFY(reopened.extensions().contains(QStringLiteral("pinglymotion.exampleNotes")));
  const QString bvhPath = dir.filePath(QStringLiteral("wave beat.bvh"));
  QVERIFY(reopened.saveBVH(bvhPath).ok());
  BVH bvh2;
  Animation fromBvh(&bvh2, bvhPath);
  QVERIFY(!BeatGrid::of(&fromBvh).on());
  QVERIFY(!BeatGrid::of(nullptr).on());
}

void TestBeatGrid::putKeysOnBeat()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  QCOMPARE(anim.getNumberOfFrames(), 61);
  QCOMPARE(anim.fps(), 30);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(anim, joint), (QList<int>{0, 20, 30, 40, 60}));
  const int shoulder = trackOf(anim, QStringLiteral("rShldr"));
  const QVector3D at30 = anim.getNode(shoulder)->frameData(30).rotation();
  anim.setFrame(12);

  // 128 BPM: beats 1, 15, 29, 43, 57; the keys at 20, 30 and 40 go to 15, 29 and 43
  const BeatGrid::Outcome outcome = BeatGrid::putKeysOnBeat(&anim, grid(128.0));
  QCOMPARE(outcome.moved, 12);
  QCOMPARE(outcome.stayed, 0);
  QVERIFY(!outcome.gridOff);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(anim, joint), (QList<int>{0, 15, 29, 43, 60}));
  // the pose moved with its key, and the frame shown is the one before
  QCOMPARE(anim.getNode(shoulder)->frameData(29).rotation(), at30);
  QCOMPARE(anim.getFrame(), 12);
  QVERIFY(anim.dirty());

  // again: every key is on the beat already
  const BeatGrid::Outcome again = BeatGrid::putKeysOnBeat(&anim, grid(128.0));
  QCOMPARE(again.moved, 0);
  QCOMPARE(again.stayed, 0);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(anim, joint), (QList<int>{0, 15, 29, 43, 60}));

  // off: nothing moves
  const BeatGrid::Outcome off = BeatGrid::putKeysOnBeat(&anim, BeatGrid::Grid());
  QVERIFY(off.gridOff);
  QCOMPARE(off.moved, 0);
  QCOMPARE(BeatGrid::putKeysOnBeat(nullptr, grid(128.0)).moved, 0);
}

void TestBeatGrid::putKeysKeepOrder()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  // 60 BPM: beats 1 and 31 only. The keys at 20, 30 and 40 all want beat 31: the
  // nearest (30) moves, 20 and 40 stay, so the keys keep their order
  const BeatGrid::Outcome outcome = BeatGrid::putKeysOnBeat(&anim, grid(60.0));
  QCOMPARE(outcome.moved, 4);
  QCOMPARE(outcome.stayed, 8);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(anim, joint), (QList<int>{0, 20, 31, 40, 60}));

  // 90 BPM from frame 0: beats 0, 20, 40 and 60. The keys at 20 and 40 are on the beat;
  // 30 is as near to 20 as to 40, a tie goes to the earlier beat, which has a key: it stays
  BVH bvh2;
  Animation even(&bvh2, wavePath());
  setUpJoints(even);
  const BeatGrid::Outcome tie = BeatGrid::putKeysOnBeat(&even, grid(90.0, 0));
  QCOMPARE(tie.moved, 0);
  QCOMPARE(tie.stayed, 4);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(even, joint), (QList<int>{0, 20, 30, 40, 60}));
}

void TestBeatGrid::putKeysIsOneUndoStep()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  QAction undoAction{QStringLiteral("Undo")};
  QAction redoAction{QStringLiteral("Redo")};
  UndoController undo{&undoAction, &redoAction};
  undo.setAnimation(&anim);
  QCoreApplication::processEvents();
  const Animation::Snapshot start = anim.snapshot();
  QVERIFY(BeatGrid::putKeysOnBeat(&anim, grid(128.0)).changed());
  QCoreApplication::processEvents();
  const Animation::Snapshot onBeat = anim.snapshot();
  QVERIFY(onBeat != start);
  // one Undo takes all twelve moves back, one Redo brings them again
  QVERIFY(undo.undo());
  QVERIFY(anim.snapshot() == start);
  for (const QString& joint : armJoints) QCOMPARE(keysOf(anim, joint), (QList<int>{0, 20, 30, 40, 60}));
  QVERIFY(undo.redo());
  QVERIFY(anim.snapshot() == onBeat);
}

void TestBeatGrid::messages()
{
  BeatGrid::Outcome o;
  QCOMPARE(BeatGrid::message(o), QStringLiteral("All keys are already on the beat."));
  o.moved = 1;
  QCOMPARE(BeatGrid::message(o), QStringLiteral("1 key moved onto the beat. Undo takes it back."));
  o.moved = 12;
  QCOMPARE(BeatGrid::message(o), QStringLiteral("12 keys moved onto the beat. Undo takes it back."));
  o.stayed = 1;
  QCOMPARE(BeatGrid::message(o), QStringLiteral("12 keys moved onto the beat. 1 key stayed: another key is already on its beat. Undo takes it back."));
  o.moved = 0;
  o.stayed = 8;
  QCOMPARE(BeatGrid::message(o), QStringLiteral("0 keys moved onto the beat. 8 keys stayed: another key is already on their beat."));
  BeatGrid::Outcome off;
  off.gridOff = true;
  QCOMPARE(BeatGrid::message(off), QStringLiteral("Turn on the beat grid first: Edit > Beat grid..."));

  QCOMPARE(BeatGrid::gridMessage(grid(120.0), 30), QStringLiteral("Beat grid on: 120 BPM, one beat is 15 frames."));
  QCOMPARE(BeatGrid::gridMessage(grid(128.0), 30), QStringLiteral("Beat grid on: 128 BPM, one beat is 14.1 frames."));
  QCOMPARE(BeatGrid::gridMessage(grid(85.5), 30), QStringLiteral("Beat grid on: 85.5 BPM, one beat is 21.1 frames."));
  QCOMPARE(BeatGrid::gridMessage(BeatGrid::Grid(), 30), QStringLiteral("Beat grid off."));

  // why Put keys on the beat is greyed, in this order
  QCOMPARE(BeatGrid::putBlocked(false, true, false), QStringLiteral("Open an animation first."));
  QCOMPARE(BeatGrid::putBlocked(true, true, false), QStringLiteral("Stop playing first."));
  QCOMPARE(BeatGrid::putBlocked(true, false, false), QStringLiteral("Turn on the beat grid first: Edit > Beat grid..."));
  QVERIFY(BeatGrid::putBlocked(true, false, true).isEmpty());
  for (const QString& sentence : BeatGrid::tr(BeatGrid::gridOff).split(QStringLiteral(": ")))
    QVERIFY2(sentence.split(QLatin1Char(' ')).size() <= 12, qPrintable(sentence));
}

void TestBeatGrid::timelineSnaps()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  TimelineView view;
  Timeline* line = view.getTimeline();
  line->setAnimation(&anim);
  // no grid: the frame itself
  QCOMPARE(line->snapToBeat(22, Qt::NoModifier), 22);
  anim.setExtensions(BeatGrid::withGrid(anim.extensions(), grid(128.0)));
  line->beatGridChanged();
  QCOMPARE(line->snapToBeat(22, Qt::NoModifier), 15);
  QCOMPARE(line->snapToBeat(23, Qt::NoModifier), 29);
  // Alt places freely
  QCOMPARE(line->snapToBeat(22, Qt::AltModifier), 22);
  // snapping off: the lines stay, the key goes where it is dragged
  anim.setExtensions(BeatGrid::withGrid(anim.extensions(), grid(128.0, 1, 4, false)));
  QCOMPARE(line->snapToBeat(22, Qt::NoModifier), 22);
}

void TestBeatGrid::timelineDragSnaps()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  anim.setExtensions(BeatGrid::withGrid(anim.extensions(), grid(128.0)));
  TimelineView view;
  view.resize(1200, 500);
  Timeline* line = view.getTimeline();
  line->setAnimation(&anim);
  view.show();
  QVERIFY(QTest::qWaitForWindowExposed(&view));
  const int hand = trackOf(anim, QStringLiteral("rHand"));
  const int row = line->rows().rowOfTrack(hand);
  QVERIFY(row >= 0);
  const int y = row * Constants::lineHeight() + Constants::lineHeight() / 2;
  auto at = [](int frame) { return frame * Constants::keyWidth() + Constants::keyWidth() / 2; };

  // press on the key at frame 20, drag it to frame 24: it lands on beat 29 (24 is nearer to 29 than to 15)
  QTest::mousePress(line, Qt::LeftButton, Qt::NoModifier, QPoint(at(20), y));
  QMouseEvent move(QEvent::MouseMove, QPointF(at(24), y), line->mapToGlobal(QPointF(at(24), y)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(line, &move);
  QTest::mouseRelease(line, Qt::LeftButton, Qt::NoModifier, QPoint(at(24), y));
  // 29 has no key of the hand yet, so the key moved there; 30 still has its own
  QCOMPARE(keysOf(anim, QStringLiteral("rHand")), (QList<int>{0, 29, 30, 40, 60}));

  // with Alt the key goes where it is dragged
  QTest::mousePress(line, Qt::LeftButton, Qt::NoModifier, QPoint(at(40), y));
  QMouseEvent free(QEvent::MouseMove, QPointF(at(47), y), line->mapToGlobal(QPointF(at(47), y)), Qt::NoButton, Qt::LeftButton, Qt::AltModifier);
  QCoreApplication::sendEvent(line, &free);
  QTest::mouseRelease(line, Qt::LeftButton, Qt::AltModifier, QPoint(at(47), y));
  QCOMPARE(keysOf(anim, QStringLiteral("rHand")), (QList<int>{0, 29, 30, 47, 60}));
}

void TestBeatGrid::timelineDrawsBeats()
{
  BVH bvh;
  Animation anim(&bvh, wavePath());
  setUpJoints(anim);
  TimelineView view;
  view.resize(1200, 500);
  Timeline* line = view.getTimeline();
  line->setAnimation(&anim);
  view.show();
  QVERIFY(QTest::qWaitForWindowExposed(&view));
  // a joint without keys gets a row when it is picked: no key and no move line covers its beats
  const int picked = trackOf(anim, QStringLiteral("lHand"));
  line->selectTrack(picked);
  const int row = line->rows().rowOfTrack(picked);
  QVERIFY(row >= 0);
  const int y = row * Constants::lineHeight() + 1;
  auto center = [](int frame) { return frame * Constants::keyWidth() + Constants::keyWidth() / 2; };
  auto picture = [line]()
  {
    line->repaint();
    return line->grab().toImage();
  };
  const QImage off = picture();
  anim.setExtensions(BeatGrid::withGrid(anim.extensions(), grid(128.0)));
  line->beatGridChanged();
  const QImage on = picture();
  const qreal ratio = on.devicePixelRatio();
  auto pixel = [ratio](const QImage& image, int x, int y) { return image.pixel(int(x * ratio), int(y * ratio)); };
  // beat 2 (frame 15) is a thin line: one pixel wide
  QVERIFY(pixel(off, center(15), y) != pixel(on, center(15), y));
  QCOMPARE(pixel(off, center(15) - 1, y), pixel(on, center(15) - 1, y));
  QCOMPARE(pixel(off, center(15) + 1, y), pixel(on, center(15) + 1, y));
  // beat 5 (frame 57) starts the second bar: two pixels wide
  QVERIFY(pixel(off, center(57), y) != pixel(on, center(57), y));
  QVERIFY(pixel(off, center(57) - 1, y) != pixel(on, center(57) - 1, y));
  QCOMPARE(pixel(off, center(57) + 1, y), pixel(on, center(57) + 1, y));
  // between the beats nothing changes
  QCOMPARE(pixel(off, center(22), y), pixel(on, center(22), y));
  // the colours of the lines come from the theme (src/timelinelook.h)
  QCOMPARE(QColor(pixel(on, center(15), y)), TimelineLook::beatLine(true, line->rows().areaOfTrack(picked), Theme::isDark()));
  QCOMPARE(QColor(pixel(on, center(57), y)), TimelineLook::barLine(true, line->rows().areaOfTrack(picked), Theme::isDark()));
  QCOMPARE(TimelineLook::beatLineWidth(), 1);
  QCOMPARE(TimelineLook::barLineWidth(), 2);
}

void TestBeatGrid::dialogDefaults()
{
  BeatGridDialog dialog(BeatGrid::Grid(), 30, 61);
  QCOMPARE(dialog.windowTitle(), QStringLiteral("Beat grid"));
  QVERIFY(!dialog.showBox()->isChecked());
  QCOMPARE(dialog.showBox()->text(), QStringLiteral("Show beats on the timeline"));
  QCOMPARE(dialog.bpmBox()->value(), 120.0);
  QCOMPARE(dialog.bpmBox()->minimum(), 20.0);
  QCOMPARE(dialog.bpmBox()->maximum(), 300.0);
  QCOMPARE(dialog.beatsPerBarBox()->value(), 4);
  QCOMPARE(dialog.firstBeatBox()->value(), 2);   // frame 1 on screen is the start pose
  QCOMPARE(dialog.firstBeatBox()->maximum(), 61);
  QVERIFY(dialog.snapBox()->isChecked());
  QCOMPARE(dialog.snapBox()->text(), QStringLiteral("Keys snap to the beat"));
  QCOMPARE(dialog.tapButton()->text(), QStringLiteral("Tap the beat"));
  QCOMPARE(dialog.useButton()->text(), QStringLiteral("Use this grid"));
  QCOMPARE(dialog.cancelButton()->text(), QStringLiteral("Cancel"));
  QVERIFY(dialog.useButton()->isDefault());
  // off: the fields are greyed, Tap the beat is not (tapping turns the grid on)
  QVERIFY(!dialog.bpmBox()->isEnabled());
  QVERIFY(!dialog.beatsPerBarBox()->isEnabled());
  QVERIFY(!dialog.firstBeatBox()->isEnabled());
  QVERIFY(!dialog.snapBox()->isEnabled());
  QVERIFY(dialog.tapButton()->isEnabled());
  QVERIFY(!dialog.grid().on());

  // an animation with a grid opens with it
  BeatGridDialog withGrid(grid(128.0, 4, 3, false), 30, 61);
  QVERIFY(withGrid.showBox()->isChecked());
  QCOMPARE(withGrid.bpmBox()->value(), 128.0);
  QCOMPARE(withGrid.beatsPerBarBox()->value(), 3);
  QCOMPARE(withGrid.firstBeatBox()->value(), 5);
  QVERIFY(!withGrid.snapBox()->isChecked());
  QVERIFY(withGrid.grid() == grid(128.0, 4, 3, false));
}

void TestBeatGrid::dialogTapAndSize()
{
  BeatGridDialog dialog(BeatGrid::Grid(), 30, 120);
  dialog.tap(10000);
  QVERIFY(!dialog.showBox()->isChecked());
  dialog.tap(10500);
  dialog.tap(11000);
  dialog.tap(11500);
  QVERIFY(dialog.showBox()->isChecked());
  QCOMPARE(dialog.bpmBox()->value(), 120.0);
  QCOMPARE(dialog.sizeLabel()->text(), QStringLiteral("One beat is 15 frames at 30 frames a second. A bar is 60 frames."));
  dialog.beatsPerBarBox()->setValue(3);
  QCOMPARE(dialog.sizeLabel()->text(), QStringLiteral("One beat is 15 frames at 30 frames a second. A bar is 45 frames."));
  // a pause starts again
  dialog.tap(20000);
  dialog.tap(20469);
  dialog.tap(20938);
  dialog.tap(21406);
  dialog.tap(21875);
  QCOMPARE(dialog.bpmBox()->value(), 128.0);
  QCOMPARE(dialog.sizeLabel()->text(), QStringLiteral("One beat is 14.1 frames at 30 frames a second. A bar is 42.2 frames."));
  dialog.firstBeatBox()->setValue(10);
  QVERIFY(dialog.grid() == grid(128.0, 9, 3, true));
  // switched off: no grid, no size line
  dialog.showBox()->setChecked(false);
  QVERIFY(!dialog.grid().on());
  QVERIFY(dialog.sizeLabel()->isHidden());
  QCOMPARE(BeatGridSpec::sizeLine(BeatGrid::Grid(), 30), QString());
}

void TestBeatGrid::dialogKeyboard()
{
  {
    BeatGridDialog dialog(grid(100.0), 30, 61);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QCOMPARE(QApplication::focusWidget(), static_cast<QWidget*>(dialog.showBox()));
    // Esc closes without a change
    QTest::keyClick(&dialog, Qt::Key_Escape);
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
  }
  {
    BeatGridDialog dialog(grid(100.0), 30, 61);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    // Space on the switch, then Enter: Use this grid
    QTest::keyClick(dialog.showBox(), Qt::Key_Space);
    QVERIFY(!dialog.showBox()->isChecked());
    QTest::keyClick(dialog.showBox(), Qt::Key_Space);
    QVERIFY(dialog.showBox()->isChecked());
    QTest::keyClick(&dialog, Qt::Key_Return);
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(dialog.grid() == grid(100.0));
  }
}

QTEST_MAIN(TestBeatGrid)
#include "tst_beatgrid.moc"
