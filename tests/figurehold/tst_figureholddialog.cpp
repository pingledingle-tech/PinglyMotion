/*
 * PinglyMotion - tests of Edit > Hold a hand on the other figure... (WP-19
 * task 2, src/figureholddialog.*)
 *
 * Every text and reason exactly, the joints the list offers (each one found
 * in the program's skeleton), the window's first choices, and the options it
 * gives for every choice, frames counted from 1 as the timeline counts.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animfile.h"
#include "figurehold.h"
#include "figureholddialog.h"
#include "figureholdopen.h"

#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QtTest>

class TestFigureHoldDialog : public QObject
{
  Q_OBJECT

  private slots:
    void textsAreExact()
    {
      using namespace FigureHoldSpec;
      QCOMPARE(QString::fromLatin1(title), QStringLiteral("Hold a hand on the other figure"));
      QCOMPARE(QString::fromLatin1(line), QStringLiteral("The active figure's hand follows a joint of the other figure. Only its arm moves."));
      QCOMPARE(QString::fromLatin1(needTwo), QStringLiteral("Add a second figure first."));
      QCOMPARE(QString::fromLatin1(handLabel), QStringLiteral("Hand"));
      QCOMPARE(QString::fromLatin1(targetLabel), QStringLiteral("Hold on to"));
      QCOMPARE(QString::fromLatin1(whereItIs), QStringLiteral("Where the hand is now"));
      QCOMPARE(QString::fromLatin1(whereItIsLine), QStringLiteral("The spot moves and turns with the joint."));
      QCOMPARE(QString::fromLatin1(onJoint), QStringLiteral("On the joint"));
      QCOMPARE(QString::fromLatin1(allFrames), QStringLiteral("All frames"));
      QCOMPARE(QString::fromLatin1(someFrames), QStringLiteral("From frame"));
      QCOMPARE(QString::fromLatin1(hold), QStringLiteral("Hold the hand"));
      // plain words: no sentence longer than 12 words (docs/DESIGN_CHARTER.md)
      for (const char* text : {line, needTwo, whereItIsLine})
        for (const QString& sentence : QString::fromLatin1(text).split(QStringLiteral(". ")))
          QVERIFY2(sentence.split(QLatin1Char(' ')).size() <= 12, qPrintable(sentence));
    }

    void theReasonsComeInOrder()
    {
      QCOMPARE(FigureHoldSpec::blocked(false, 0, false), QStringLiteral("Open an animation first."));
      QCOMPARE(FigureHoldSpec::blocked(true, 1, false), QStringLiteral("Add a second figure first."));
      QCOMPARE(FigureHoldSpec::blocked(true, 1, true), QStringLiteral("Add a second figure first."));
      QCOMPARE(FigureHoldSpec::blocked(true, 2, true), QStringLiteral("Stop playing first."));
      QCOMPARE(FigureHoldSpec::blocked(true, 2, false), QString());
    }

    void everyJointInTheListIsInTheSkeleton()
    {
      const AnimFile::Animation& skeleton = FigureHoldOpen::programSkeleton(false);
      QVERIFY(!skeleton.joints.isEmpty());
      QStringList labels;
      for (const FigureHoldSpec::Target& target : FigureHoldSpec::targets)
      {
        QVERIFY2(FigureHold::findTarget(skeleton, QString::fromLatin1(target.joint)) >= 0, target.joint);
        QVERIFY2(!labels.contains(QString::fromLatin1(target.label)), target.label);
        labels << QString::fromLatin1(target.label);
      }
      QCOMPARE(labels.size(), 17);
      QCOMPARE(labels.first(), QStringLiteral("Right hand"));
      QCOMPARE(labels.last(), QStringLiteral("Left knee"));
    }

    void theWindowStartsWithTheUsualChoices()
    {
      FigureHoldDialog dialog(40, 11);
      QCOMPARE(dialog.objectName(), QStringLiteral("figureHoldDialog"));
      QCOMPARE(dialog.windowTitle(), QStringLiteral("Hold a hand on the other figure"));
      QCOMPARE(dialog.titleLabel()->text(), QStringLiteral("Hold a hand on the other figure"));
      QCOMPARE(dialog.handBox()->count(), 2);
      QCOMPARE(dialog.handBox()->itemText(0), QStringLiteral("Right hand"));
      QCOMPARE(dialog.handBox()->itemText(1), QStringLiteral("Left hand"));
      QCOMPARE(dialog.targetBox()->count(), 17);
      QVERIFY(dialog.whereItIsButton()->isChecked());
      QVERIFY(!dialog.onJointButton()->isChecked());
      QVERIFY(dialog.allFramesButton()->isChecked());
      QVERIFY(!dialog.fromBox()->isEnabled());
      QVERIFY(!dialog.toBox()->isEnabled());
      // frames count from 1; frame 1 is the start pose and is never held
      QCOMPARE(dialog.fromBox()->minimum(), 2);
      QCOMPARE(dialog.toBox()->maximum(), 40);
      QCOMPARE(dialog.fromBox()->value(), 12);
      QCOMPARE(dialog.toBox()->value(), 40);
      QCOMPARE(dialog.holdButton()->text(), QStringLiteral("Hold the hand"));
      QVERIFY(dialog.holdButton()->isDefault());
      QCOMPARE(dialog.cancelButton()->text(), QStringLiteral("Cancel"));

      const FigureHold::Options o = dialog.options();
      QCOMPARE(o.hand, FigureHold::Hand::Right);
      QCOMPARE(o.target, QStringLiteral("rHand"));
      QCOMPARE(o.spot, FigureHold::Spot::WhereItIs);
      QCOMPARE(o.spotFrame, 11);
      QCOMPARE(o.firstFrame, 1);
      QCOMPARE(o.lastFrame, 39);
    }

    void theOptionsFollowTheChoices()
    {
      FigureHoldDialog dialog(40, 0);
      dialog.handBox()->setCurrentIndex(1);
      dialog.targetBox()->setCurrentIndex(dialog.targetBox()->findText(QStringLiteral("Right upper arm")));
      dialog.onJointButton()->setChecked(true);
      dialog.someFramesButton()->setChecked(true);
      QVERIFY(dialog.fromBox()->isEnabled());
      QVERIFY(dialog.toBox()->isEnabled());
      QCOMPARE(dialog.fromBox()->value(), 2);   // the current frame was the start pose
      dialog.fromBox()->setValue(10);
      dialog.toBox()->setValue(20);
      const FigureHold::Options o = dialog.options();
      QCOMPARE(o.hand, FigureHold::Hand::Left);
      QCOMPARE(o.target, QStringLiteral("rShldr"));
      QCOMPARE(o.spot, FigureHold::Spot::OnJoint);
      QCOMPARE(o.firstFrame, 9);
      QCOMPARE(o.lastFrame, 19);
      // from never goes past to, and to never before from
      dialog.fromBox()->setValue(30);
      QCOMPARE(dialog.toBox()->value(), 30);
      dialog.toBox()->setValue(5);
      QCOMPARE(dialog.fromBox()->value(), 5);
    }

    void cancelAndHoldCloseTheWindow()
    {
      FigureHoldDialog cancelled(10, 3);
      cancelled.show();
      QTest::mouseClick(cancelled.cancelButton(), Qt::LeftButton);
      QCOMPARE(cancelled.result(), int(QDialog::Rejected));
      FigureHoldDialog held(10, 3);
      held.show();
      QTest::mouseClick(held.holdButton(), Qt::LeftButton);
      QCOMPARE(held.result(), int(QDialog::Accepted));
    }

    // the window's side (src/pinglymotionwindowhold.cpp), read from its source as
    // tests/twofigures reads the rest of the two-figure wiring
    void theWindowRunsTheHoldAsOneUndoStep()
    {
      QFile file(QStringLiteral(PINGLYMOTION_SOURCE_DIR) + "/src/pinglymotionwindowhold.cpp");
      QVERIFY(file.open(QIODevice::ReadOnly));
      const QString source = QString::fromUtf8(file.readAll());
      // shown in Expert mode only, greyed with its reason
      QVERIFY(source.contains(QStringLiteral("m_holdHandAction->setVisible(UserSettings::expertMode());")));
      QVERIFY(source.contains(QStringLiteral("FigureHoldSpec::blocked(!m_empty,animationIds.count(),playstate!=PLAYSTATE_STOPPED)")));
      QVERIFY(source.contains(QStringLiteral("m_holdHandAction->setToolTip(why);")));
      // run from the menu: refused with the reason, the window, then both places, the limits,
      // one Undo step, the hold and the status line, in that order
      int last = source.indexOf(QStringLiteral("void PinglyMotionWindow::holdHandFromMenu()"));
      QVERIFY(last >= 0);
      for (const char* marker : {"if(!UserSettings::expertMode() || !why.isEmpty())", "statusBar()->showMessage(why,5000);",
                                 "FigureHoldDialog dialog(held->getNumberOfFrames(),held->getFrame(),this);",
                                 "if(dialog.exec()!=QDialog::Accepted) return;",
                                 "options.held=FigureHoldOpen::placementOf(held,FigureSpec::placeOffset(m_figurePlace.value(held,0)));",
                                 "options.other=FigureHoldOpen::placementOf(other,FigureSpec::placeOffset(m_figurePlace.value(other,0)));",
                                 "options.limits=FootLock::programLimits();", "m_undo->recordPending();",
                                 "FigureHoldOpen::apply(*scene->bvh(),held,other,options);",
                                 "statusBar()->showMessage(FigureHoldOpen::message(outcome),10000);"})
      {
        const int at = source.indexOf(QLatin1String(marker), last + 1);
        QVERIFY2(at > last, marker);
        last = at;
      }
    }
};

QTEST_MAIN(TestFigureHoldDialog)
#include "tst_figureholddialog.moc"
