/*
 * PinglyMotion - tests of the real main window and its 3D view.
 *
 * The window is built from the library pinglymotion_app, the same code the program links
 * (src/CMakeLists.txt), so these tests run the window the user gets: the title, the menus,
 * opening and saving through the window's own file code (the control commands the AI
 * Assistant uses, without the network), and the camera moves of the mouse in the 3D view.
 * Before, the tests only built copies of the window or read its source text.
 *
 * The window is not shown (no OpenGL on the offscreen platform) and queueAfterShow() is never
 * called, so the welcome card and the update check stay away; QStandardPaths' test mode keeps the settings and folders out of the user's own.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QAction>
#include <QCursor>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QDockWidget>
#include <QIcon>
#include <QtTest>

#include <functional>
#include <memory>

#include "animationview.h"
#include "bodylist.h"
#include "bodyshape.h"
#include "camera.h"
#include "selectedjointpanel.h"
#include "constants.h"
#include "dingle.h"
#include "handstab.h"
#include "pinglymotionwindow.h"
#include "recovery.h"
#include "usersettings.h"
#include "textsize.h"
#include "uirender.h"
#include <QDialog>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QTimer>

namespace
{
  // a mouse drag sent straight to the widget (the window is not shown, so QTest's mouse functions,
  // which go through the platform window, cannot be used): press, ten moves with the button held,
  // release; the cursor follows, as the view reads it
  // answers the next modal dialog of kind T (a file picker or a question) that opens while the
  // code under test waits in it: "answer" gets the dialog and closes it; a dialog of another
  // kind (the picker that is still closing when the question comes) is not touched
  template <class T>
  void whenADialogOpens(const std::function<void(T*)>& answer)
  {
    auto* poll = new QTimer;
    poll->setInterval(20);
    QObject::connect(poll, &QTimer::timeout, poll, [poll, answer] {
      T* dialog = qobject_cast<T*>(QApplication::activeModalWidget());
      if (!dialog || !dialog->isVisible()) return;
      poll->stop();
      poll->deleteLater();
      answer(dialog);
    });
    poll->start();
  }

  // types the whole path into the file picker's name field, as a user does (selectFile does not
  // replace the suggested name with one of a file that does not exist yet), and presses Save
  void saveUnder(QFileDialog* picker, const QString& file)
  {
    auto* name = picker->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"));
    QVERIFY(name);
    name->setText(file);
    QMetaObject::invokeMethod(picker, "accept");
  }

  void drag(QWidget* widget, Qt::MouseButton button, const QPoint& from, const QPoint& to)
  {
    auto send = [widget](QEvent::Type type, const QPoint& at, Qt::MouseButton changed, Qt::MouseButtons held)
    {
      // the 3D view measures a camera drag with the cursor position on the screen
      QCursor::setPos(widget->mapToGlobal(at));
      QMouseEvent event(type, QPointF(at), QPointF(widget->mapToGlobal(at)), changed, held, Qt::NoModifier);
      QApplication::sendEvent(widget, &event);
    };
    send(QEvent::MouseButtonPress, from, button, button);
    for (int i = 1; i <= 10; i++) send(QEvent::MouseMove, from + (to - from) * i / 10, Qt::NoButton, button);
    send(QEvent::MouseButtonRelease, to, button, Qt::NoButton);
  }

  // answers the message boxes that open next, in this order: clicks the given button of each one and
  // keeps its text. A box beyond the list, one without that button, or any other modal dialog is closed
  // (rejected) and noted, so a test never hangs on a question it did not expect
  class BoxAnswers : public QObject
  {
    public:
      explicit BoxAnswers(const QList<QMessageBox::StandardButton>& answers) : m_answers(answers)
      {
        m_timer.setInterval(10);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this]() { answer(); });
        m_timer.start();
      }
      QStringList texts;
      int unexpected = 0;

    private:
      void answer()
      {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
          QDialog* dialog = qobject_cast<QDialog*>(widget);
          if (!dialog || !dialog->isVisible() || !dialog->isModal()) continue;
          QMessageBox* box = qobject_cast<QMessageBox*>(dialog);
          if (!box)
          {
            // another dialog (a file picker, for example) is never expected here
            unexpected++;
            dialog->reject();
            return;
          }
          texts << box->text();
          QAbstractButton* button = m_answers.isEmpty() ? nullptr : box->button(m_answers.takeFirst());
          if (button) button->click();
          else
          {
            unexpected++;
            box->reject();
          }
          return;
        }
      }
      QList<QMessageBox::StandardButton> m_answers;
      QTimer m_timer;
  };
}

class TestMainWindow : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void cleanup();

    void startsWithAnUntitledAnimation();
    void everyWindowShowsTheProgramIcon();
    void menusHoldTheirActions();
    void openedFileShowsOnlyItsNameInTheTitle();
    void saveAndOpenAgainKeepsTheAnimation();
    void refusesAPathOutsideTheWorkFolder();
    void leftDragInEmptySpaceTurnsTheCamera();
    void rightDragMovesTheCamera();
    void wheelZoomsTheCamera();
    void viewKeysTurnTheCamera();
    void controlCameraMatchesTheView();
    void jointsOnAndOffInAurora();
    void bodyShapeFromAFile();
    void bodyListSwitchesAndComesBack();
    void libraryClipOpensWithLivingHands();
    void unsavedWorkIsKeptAndComesBack();
    void fileMenuSaveAndSaveAs();

    void lightDialogFollowsEveryEdge();
    void closingUnsavedWorkAsksAndCancelKeepsIt();
    void dontSaveThrowsOnlyTheChangesAway();
    void saveInTheQuestionWritesTheFile();
    void failedSaveKeepsTheWork();

  private:
    // opens a copy of the example in its own folder of the work folder and changes the frame rate;
    // returns the new frame rate
    int openAndChange(const QString& folder);
    int fpsOnDisk(const QString& path);
    QJsonObject run(const QJsonObject& request);
    AnimationView* view() const;

    QTemporaryDir m_work;
    std::unique_ptr<PinglyMotionWindow> m_window;
};

void TestMainWindow::initTestCase()
{
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_work.isValid());
  // the example the tests open and save, in a work folder of the test's own
  QVERIFY(QFile::copy(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/jump.dingle"), m_work.filePath("jump.dingle")));
  UserSettings::readSettings();
  // WP-26 part 2: no body shape kept from an earlier run
  BodyShape::forget();
  // the named body list: none kept from an earlier run
  QFile::remove(BodyList::path());
  // no unsaved work kept by an earlier run that was stopped (src/recovery.h)
  QDir(Recovery::defaultRoot()).removeRecursively();
}

void TestMainWindow::init()
{
  m_window = std::make_unique<PinglyMotionWindow>();
  // not shown: the offscreen platform of the tests has no OpenGL, and showing an OpenGL widget
  // there crashes in Qt. The window's code, menus and the 3D view's mouse handling run all the same;
  // the view is only given a size, as the layout would
  m_window->resize(1280, 900);
  QVERIFY(view());
  view()->resize(800, 500);
  view()->setCameraHabit(CameraHabit::PinglyMotion);
}

void TestMainWindow::cleanup()
{
  // a test that changed the animation leaves it unsaved: start the next one from a new window
  run(QJsonObject{{"command", "new_animation"}, {"discard", true}});
  // a test that failed half-way may leave unsaved work: closing the window would ask, so the answer is ready
  BoxAnswers closing({QMessageBox::Discard});
  m_window.reset();
  // closing the window ends with qApp->exit() (fileExit, as when the program ends), after which every
  // exec() returns at once: a question box would not wait for its answer in the next test. A short run
  // of the application's own loop clears that again
  // (exit, not quit: quit would first try to close every window). It must stay after the reset above
  QTimer::singleShot(0, qApp, []() { QCoreApplication::exit(0); });
  QCoreApplication::exec();
}

QJsonObject TestMainWindow::run(const QJsonObject& request)
{
  return m_window->controlForTests(request, m_work.path());
}

AnimationView* TestMainWindow::view() const
{
  return m_window->findChild<AnimationView*>();
}

void TestMainWindow::startsWithAnUntitledAnimation()
{
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  QVERIFY2(state.value("ok").toBool(), qPrintable(state.value("error").toString()));
  QCOMPARE(state.value("file").toString(), QString());
  QVERIFY(state.value("frames").toInt() > 0);
  const QString title = m_window->windowTitle();
  QVERIFY2(title.startsWith(QStringLiteral("PinglyMotion ") + Constants::buildLabel() + QStringLiteral(" [")), qPrintable(title));
  QVERIFY2(!title.contains(QLatin1Char('/')) || title.indexOf(QLatin1Char('/')) > title.indexOf(QLatin1Char(']')), qPrintable(title));
}

void TestMainWindow::everyWindowShowsTheProgramIcon()
{
  // the stick figure from src/icons/pinglymotion.ico, in the sizes Windows and Linux use for the
  // title bar (16), the taskbar (24, 32, 48) and Alt+Tab (256): before, the running program had none
  const QIcon icon = m_window->windowIcon();
  QVERIFY(!icon.isNull());
  for (const int side : {16, 24, 32, 48, 256})
    QVERIFY2(icon.availableSizes().contains(QSize(side, side)), qPrintable(QString::number(side)));
  QVERIFY(icon.pixmap(QSize(32, 32)).toImage().pixelColor(0, 0).alpha() < 30);   // the corners are see-through
  // every other window without an icon of its own gets the program's: a panel taken out of the
  // window, and a dialog without a parent
  QCOMPARE(QApplication::windowIcon().cacheKey(), icon.cacheKey());
  const QList<QDockWidget*> panels = m_window->findChildren<QDockWidget*>();
  QVERIFY(!panels.isEmpty());
  for (QDockWidget* panel : panels)
    QVERIFY2(!panel->windowIcon().isNull(), qPrintable(panel->objectName()));
  QDialog lonely;
  QCOMPARE(lonely.windowIcon().cacheKey(), icon.cacheKey());
}

void TestMainWindow::menusHoldTheirActions()
{
  const QStringList menus = {"menuFile", "menuEdit", "menuView", "menuHelp"};
  for (const QString& name : menus)
    QVERIFY2(m_window->findChild<QMenu*>(name), qPrintable(name));
  QMenu* file = m_window->findChild<QMenu*>("menuFile");
  const QStringList inFile = {"fileNewAction", "fileOpenAction", "fileSaveAction", "fileSaveAsAction",
                              "fileExportForSecondLifeAction"};
  for (const QString& name : inFile)
  {
    QAction* action = m_window->findChild<QAction*>(name);
    QVERIFY2(action, qPrintable(name));
    QVERIFY2(file->actions().contains(action), qPrintable(name));
    QVERIFY2(!action->text().isEmpty(), qPrintable(name));
  }
  // with an animation open, New, Open and Save as can be used
  for (const char* name : {"fileNewAction", "fileOpenAction", "fileSaveAsAction"})
    QVERIFY2(m_window->findChild<QAction*>(name)->isEnabled(), name);
}

void TestMainWindow::openedFileShowsOnlyItsNameInTheTitle()
{
  const QJsonObject opened = run(QJsonObject{{"command", "open_file"}, {"path", "jump.dingle"}});
  QVERIFY2(opened.value("ok").toBool(), qPrintable(opened.value("error").toString()));
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  QVERIFY(state.value("file").toString().endsWith(QStringLiteral("jump.dingle")));
  QVERIFY(state.value("frames").toInt() > 1);
  const QString title = m_window->windowTitle();
  QVERIFY2(title.contains(QStringLiteral("[jump.dingle]")), qPrintable(title));
  // the folder (on a real computer it holds the user name) is not in the title
  QVERIFY2(!title.contains(QDir::toNativeSeparators(m_work.path())) && !title.contains(m_work.path()), qPrintable(title));
}

void TestMainWindow::saveAndOpenAgainKeepsTheAnimation()
{
  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "jump.dingle"}}).value("ok").toBool());
  const QJsonObject before = run(QJsonObject{{"command", "state"}});
  const QJsonObject saved = run(QJsonObject{{"command", "save_file"}, {"path", "copy.dingle"}});
  QVERIFY2(saved.value("ok").toBool(), qPrintable(saved.value("error").toString()));
  QVERIFY(QFile::exists(m_work.filePath("copy.dingle")));
  QVERIFY(m_window->windowTitle().contains(QStringLiteral("[copy.dingle]")));

  QVERIFY(run(QJsonObject{{"command", "new_animation"}}).value("ok").toBool());
  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "copy.dingle"}}).value("ok").toBool());
  const QJsonObject after = run(QJsonObject{{"command", "state"}});
  QCOMPARE(after.value("frames").toInt(), before.value("frames").toInt());
  QCOMPARE(after.value("fps").toInt(), before.value("fps").toInt());
  QCOMPARE(after.value("loop_in").toInt(), before.value("loop_in").toInt());
  QCOMPARE(after.value("loop_out").toInt(), before.value("loop_out").toInt());
  QCOMPARE(after.value("unsaved_changes").toBool(), false);
}

void TestMainWindow::refusesAPathOutsideTheWorkFolder()
{
  const QJsonObject answer = run(QJsonObject{{"command", "open_file"}, {"path", "../outside.dingle"}});
  QCOMPARE(answer.value("ok").toBool(), false);
  QVERIFY(!answer.value("error").toString().isEmpty());
  // nothing changed: still the untitled animation
  QCOMPARE(run(QJsonObject{{"command", "state"}}).value("file").toString(), QString());
}

void TestMainWindow::leftDragInEmptySpaceTurnsTheCamera()
{
  AnimationView* v = view();
  const float before = v->camera()->yRotation();
  // a corner far from the figure: empty space, so the PinglyMotion habit turns the camera
  drag(v, Qt::LeftButton, QPoint(20, 20), QPoint(100, 20));
  QVERIFY2(qAbs(v->camera()->yRotation() - before) > 1.0f,
           qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(v->camera()->yRotation())));
}

void TestMainWindow::rightDragMovesTheCamera()
{
  AnimationView* v = view();
  const QVector3D before = v->camera()->pivot();
  const float turn = v->camera()->yRotation();
  drag(v, Qt::RightButton, QPoint(40, 40), QPoint(100, 100));
  QVERIFY2((v->camera()->pivot() - before).length() > 0.001f, "the right drag did not move the camera");
  // moving does not turn
  QCOMPARE(v->camera()->yRotation(), turn);
}

void TestMainWindow::wheelZoomsTheCamera()
{
  AnimationView* v = view();
  const float before = v->camera()->distance();
  const QPointF at(v->width() / 2.0, v->height() / 2.0);
  QWheelEvent wheel(at, v->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                    Qt::NoScrollPhase, false);
  QApplication::sendEvent(v, &wheel);
  QVERIFY2(qAbs(v->camera()->distance() - before) > 0.001f,
           qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(v->camera()->distance())));
}

void TestMainWindow::viewKeysTurnTheCamera()
{
  AnimationView* v = view();
  auto press = [v](int key, Qt::KeyboardModifiers keys)
  {
    QKeyEvent event(QEvent::KeyPress, key, keys);
    QApplication::sendEvent(v, &event);
  };
  // number pad 3: the side view; number pad 0: back home
  press(Qt::Key_3, Qt::KeypadModifier);
  const float side = v->camera()->yRotation();
  press(Qt::Key_0, Qt::KeypadModifier);
  const float home = v->camera()->yRotation();
  QVERIFY2(qAbs(side - home) > 45.0f, qPrintable(QStringLiteral("side %1, home %2").arg(side).arg(home)));
  // the turn from a drag is undone by the home key
  drag(v, Qt::LeftButton, QPoint(20, 20), QPoint(100, 20));
  QVERIFY(qAbs(v->camera()->yRotation() - home) > 1.0f);
  press(Qt::Key_0, Qt::KeypadModifier);
  QCOMPARE(v->camera()->yRotation(), home);
}

void TestMainWindow::controlCameraMatchesTheView()
{
  // set_camera moves the camera of the real 3D view, and state reads it back
  const QJsonObject set = run(QJsonObject{{"command", "set_camera"}, {"height", 20}, {"angle", 90}});
  QVERIFY2(set.value("ok").toBool(), qPrintable(set.value("error").toString()));
  const QJsonObject camera = run(QJsonObject{{"command", "state"}}).value("camera").toObject();
  QCOMPARE(camera.value("height").toInt(), 20);
  QCOMPARE(camera.value("angle").toInt(), 90);
}

// WP-21: the live link on shows the section On your avatar in Aurora; its switch and buttons
// change which joints go to Aurora, and the Joints list marks the ones that are off
void TestMainWindow::jointsOnAndOffInAurora()
{
  // no Aurora here: an empty token folder, so the link only waits
  QTemporaryDir tokens;
  QVERIFY(tokens.isValid());
  qputenv("PINGLYMOTION_AURORA_TOKEN_DIR", tokens.path().toUtf8());
  SelectedJointPanel* panel = m_window->findChild<SelectedJointPanel*>();
  QAction* link = m_window->findChild<QAction*>(QStringLiteral("auroraLinkAction"));
  QVERIFY(panel && link);
  const int shoulder = view()->partNames().indexOf(QStringLiteral("rShldr"));
  QVERIFY(shoulder > 0);
  view()->selectPart(shoulder);
  QCOMPARE(panel->page(), SelectedJointPanel::Page::Joint);
  QVERIFY(!panel->aurora().on);
  QVERIFY(!panel->auroraSection()->isVisibleTo(panel));

  link->setChecked(true);
  QVERIFY(panel->aurora().on);
  QVERIFY(panel->auroraSection()->isVisibleTo(panel));
  QVERIFY(panel->auroraSwitch()->isChecked());
  QCOMPARE(panel->aurora().leftOut, 0);

  // the switch off: the shoulder goes, and the Joints list says so in words
  panel->auroraSwitch()->click();
  QCOMPARE(m_window->auroraJointsLeftOut(), (QSet<QString>{"rShldr"}));
  QVERIFY(!panel->auroraSwitch()->isChecked());
  QCOMPARE(panel->aurora().leftOut, 1);
  QCOMPARE(panel->auroraCaption()->text(), QStringLiteral("1 joint moves with the animation in Aurora."));
  bool marked = false;
  for (QTableWidget* table : m_window->findChildren<QTableWidget*>())
    for (int row = 0; row < table->rowCount(); row++)
      if (table->item(row, 0) && table->item(row, 0)->text().endsWith(QStringLiteral("(off in Aurora)"))) marked = true;
  QVERIFY(marked);

  // Only this limb: the shoulder and the joints below it stay, everything else goes
  panel->auroraOnlyButton()->click();
  const QSet<QString> off = m_window->auroraJointsLeftOut();
  for (const char* kept : {"rShldr", "rForeArm", "rHand"})
    QVERIFY2(!off.contains(kept), kept);
  for (const char* gone : {"lShldr", "hip", "head", "position", "rCollar"})
    QVERIFY2(off.contains(gone), gone);
  QVERIFY(!off.contains(QStringLiteral("Site")));
  QVERIFY(panel->auroraSwitch()->isChecked());
  QCOMPARE(panel->aurora().leftOut, int(off.size()));

  // All joints in Aurora: nothing left out, and the button greys with its reason
  panel->auroraAllButton()->click();
  QVERIFY(m_window->auroraJointsLeftOut().isEmpty());
  QVERIFY(!panel->auroraAllButton()->isEnabled());
  QCOMPARE(panel->auroraAllButton()->toolTip(), QStringLiteral("Every joint shows in Aurora already."));

  // the link off hides the section again; the choice is kept until the program closes
  panel->auroraSwitch()->click();
  link->setChecked(false);
  QVERIFY(!panel->auroraSection()->isVisibleTo(panel));
  QCOMPARE(m_window->auroraJointsLeftOut(), (QSet<QString>{"rShldr"}));
  qunsetenv("PINGLYMOTION_AURORA_TOKEN_DIR");
}

// WP-26: View > Body ends with the body shape items; a shape file gives the figure its
// proportions, Default body shape takes them away, and each item says why it is greyed
// living hands (src/handmotion.h): a library clip opened through the window moves its fingers, counts
// as unchanged, and Undo starts after the hands; the Hands tab's button gives a new animation moving
// fingers, and Undo takes them back in one step
void TestMainWindow::libraryClipOpensWithLivingHands()
{
  qputenv("PINGLYMOTION_LIBRARY_FOLDER", QByteArray(PINGLYMOTION_SOURCE_DIR "/library"));
  QJsonObject answer = run(QJsonObject{{"command", "load_reference"}, {"id", "m2m-greeting"}});
  qunsetenv("PINGLYMOTION_LIBRARY_FOLDER");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  QCOMPARE(answer.value("hands").toObject().value("fingers").toString(), QStringLiteral("living"));
  QCOMPARE(answer.value("hands").toObject().value("mood").toString(), QStringLiteral("open"));   // a wave
  QTest::qWait(0);   // the history starts once the code that opened the file is done
  auto fingerAt = [this](int frame)
  {
    const QJsonObject pose = run(QJsonObject{{"command", "get_pose"}, {"frame", frame}});
    return pose.value("joints").toObject().value("mHandPinky2Right");
  };
  QVERIFY(fingerAt(10).isArray());
  QVERIFY(fingerAt(10) != fingerAt(70));   // the fingers move over time
  QVERIFY(!m_window->findChild<QAction*>(QStringLiteral("editUndoAction"))->isEnabled());

  // the Hands tab's button on a new animation: fingers move, Undo takes them back
  run(QJsonObject{{"command", "new_animation"}, {"discard", true}});
  QTest::qWait(0);
  QVERIFY(fingerAt(5).isUndefined());
  HandsPanel* hands = m_window->findChild<HandsPanel*>();
  QVERIFY(hands);
  emit hands->livingHandsRequested();
  QVERIFY(fingerAt(5).isArray());
  QVERIFY(m_window->statusBar()->currentMessage().startsWith(QStringLiteral("The fingers now move over the whole animation (")));
  QAction* undo = m_window->findChild<QAction*>(QStringLiteral("editUndoAction"));
  QVERIFY(undo);
  QTRY_VERIFY(undo->isEnabled());
  undo->trigger();
  QVERIFY(fingerAt(5).isUndefined());
}

void TestMainWindow::bodyShapeFromAFile()
{
  QMenu* body = m_window->findChild<QMenu*>(QStringLiteral("viewBodyMenu"));
  QVERIFY(body);
  QStringList texts;
  for (QAction* action : body->actions()) texts << (action->isSeparator() ? QStringLiteral("-") : action->text());
  QCOMPARE(texts, (QStringList{"Ruth2", "Max", "-", "Take the body shape from Aurora", "Open a shape file...", "Default body shape",
                               "-", "No bodies kept yet", "Keep this shape as a body...", "Bodies and hover..."}));
  QAction* aurora = m_window->findChild<QAction*>(QStringLiteral("viewBodyShapeFromAuroraAction"));
  QAction* file = m_window->findChild<QAction*>(QStringLiteral("viewBodyShapeFileAction"));
  QAction* standard = m_window->findChild<QAction*>(QStringLiteral("viewBodyShapeDefaultAction"));
  QVERIFY(aurora && file && standard);
  emit body->aboutToShow();
  QVERIFY(!aurora->isEnabled());
  QCOMPARE(aurora->toolTip(), QStringLiteral("Turn on the live link to Aurora first."));
  QVERIFY(file->isEnabled());
  QCOMPARE(file->toolTip(), QStringLiteral("Reads a shape saved in a viewer with Appearance to XML."));
  QVERIFY(!standard->isEnabled());
  QCOMPARE(standard->toolTip(), QStringLiteral("The figure has the default body shape already."));
  QVERIFY(!view()->hasBodyShape());

  // the synthetic shape with longer legs (nothing from a real avatar)
  m_window->openBodyShapeFile(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/tests/data/shapes/synthetic_stand.xml"));
  QVERIFY(view()->hasBodyShape());
  QVERIFY2(m_window->statusBar()->currentMessage().startsWith(QStringLiteral("The figure now has the body shape from synthetic_stand.xml: ")),
           qPrintable(m_window->statusBar()->currentMessage()));
  QVERIFY(standard->isEnabled());
  QCOMPARE(standard->toolTip(), QStringLiteral("The figure gets the default Second Life body shape again."));
  // WP-26 part 2: the measuring commands measure that body, and it is kept for the next start
  QJsonObject answer = run(QJsonObject{{"command", "avatar_profile"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  QCOMPARE(answer["source"].toString(), QStringLiteral("shape XML: synthetic_stand.xml (View > Body)"));
  QCOMPARE(run(QJsonObject{{"command", "measure_clearance"}})["body_from"].toString(), QStringLiteral("window"));
  QVERIFY(QFile::exists(BodyShape::rememberedPath()));
  // a new start: the kept shape comes back on the figure and in the measuring
  m_window.reset();
  m_window = std::make_unique<PinglyMotionWindow>();
  m_window->resize(1280, 900);
  QVERIFY(view());
  QVERIFY(view()->hasBodyShape());
  QCOMPARE(run(QJsonObject{{"command", "avatar_profile"}})["body_from"].toString(), QStringLiteral("window"));
  m_window->restoreBodyShape();
  QVERIFY2(m_window->statusBar()->currentMessage().startsWith(QStringLiteral("The figure has the body shape from synthetic_stand.xml from last time: ")),
           qPrintable(m_window->statusBar()->currentMessage()));
  standard = m_window->findChild<QAction*>(QStringLiteral("viewBodyShapeDefaultAction"));
  QVERIFY(standard);
  emit m_window->findChild<QMenu*>(QStringLiteral("viewBodyMenu"))->aboutToShow();
  QVERIFY(standard->isEnabled());

  // a file that is not a shape changes nothing and says why
  m_window->openBodyShapeFile(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/tests/data/shapes/make_shapes.py"));
  QVERIFY(view()->hasBodyShape());
  QVERIFY(m_window->statusBar()->currentMessage().contains(QStringLiteral("this is not a shape XML")));

  standard->trigger();
  QVERIFY(!view()->hasBodyShape());
  QCOMPARE(m_window->statusBar()->currentMessage(), QStringLiteral("The figure has the default body shape again."));
  QVERIFY(!standard->isEnabled());
  // the measuring is back on the default shape, and nothing is kept for the next start
  QCOMPARE(run(QJsonObject{{"command", "avatar_profile"}})["body_from"].toString(), QStringLiteral("default"));
  QVERIFY(!QFile::exists(BodyShape::rememberedPath()));
  // the animation itself never changed
  QVERIFY(!m_window->windowTitle().startsWith(QLatin1Char('*')));
}

// the named body list: each body keeps its own shape and hover table, one click switches, and the
// list and the chosen body come back at the next start (synthetic shapes, neutral names)
void TestMainWindow::bodyListSwitchesAndComesBack()
{
  QMenu* menu = m_window->findChild<QMenu*>(QStringLiteral("viewBodyMenu"));
  QVERIFY(menu);
  QAction* none = m_window->findChild<QAction*>(QStringLiteral("viewBodyNoneAction"));
  QAction* keep = m_window->findChild<QAction*>(QStringLiteral("viewBodyKeepAction"));
  QAction* list = m_window->findChild<QAction*>(QStringLiteral("viewBodyListAction"));
  QVERIFY(none && keep && list);
  emit menu->aboutToShow();
  // nothing kept yet: the menu says what to do, and both items say why they are greyed
  QVERIFY(none->isVisible());
  QVERIFY(!none->isEnabled());
  QCOMPARE(none->toolTip(), QStringLiteral("Open a shape file, then choose Keep this shape as a body."));
  QVERIFY(!keep->isEnabled());
  QCOMPARE(keep->toolTip(), QStringLiteral("Open a shape file or take one from Aurora first."));
  QVERIFY(!list->isEnabled());
  QCOMPARE(list->toolTip(), QStringLiteral("Keep a shape as a body first."));
  QCOMPARE(m_window->keepBodyShapeAsBody(), -1);

  // two bodies from two shape files
  m_window->openBodyShapeFile(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/tests/data/shapes/synthetic_stand.xml"));
  emit menu->aboutToShow();
  QVERIFY(keep->isEnabled());
  QCOMPARE(keep->toolTip(), QStringLiteral("Adds this shape to your bodies, with its own hover table."));
  QCOMPARE(m_window->keepBodyShapeAsBody(), 0);
  QCOMPARE(m_window->statusBar()->currentMessage(), QStringLiteral("The shape on the figure is kept as the body synthetic_stand."));
  // the same shape again is the same body, not a second one
  QCOMPARE(m_window->keepBodyShapeAsBody(), 0);
  QCOMPARE(m_window->statusBar()->currentMessage(), QStringLiteral("The shape on the figure is the body synthetic_stand already."));
  m_window->openBodyShapeFile(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/tests/data/shapes/synthetic_kne.xml"));
  // a shape that is no body of the list ticks none of them
  QCOMPARE(m_window->bodies().active, QString());
  QCOMPARE(m_window->keepBodyShapeAsBody(), 1);
  QCOMPARE(m_window->bodies().bodies.size(), 2);
  QCOMPARE(m_window->bodies().active, QStringLiteral("synthetic_kne"));

  // Bodies and hover: new names and a hover table for the second body
  BodyList::List changed = m_window->bodies();
  changed.bodies[0].name = QStringLiteral("Body A");
  changed.bodies[1].name = QStringLiteral("Body B");
  changed.bodies[1].hover = {{QStringLiteral("Stand"), -1.9, false}, {QStringLiteral("Kneel"), -9.5, true}};
  changed.active = QStringLiteral("Body B");
  m_window->setBodies(changed);
  QCOMPARE(m_window->statusBar()->currentMessage(), QStringLiteral("Your bodies and their hover tables are kept."));

  // the bodies by name in View > Body, the one on the figure ticked
  emit menu->aboutToShow();
  QVERIFY(!none->isVisible());
  QStringList texts;
  for (QAction* action : menu->actions())
    if (action->isVisible()) texts << (action->isSeparator() ? QStringLiteral("-") : action->text());
  QCOMPARE(texts, (QStringList{"Ruth2", "Max", "-", "Take the body shape from Aurora", "Open a shape file...", "Default body shape",
                               "-", "Body A", "Body B", "Keep this shape as a body...", "Bodies and hover..."}));
  QAction* pickA = m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction1"));
  QAction* pickB = m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction2"));
  QVERIFY(pickA && pickB);
  QVERIFY(!pickA->isChecked());
  QVERIFY(pickB->isChecked());
  QCOMPARE(pickA->toolTip(), QStringLiteral("Puts this body's shape on the figure."));
  QVERIFY(list->isEnabled());
  QCOMPARE(list->toolTip(), QStringLiteral("Rename or remove bodies, and fill in each body's hover table."));

  // one click switches: the figure and the measuring get Body A's shape
  pickA->trigger();
  QVERIFY(view()->hasBodyShape());
  QCOMPARE(m_window->bodies().active, QStringLiteral("Body A"));
  QVERIFY2(m_window->statusBar()->currentMessage().startsWith(QStringLiteral("The figure now has the body Body A: ")),
           qPrintable(m_window->statusBar()->currentMessage()));
  QVERIFY(m_window->statusBar()->currentMessage().endsWith(QStringLiteral(" m tall. Its hover table has 0 poses.")));
  QCOMPARE(run(QJsonObject{{"command", "avatar_profile"}})["source"].toString(), QStringLiteral("shape XML: synthetic_stand.xml (View > Body)"));
  emit menu->aboutToShow();
  pickA = m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction1"));
  pickB = m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction2"));
  QVERIFY(pickA->isChecked() && !pickB->isChecked());
  QVERIFY(m_window->pickBody(QStringLiteral("body b")));
  QVERIFY(m_window->statusBar()->currentMessage().endsWith(QStringLiteral(" m tall. Its hover table has 2 poses.")));
  QCOMPARE(run(QJsonObject{{"command", "avatar_profile"}})["source"].toString(), QStringLiteral("shape XML: synthetic_kne.xml (View > Body)"));
  QVERIFY(!m_window->pickBody(QStringLiteral("Body Q")));

  // a new start: the list, the chosen body and its hover table come back
  m_window.reset();
  m_window = std::make_unique<PinglyMotionWindow>();
  m_window->resize(1280, 900);
  QVERIFY(view());
  QVERIFY(view()->hasBodyShape());
  QCOMPARE(m_window->bodies().bodies.size(), 2);
  QCOMPARE(m_window->bodies().active, QStringLiteral("Body B"));
  QCOMPARE(m_window->bodies().bodies[1].hover.size(), 2);
  QCOMPARE(m_window->bodies().bodies[1].hover[1].pose, QStringLiteral("Kneel"));
  QCOMPARE(m_window->bodies().bodies[1].hover[1].cm, -9.5);
  QVERIFY(m_window->bodies().bodies[1].hover[1].ground);
  QCOMPARE(run(QJsonObject{{"command", "avatar_profile"}})["source"].toString(), QStringLiteral("shape XML: synthetic_kne.xml (View > Body)"));
  menu = m_window->findChild<QMenu*>(QStringLiteral("viewBodyMenu"));
  emit menu->aboutToShow();
  QVERIFY(m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction2"))->isChecked());

  // Default body shape: no body is ticked, the list stays, and Keep says why it is greyed
  QAction* standard = m_window->findChild<QAction*>(QStringLiteral("viewBodyShapeDefaultAction"));
  standard->trigger();
  QVERIFY(!view()->hasBodyShape());
  QCOMPARE(m_window->bodies().active, QString());
  QCOMPARE(m_window->bodies().bodies.size(), 2);
  emit menu->aboutToShow();
  QVERIFY(!m_window->findChild<QAction*>(QStringLiteral("viewBodyPickAction2"))->isChecked());
  keep = m_window->findChild<QAction*>(QStringLiteral("viewBodyKeepAction"));
  QVERIFY(!keep->isEnabled());
  QCOMPARE(keep->toolTip(), QStringLiteral("Open a shape file or take one from Aurora first."));

  // removing every body in Bodies and hover empties the list and deletes the file
  m_window->setBodies(BodyList::List());
  QVERIFY(!QFile::exists(BodyList::path()));
  emit menu->aboutToShow();
  QVERIFY(m_window->findChild<QAction*>(QStringLiteral("viewBodyNoneAction"))->isVisible());
  // the animation itself never changed
  QVERIFY(!m_window->windowTitle().startsWith(QLatin1Char('*')));
}

int main(int argc, char** argv)
{
  // as main.cpp: the 3D view asks for an OpenGL 3.3 core context
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);
  // the window opens a file named on the command line (any argument not starting with "--"), and
  // the test runner adds its own ("-o", the result file): the application only gets the program name,
  // the test library gets everything
  static int appArgc = 1;
  QApplication app(appArgc, argv);
  TestMainWindow test;
  return QTest::qExec(&test, argc, argv);
}

// WP-29: View > Lighting... opens a dialog whose content follows when it is dragged at each edge and
// corner, at 100 and 200 percent text, with Reset and Close always in view
// audit 18 Dec 2026: unsaved work is copied once a minute; when the program stops without
// closing, the next start opens it again as unsaved (src/recovery.h)
void TestMainWindow::unsavedWorkIsKeptAndComesBack()
{
  const Recovery* recovery = m_window->recovery();
  QVERIFY(recovery && recovery->started());
  const QDir own(recovery->folder());
  // nothing unsaved: nothing is kept
  m_window->keepUnsavedWork();
  QVERIFY(!own.exists("index.json"));

  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "jump.dingle"}}).value("ok").toBool());
  const int fpsBefore = run(QJsonObject{{"command", "state"}}).value("fps").toInt();
  const int fps = fpsBefore == 15 ? 20 : 15;
  QVERIFY(run(QJsonObject{{"command", "set_fps"}, {"fps", fps}}).value("ok").toBool());
  QVERIFY(run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool());
  m_window->keepUnsavedWork();
  QVERIFY(own.exists("index.json"));
  QVERIFY(own.exists("copy-0.dingle"));
  // the original file is never touched by the copy
  QCOMPARE(run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool(), true);

  // the program stops here: what it leaves is a folder whose lock is gone. The next start
  // sees exactly that (a real stopped process: tests/recovery)
  const QString left = QFileInfo(recovery->folder()).absolutePath() + QStringLiteral("/session-test-stopped");
  QDir(left).removeRecursively();
  QVERIFY(QDir().mkpath(left));
  for (const QString& name : {QStringLiteral("index.json"), QStringLiteral("copy-0.dingle")})
    QVERIFY(QFile::copy(own.filePath(name), QDir(left).filePath(name)));
  const QList<Recovery::Session> sessions = recovery->leftBehind();
  QCOMPARE(sessions.count(), 1);
  QCOMPARE(sessions.first().entries.count(), 1);
  QCOMPARE(QFileInfo(sessions.first().entries.first().name).fileName(), QStringLiteral("jump.dingle"));

  // the next start begins with a clean window (the control commands never throw work away)
  QVERIFY(run(QJsonObject{{"command", "save_file"}, {"path", "jump_other.dingle"}}).value("ok").toBool());
  QVERIFY(run(QJsonObject{{"command", "new_animation"}}).value("ok").toBool());
  QCOMPARE(m_window->restoreLeftBehindWork(sessions.first()), 1);
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  QCOMPARE(state.value("fps").toInt(), fps);
  QCOMPARE(state.value("unsaved_changes").toBool(), true);
  QVERIFY(m_window->windowTitle().contains(QStringLiteral("[jump.dingle]")));
  // opened again: the folder left behind is gone, and the work is this program's copy now
  QVERIFY(!QFileInfo::exists(left));
  QVERIFY(recovery->leftBehind().isEmpty());
  QVERIFY(own.exists("copy-0.dingle"));

  // saved: its copy goes away
  QVERIFY(run(QJsonObject{{"command", "save_file"}, {"path", "jump_saved.dingle"}}).value("ok").toBool());
  QTRY_VERIFY(!own.exists("copy-0.dingle"));
  QVERIFY(!own.exists("index.json"));
}

// File > Save and File > Save As, through the menu and its dialogs, as a user does: Save writes
// the opened file, Save As asks for a name (".dingle" is added), asks before it overwrites a file
// and does nothing when the user says no or cancels
void TestMainWindow::fileMenuSaveAndSaveAs()
{
  QVERIFY(QFile::copy(m_work.filePath("jump.dingle"), m_work.filePath("menu.dingle")));
  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "menu.dingle"}}).value("ok").toBool());
  QAction* save = m_window->findChild<QAction*>(QStringLiteral("fileSaveAction"));
  QAction* saveAs = m_window->findChild<QAction*>(QStringLiteral("fileSaveAsAction"));
  QVERIFY(save && saveAs);
  auto fps = [this] { return run(QJsonObject{{"command", "state"}}).value("fps").toInt(); };
  auto unsaved = [this] { return run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool(); };
  const int startFps = fps();
  const int newFps = startFps == 24 ? 25 : 24;

  // Save: no dialog, the opened file is written
  QVERIFY(run(QJsonObject{{"command", "set_fps"}, {"fps", newFps}}).value("ok").toBool());
  QVERIFY(unsaved());
  save->trigger();
  QVERIFY(!unsaved());
  QVERIFY(run(QJsonObject{{"command", "new_animation"}}).value("ok").toBool());
  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "menu.dingle"}}).value("ok").toBool());
  QCOMPARE(fps(), newFps);

  // Save As, cancelled: nothing is written, the title keeps the old name
  QVERIFY(run(QJsonObject{{"command", "set_fps"}, {"fps", startFps}}).value("ok").toBool());
  whenADialogOpens<QFileDialog>([](QFileDialog* picker) { picker->reject(); });
  saveAs->trigger();
  QVERIFY(unsaved());
  QVERIFY(m_window->windowTitle().contains(QStringLiteral("[menu.dingle]")));

  // Save As with a new name without an ending: written as .dingle, the title and the list follow
  const QString asName = m_work.filePath("menu_as");
  whenADialogOpens<QFileDialog>([asName](QFileDialog* picker) {
    saveUnder(picker, asName);
  });
  saveAs->trigger();
  QVERIFY(QFile::exists(asName + ".dingle"));
  QVERIFY(!unsaved());
  QVERIFY2(m_window->windowTitle().contains(QStringLiteral("[menu_as.dingle]")), qPrintable(m_window->windowTitle()));

  // Save As over an existing file: the question comes first; "No" leaves that file as it was
  QVERIFY(run(QJsonObject{{"command", "set_fps"}, {"fps", newFps}}).value("ok").toBool());
  const QByteArray menuBefore = [&] { QFile f(m_work.filePath("menu.dingle")); f.open(QIODevice::ReadOnly); return f.readAll(); }();
  QString question;
  const QString target = m_work.filePath("menu.dingle");
  auto pickTarget = [target](QFileDialog* picker) {
    saveUnder(picker, target);
  };
  whenADialogOpens<QFileDialog>([&question, pickTarget](QFileDialog* picker) {
    pickTarget(picker);
    whenADialogOpens<QMessageBox>([&question](QMessageBox* message) {
      question = message->text();
      message->button(QMessageBox::No)->click();
    });
  });
  saveAs->trigger();
  QVERIFY2(question.contains(QStringLiteral("menu.dingle")), qPrintable(question));
  QVERIFY(unsaved());
  QCOMPARE([&] { QFile f(m_work.filePath("menu.dingle")); f.open(QIODevice::ReadOnly); return f.readAll(); }(), menuBefore);

  // ... and "Yes" overwrites it
  whenADialogOpens<QFileDialog>([pickTarget](QFileDialog* picker) {
    pickTarget(picker);
    whenADialogOpens<QMessageBox>([](QMessageBox* message) {
      message->button(QMessageBox::Yes)->click();
    });
  });
  saveAs->trigger();
  QVERIFY(!unsaved());
  QVERIFY2(m_window->windowTitle().contains(QStringLiteral("[menu.dingle]")), qPrintable(m_window->windowTitle()));
  QVERIFY(run(QJsonObject{{"command", "new_animation"}}).value("ok").toBool());
  QVERIFY(run(QJsonObject{{"command", "open_file"}, {"path", "menu.dingle"}}).value("ok").toBool());
  QCOMPARE(fps(), newFps);
}

void TestMainWindow::lightDialogFollowsEveryEdge()
{
  QAction* light = m_window->findChild<QAction*>(QStringLiteral("viewLightingAction"));
  QVERIFY(light);
  for (int percent : {100, 200})
  {
    TextSize::apply(percent);
    light->trigger();
    QDialog* dialog = m_window->findChild<QDialog*>(QStringLiteral("lightDialog"));
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->isVisible());
    const QStringList problems = UiRender::edgeDragProblems(dialog, QSize(2400, 1600), []()
    {
      for (int i = 0; i < 3; ++i)
      {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents();
      }
    });
    for (const QString& p : problems) qWarning("%d%%: %s", percent, qPrintable(p));
    QVERIFY2(problems.isEmpty(), qPrintable(QStringLiteral("%1 problems at %2%, listed above").arg(problems.size()).arg(percent)));
    dialog->resize(1, 1);
    QCoreApplication::processEvents();
    for (QAbstractButton* button : dialog->findChildren<QAbstractButton*>())
      if (qobject_cast<QPushButton*>(button))
      {
        const QRect where(button->mapTo(dialog, QPoint(0, 0)), button->size());
        QVERIFY2(button->isVisible() && dialog->rect().contains(where), qPrintable(button->text() + " is out of view"));
      }
    dialog->hide();
  }
  TextSize::apply(100);
}

// audit 18 Dec 2026, data integrity: File > New with unsaved changes asks first (askToSaveChanges).
// Cancel leaves everything as it was: the same file, still unsaved, with the change
void TestMainWindow::closingUnsavedWorkAsksAndCancelKeepsIt()
{
  const int fps = openAndChange(QStringLiteral("cancel"));
  QVERIFY(fps > 0);
  BoxAnswers answers({QMessageBox::Cancel});
  m_window->findChild<QAction*>(QStringLiteral("fileNewAction"))->trigger();
  QCOMPARE(answers.unexpected, 0);
  QCOMPARE(answers.texts.size(), 1);
  QVERIFY2(answers.texts.first().contains(QStringLiteral("jump")), qPrintable(answers.texts.first()));
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  QVERIFY(m_window->windowTitle().contains(QStringLiteral("[jump.dingle]")));
  QCOMPARE(state.value("unsaved_changes").toBool(), true);
  QCOMPARE(state.value("fps").toInt(), fps);
  QVERIFY(fpsOnDisk(m_work.filePath("cancel/jump.dingle")) != fps);
}

// "Don't Save" starts the new animation and leaves the file on disk as it was
void TestMainWindow::dontSaveThrowsOnlyTheChangesAway()
{
  const int fps = openAndChange(QStringLiteral("discard"));
  QVERIFY(fps > 0);
  BoxAnswers answers({QMessageBox::Discard});
  m_window->findChild<QAction*>(QStringLiteral("fileNewAction"))->trigger();
  QCOMPARE(answers.unexpected, 0);
  QCOMPARE(answers.texts.size(), 1);
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  QCOMPARE(state.value("file").toString(), QString());
  QCOMPARE(state.value("unsaved_changes").toBool(), false);
  QVERIFY(fpsOnDisk(m_work.filePath("discard/jump.dingle")) != fps);
}

// "Save" writes the change into the open file, then starts the new animation
void TestMainWindow::saveInTheQuestionWritesTheFile()
{
  const int fps = openAndChange(QStringLiteral("save"));
  QVERIFY(fps > 0);
  BoxAnswers answers({QMessageBox::Save});
  m_window->findChild<QAction*>(QStringLiteral("fileNewAction"))->trigger();
  QCOMPARE(answers.unexpected, 0);
  QCOMPARE(answers.texts.size(), 1);
  QCOMPARE(run(QJsonObject{{"command", "state"}}).value("file").toString(), QString());
  QCOMPARE(fpsOnDisk(m_work.filePath("save/jump.dingle")), fps);
}

// a save that fails (here: the folder of the file is gone) says so and never throws the work away:
// not from File > Save, and not from the question before File > New. Once the folder is back, Save works
void TestMainWindow::failedSaveKeepsTheWork()
{
  const int fps = openAndChange(QStringLiteral("gone"));
  QVERIFY(fps > 0);
  QVERIFY(QDir(m_work.filePath("gone")).removeRecursively());

  {
    BoxAnswers answers({QMessageBox::Ok});
    m_window->findChild<QAction*>(QStringLiteral("fileSaveAction"))->trigger();
    QCOMPARE(answers.unexpected, 0);
    QCOMPARE(answers.texts.size(), 1);   // the warning that the file could not be saved
    QVERIFY(!QFile::exists(m_work.filePath("gone/jump.dingle")));
    const QJsonObject state = run(QJsonObject{{"command", "state"}});
    QCOMPARE(state.value("unsaved_changes").toBool(), true);
    QCOMPARE(state.value("fps").toInt(), fps);
  }
  {
    // the question before File > New: Save, then the warning; the animation stays open
    BoxAnswers answers({QMessageBox::Save, QMessageBox::Ok});
    m_window->findChild<QAction*>(QStringLiteral("fileNewAction"))->trigger();
    QCOMPARE(answers.unexpected, 0);
    QCOMPARE(answers.texts.size(), 2);
    const QJsonObject state = run(QJsonObject{{"command", "state"}});
    QVERIFY(m_window->windowTitle().contains(QStringLiteral("[jump.dingle]")));
    QCOMPARE(state.value("unsaved_changes").toBool(), true);
    QCOMPARE(state.value("fps").toInt(), fps);
  }
  {
    QVERIFY(QDir().mkpath(m_work.filePath("gone")));
    BoxAnswers answers({});
    m_window->findChild<QAction*>(QStringLiteral("fileSaveAction"))->trigger();
    QCOMPARE(answers.unexpected, 0);
    QCOMPARE(answers.texts.size(), 0);
    QCOMPARE(run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool(), false);
    QCOMPARE(fpsOnDisk(m_work.filePath("gone/jump.dingle")), fps);
  }
}

int TestMainWindow::openAndChange(const QString& folder)
{
  QDir(m_work.filePath(folder)).removeRecursively();
  if (!QDir().mkpath(m_work.filePath(folder))) return -1;
  if (!QFile::copy(m_work.filePath("jump.dingle"), m_work.filePath(folder + "/jump.dingle"))) return -1;
  // each test its own work folder, so the file is a plain name in it as the control commands want
  const QJsonObject opened = m_window->controlForTests(QJsonObject{{"command", "open_file"}, {"path", "jump.dingle"}}, m_work.filePath(folder));
  if (!opened.value("ok").toBool()) qWarning("%s", qPrintable(opened.value("error").toString()));
  const int fps = fpsOnDisk(m_work.filePath(folder + "/jump.dingle")) == 15 ? 20 : 15;
  run(QJsonObject{{"command", "set_fps"}, {"fps", fps}});
  const QJsonObject state = run(QJsonObject{{"command", "state"}});
  if (!state.value("unsaved_changes").toBool() || state.value("fps").toInt() != fps) return -1;
  return fps;
}

// the frame rate stored in a saved file
int TestMainWindow::fpsOnDisk(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return -1;
  const Dingle::Result read = Dingle::parse(file.readAll());
  if (!read.ok() || read.animation->frameTime <= 0) return -1;
  return qRound(1.0 / read.animation->frameTime);
}

#include "tst_mainwindow.moc"
