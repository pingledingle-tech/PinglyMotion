/*
 * PinglyMotion - test of the mouse in the real 3D view
 *
 * Clicking a bone picks its joint, and dragging the forearm pulls the arm: the window sets keys and the pose
 * changes. Picking reads the drawn OpenGL picture, so this test needs a display with OpenGL (on
 * Linux xvfb-run with Mesa, as the CI's GUI runs do). Without one it says so and skips.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QOpenGLContext>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "animationview.h"
#include "bvhnode.h"
#include "camera.h"
#include "pinglymotionwindow.h"
#include "recovery.h"
#include "usersettings.h"

class TestViewMouse : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void cleanup();

    void clickOnAJointPicksIt();
    void clickInEmptySpacePicksNothing();
    void dragOnAForearmPullsTheArm();

  private:
    QJsonObject run(const QJsonObject& request) { return m_window->controlForTests(request, m_work.path()); }
    AnimationView* view() const { return m_window->findChild<AnimationView*>(); }
    // where the joint is drawn now, in the view's pixels
    QPoint jointOnScreen(const QString& joint);
    // the middle of the bone from a joint to the next one: a joint's own point is shared with
    // the small Bento bones that start there, the middle of the bone is only that joint's
    QPoint boneOnScreen(const QString& joint, const QString& next);
    QVector3D turnOf(const QString& joint);

    QTemporaryDir m_work;
    std::unique_ptr<PinglyMotionWindow> m_window;
};

void TestViewMouse::initTestCase()
{
  if (QGuiApplication::platformName() == QLatin1String("offscreen"))
    QSKIP("Needs a display with OpenGL: run it with xvfb-run (the CI sanitizer job runs ctest that way).");
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_work.isValid());
  UserSettings::readSettings();
  QDir(Recovery::defaultRoot()).removeRecursively();
}

void TestViewMouse::init()
{
  m_window = std::make_unique<PinglyMotionWindow>();
  m_window->resize(1280, 900);
  m_window->show();
  QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
  QVERIFY(view());
  view()->setCameraHabit(CameraHabit::PinglyMotion);
  QVERIFY(run(QJsonObject{{"command", "set_frame"}, {"frame", 2}}).value("ok").toBool());
  // the new animation the window starts with, the figure standing with its arms down; frame 2:
  // frame 1 is the start pose, which the program keeps from being bent by default
  // the view draws at least once, so its picture and the picking pass are ready
  QTRY_VERIFY_WITH_TIMEOUT(view()->isValid(), 10000);
  QTest::qWait(300);
}

void TestViewMouse::cleanup()
{
  // a test that changed the animation saves it in its own folder, so closing the window asks nothing
  const QString file = m_work.filePath(QString::fromLatin1(QTest::currentTestFunction()) + QStringLiteral(".dingle"));
  QVERIFY(run(QJsonObject{{"command", "save_file"}, {"path", file}}).value("ok").toBool());
  m_window.reset();
  // the window's destructor ends the program (qApp->exit, as File > Exit); one run of the
  // application's loop clears that, so the next test's dialogs and waits still work
  QTimer::singleShot(0, qApp, []() { QCoreApplication::exit(0); });
  QCoreApplication::exec();
}

QPoint TestViewMouse::jointOnScreen(const QString& joint)
{
  QVector3D world;
  if (!view()->drawnJointPosition(joint, &world)) return QPoint(-1, -1);
  return view()->toScreen(world).toPoint();
}

QPoint TestViewMouse::boneOnScreen(const QString& joint, const QString& next)
{
  return (jointOnScreen(joint) + jointOnScreen(next)) / 2;
}

QVector3D TestViewMouse::turnOf(const QString& joint)
{
  const QJsonObject pose = run(QJsonObject{{"command", "get_pose"}, {"all", true}});
  const QJsonArray r = pose.value("joints").toObject().value(joint).toArray();
  return QVector3D(float(r.at(0).toDouble()), float(r.at(1).toDouble()), float(r.at(2).toDouble()));
}

void TestViewMouse::clickOnAJointPicksIt()
{
  const QList<QPair<QString, QString>> bones{{"lForeArm", "lHand"}, {"rShin", "rFoot"}, {"lThigh", "lShin"}, {"rShldr", "rForeArm"}};
  for (const auto& [joint, next] : bones)
  {
    const QPoint at = boneOnScreen(joint, next);
    QVERIFY2(view()->rect().contains(at), qPrintable(joint));
    QTest::mouseClick(view(), Qt::LeftButton, Qt::NoModifier, at);
    QTRY_VERIFY2_WITH_TIMEOUT(view()->getSelectedPart() && view()->getSelectedPart()->name() == joint, qPrintable(
      joint + " -> " + (view()->getSelectedPart() ? view()->getSelectedPart()->name() : QStringLiteral("nothing"))), 3000);
  }
}

void TestViewMouse::clickInEmptySpacePicksNothing()
{
  QTest::mouseClick(view(), Qt::LeftButton, Qt::NoModifier, boneOnScreen("lForeArm", "lHand"));
  QTRY_VERIFY_WITH_TIMEOUT(view()->getSelectedPartIndex() != 0, 3000);
  // a corner far from the figure
  QTest::mouseClick(view(), Qt::LeftButton, Qt::NoModifier, QPoint(10, 10));
  QTRY_COMPARE_WITH_TIMEOUT(view()->getSelectedPartIndex(), 0u, 3000);
  QCOMPARE(run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool(), false);
}

void TestViewMouse::dragOnAForearmPullsTheArm()
{
  const QVector3D elbowBefore = turnOf("lForeArm");
  const QVector3D shoulderBefore = turnOf("lShldr");
  const QPoint from = boneOnScreen("lForeArm", "lHand");
  QVERIFY(view()->rect().contains(from));
  const QPoint to = from + QPoint(0, -80);
  QTest::mousePress(view(), Qt::LeftButton, Qt::NoModifier, from);
  for (int i = 1; i <= 10; i++)
    QTest::mouseMove(view(), from + (to - from) * i / 10, 20);
  QTest::mouseRelease(view(), Qt::LeftButton, Qt::NoModifier, to, 20);

  QTRY_VERIFY2_WITH_TIMEOUT(run(QJsonObject{{"command", "state"}}).value("unsaved_changes").toBool(), qPrintable(
    QStringLiteral("picked ") + (view()->getSelectedPart() ? view()->getSelectedPart()->name() : QStringLiteral("nothing"))), 3000);
  const float moved = (turnOf("lForeArm") - elbowBefore).length() + (turnOf("lShldr") - shoulderBefore).length();
  QVERIFY2(moved > 2.0f, qPrintable(QString::number(moved)));
  // the forearm went up on the screen, after the pointer
  const int now = boneOnScreen("lForeArm", "lHand").y();
  QVERIFY2(now < from.y() - 20, qPrintable(QStringLiteral("%1 -> %2").arg(from.y()).arg(now)));
}

int main(int argc, char** argv)
{
  // no display: Qt could not even start its window system, so the test runs offscreen and skips
  if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY") && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM"))
    qputenv("QT_QPA_PLATFORM", "offscreen");
  // the window reads its command line for a file to open: give it only the program name, so a
  // test name passed to QTest is not taken for an animation file
  int appArgc = 1;
  QApplication app(appArgc, argv);
  TestViewMouse test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_viewmouse.moc"
