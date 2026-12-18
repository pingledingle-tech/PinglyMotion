/*
 * PinglyMotion
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

// What a screen reader hears about the current frame (src/framespeech.h, audit 18 Dec 2026), run with
// real widgets: the names it reads, and what is said out loud when (caught with Qt's accessibility
// update handler, as a screen reader would get it). The announcement needs Qt 6.8 or newer; on an
// older Qt that part is skipped and only the names are checked.

#include <QtTest>
#include <QAccessible>
#include <QApplication>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QWidget>

#include "framespeech.h"

namespace
{
  QStringList said;
  int otherEvents = 0;

  void listen(QAccessibleEvent* event)
  {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (event->type() == QAccessible::Announcement)
    {
      said << static_cast<QAccessibleAnnouncementEvent*>(event)->message();
      return;
    }
#else
    Q_UNUSED(event)
#endif
    ++otherEvents;
  }

  // the play row as the window has it: the frame number and the frame slider
  struct PlayRow
  {
    QWidget window;
    QLabel* label = new QLabel(QStringLiteral("1"));
    QSlider* slider = new QSlider(Qt::Horizontal);
    PlayRow()
    {
      auto* row = new QHBoxLayout(&window);
      row->addWidget(slider);
      row->addWidget(label);
      slider->setRange(0, 29);
    }
  };
}

class TestFrameSpeech : public QObject
{
  Q_OBJECT

private slots:
  void init()
  {
    said.clear();
    QAccessible::installUpdateHandler(listen);
    QAccessible::setActive(true);
  }
  void cleanup()
  {
    QAccessible::installUpdateHandler(nullptr);
    QAccessible::setActive(false);
  }

  void theUserSeesFramesFromOne()
  {
    QCOMPARE(FrameSpeech::text(0, 30), QStringLiteral("Frame 1 of 30"));
    QCOMPARE(FrameSpeech::text(29, 30), QStringLiteral("Frame 30 of 30"));
  }

  void labelAndSliderAreNamedAfterTheFrame()
  {
    PlayRow row;
    row.slider->setValue(2);
    FrameSpeech::update(row.label, row.slider, 30, true);
    QCOMPARE(row.label->accessibleName(), QStringLiteral("Frame 3 of 30"));
    QCOMPARE(row.slider->accessibleName(), QStringLiteral("Frame 3 of 30"));
    // what a screen reader asks for
    QAccessibleInterface* slider = QAccessible::queryAccessibleInterface(row.slider);
    QVERIFY(slider);
    QCOMPARE(slider->text(QAccessible::Name), QStringLiteral("Frame 3 of 30"));
    // a new frame count renames it at once, without a word
    said.clear();
    QCOMPARE(FrameSpeech::update(row.label, row.slider, 60, false), false);
    QCOMPARE(row.label->accessibleName(), QStringLiteral("Frame 3 of 60"));
    QVERIFY(said.isEmpty());
  }

  void steppingWhileStoppedIsSaidOutLoud()
  {
#if QT_VERSION < QT_VERSION_CHECK(6, 8, 0)
    QSKIP("announcements need Qt 6.8 or newer");
#else
    PlayRow row;
    row.slider->setValue(4);
    QVERIFY(FrameSpeech::update(row.label, row.slider, 30, true));
    QCOMPARE(said, QStringList{QStringLiteral("Frame 5 of 30")});
    row.slider->setValue(5);
    QVERIFY(FrameSpeech::update(row.label, row.slider, 30, true));
    QCOMPARE(said.last(), QStringLiteral("Frame 6 of 30"));
#endif
  }

  void playingDraggingOrFocusedSaysNothing()
  {
    PlayRow row;
    row.window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&row.window));
    // playing: the frames go by too fast to say
    QCOMPARE(FrameSpeech::update(row.label, row.slider, 30, false), false);
    // dragging the slider
    row.slider->setSliderDown(true);
    QCOMPARE(FrameSpeech::update(row.label, row.slider, 30, true), false);
    row.slider->setSliderDown(false);
    // the slider has the focus: the screen reader says its value itself
    row.window.activateWindow();
    row.slider->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&row.window));
    QTRY_VERIFY(row.slider->hasFocus());
    QCOMPARE(FrameSpeech::update(row.label, row.slider, 30, true), false);
    QVERIFY(said.isEmpty());
    // the names still follow
    QCOMPARE(row.label->accessibleName(), QStringLiteral("Frame 1 of 30"));
  }

  void nothingIsSaidWithoutAScreenReader()
  {
    QAccessible::setActive(false);
    PlayRow row;
    QCOMPARE(FrameSpeech::update(row.label, row.slider, 30, true), false);
    QVERIFY(said.isEmpty());
    QCOMPARE(row.slider->accessibleName(), QStringLiteral("Frame 1 of 30"));
  }

  // the window uses it where the frame moves and where the frame count changes
  void theWindowUsesIt()
  {
    QFile scene(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindowscene.cpp"));
    QVERIFY(scene.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(scene.readAll()).contains(QStringLiteral(
        "FrameSpeech::update(ui->currentFrameLabel,ui->currentFrameSlider,ui->framesSpin->value(),playstate==PLAYSTATE_STOPPED);")));
    QFile fields(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindowfields.cpp"));
    QVERIFY(fields.open(QIODevice::ReadOnly));
    QVERIFY(QString::fromUtf8(fields.readAll()).contains(QStringLiteral(
        "FrameSpeech::update(ui->currentFrameLabel,ui->currentFrameSlider,anim->getNumberOfFrames(),false);")));
  }
};

QTEST_MAIN(TestFrameSpeech)
#include "tst_framespeech.moc"
