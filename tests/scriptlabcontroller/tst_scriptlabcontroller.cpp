/*
 * PinglyMotion - test of the Script Lab controller (job R5, src/scriptlabcontroller.*)
 *
 * The Script Lab's wiring to the window, moved out of the window's constructor:
 * the panel and its dock, the control API's state, session and watch, the effects
 * preview and overrides, an example's props in a real scene through the window's
 * hooks, prop tints, Help > Script Lab steps and Reset layout.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QtTest>

#include <QAction>
#include <QDockWidget>
#include <QImage>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "controlapi.h"
#include "mesh.h"
#include "propmanager.h"
#include "scene.h"
#include "scriptlabcontroller.h"
#include "scriptlab/labbeginner.h"
#include "scriptlab/scriptlabpanel.h"
#include "theme.h"
#include "usersettings.h"

namespace
{
  // the control API only needs a host to exist here; no command is run
  class NoHost : public ControlHost
  {
    public:
      Animation* animation() override { return nullptr; }
      void goToFrame(int) override {}
      void refresh() override {}
      void selectJoint(const QString&) override {}
      QImage screenshot(int, int) override { return QImage(); }
      ControlResult newAnimation() override { return {"Not in this test."}; }
      ControlResult openFile(const QString&) override { return {"Not in this test."}; }
      ControlResult openFileData(const QString&, const QByteArray&) override { return {"Not in this test."}; }
      ControlResult saveFile(const QString&) override { return {"Not in this test."}; }
      void setPlaying(bool) override {}
      bool playing() override { return false; }
      QString fileName() override { return QString(); }
      bool unsavedChanges() override { return false; }
      bool male() override { return false; }
      void setMale(bool) override {}
      void setCamera(float, float, float) override {}
      void resetCamera() override {}
      QVector3D camera() override { return QVector3D(); }
  };
}

class TestScriptLabController : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void makesPanelAndDock();
    void connectControl();
    void sceneHooks();
    void tints();
    void meshPropFromPrim();
  void riggedPrimMeshIsWorn();
    void stepsAction();
    void resetLayout();

  private:
    QTemporaryDir m_settingsDir;
};

void TestScriptLabController::initTestCase()
{
  Theme::apply(true);
  QVERIFY(m_settingsDir.isValid());
  QStandardPaths::setTestModeEnabled(true);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void TestScriptLabController::init()
{
  UserSettings::setTipsOn(true);
  UserSettings::setScriptLabTipsClosed(QString());
  UserSettings::setScriptLabParts(QString());
}

// the panel sits in its own dock in the window, on the right, hidden until View > Script Lab
void TestScriptLabController::makesPanelAndDock()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  QVERIFY(lab.panel());
  QVERIFY(lab.dock());
  QCOMPARE(lab.dock()->widget() != nullptr, true);
  QVERIFY(lab.dock()->isAncestorOf(lab.panel()));
  QCOMPARE(lab.dock()->parent(), &window);
  QCOMPARE(window.dockWidgetArea(lab.dock()), Qt::RightDockWidgetArea);
  QVERIFY(lab.dock()->isHidden());
  // nothing is made for the 3D view before the control API is there
  QVERIFY(!lab.effects());
  QVERIFY(!lab.cameraOverride());
  QVERIFY(lab.chainLines().isEmpty());
}

// the panel shows the same RLV state, LSL session and folder watch as the control commands; the
// effects preview and the overrides belong to the window, as before job R5, and are given to the panel
// when the 3D view is connected
void TestScriptLabController::connectControl()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  NoHost host;
  ControlApi api(&host);
  lab.connectControl(&api);
  QCOMPARE(lab.panel()->state(), &api.rlv());
  QCOMPARE(lab.panel()->watcher(), &api.lab());
  QVERIFY(lab.effects());
  QVERIFY(lab.cameraOverride());
  QVERIFY(lab.environmentOverride());
  QVERIFY(lab.viewModesOverride());
  QCOMPARE(lab.effects()->parent(), &window);
  QCOMPARE(lab.cameraOverride()->parent(), &window);
  QCOMPARE(lab.environmentOverride()->parent(), &window);
  QCOMPARE(lab.viewModesOverride()->parent(), &window);
  // given to the 3D view and the panel only in connectView (the 3D view's part)
  QVERIFY(!lab.panel()->effects());
  QVERIFY(!lab.panel()->cameraOverride());
}

// the example's steps put its props in the real scene through the controller, show the Props tab
// and tick the steps; a second press adds nothing twice
void TestScriptLabController::sceneHooks()
{
  QTemporaryDir root;
  QMainWindow window;
  ScriptLabController lab(&window);
  lab.panel()->setExampleObjectsFolder(QStringLiteral(PINGLYMOTION_EXAMPLES_DIR "/objects"));
  lab.panel()->setScriptsRoot(root.path());
  Scene scene(50);
  int propsTab = 0, redraws = 0;
  QStringList listed;
  ScriptLabController::WindowHooks hooks;
  hooks.jointNames = []() { return QStringList({"(none)", "hip", "lHand"}); };
  hooks.propAdded = [&](const Prop* prop) { listed << prop->name(); };
  hooks.showPropsTab = [&]() { ++propsTab; };
  hooks.redraw = [&]() { ++redraws; };
  const QSharedPointer<Mesh> mesh(new Mesh(QString(), Mesh::Shape::SPHERE));
  lab.connectScene(&scene, ScriptLabController::Meshes{mesh, mesh, mesh, mesh}, hooks);

  lab.panel()->showSteps();
  LabStepCard* card = lab.panel()->stepCard();
  QCOMPARE(card->countLabel()->text(), QString("0 of 5 done"));
  QTest::mouseClick(card->stepButtons().at(0), Qt::LeftButton);   // Show Props
  QCOMPARE(propsTab, 1);
  QTest::mouseClick(card->stepButtons().at(1), Qt::LeftButton);   // Add the props
  Prop* box = scene.getPropByName("Box 0");
  QVERIFY(box);
  QCOMPARE(box->propType(), Prop::Box);
  QCOMPARE(box->position(), QVector3D(10, 40, 10));
  QCOMPARE(listed, QStringList({"Box 0"}));
  QVERIFY(redraws >= 1);
  QCOMPARE(card->countLabel()->text(), QString("2 of 5 done"));   // hasProp sees it in the scene
  QTest::mouseClick(card->stepButtons().at(1), Qt::LeftButton);
  QCOMPARE(scene.propManager()->count(), 1);
  QCOMPARE(listed, QStringList({"Box 0"}));
}

// a prop that has no prim tint any more shows its own colour again, and the 3D view draws again
void TestScriptLabController::tints()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  Scene scene(50);
  int redraws = 0;
  ScriptLabController::WindowHooks hooks;
  hooks.redraw = [&]() { ++redraws; };
  const QSharedPointer<Mesh> mesh(new Mesh(QString(), Mesh::Shape::SPHERE));
  lab.connectScene(&scene, ScriptLabController::Meshes{mesh, mesh, mesh, mesh}, hooks);
  scene.addProp(Prop::Box, mesh, 0, 0, 0, 0, 10, 10, 10, 0, 0, 0, "Box 0");
  Prop* box = scene.getPropByName("Box 0");
  QVERIFY(box);
  box->setTint(Qt::red, 0.5f);
  QVERIFY(box->hasTint());
  emit lab.panel()->propTintsChanged();
  QVERIFY(!box->hasTint());
  QCOMPARE(redraws, 1);
}

// WP-10 B1: a prim's mesh file becomes a mesh prop at the mesh's own size; a file that cannot be read
// still gives a mesh prop (drawn as a box) that keeps its file
void TestScriptLabController::meshPropFromPrim()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  Scene scene(50);
  const QSharedPointer<Mesh> box(new Mesh(QString(), Mesh::Shape::SPHERE));
  const QSharedPointer<Mesh> stool(new Mesh(QString(), Mesh::Shape::CONE));
  ScriptLabController::Meshes meshes{box, box, box, box, {}};
  QStringList asked;
  meshes.meshFile = [&](const QString& file, QVector3D& size)
  {
    asked << file;
    if (!file.endsWith("stool.glb")) return QSharedPointer<Mesh>();
    size = QVector3D(0.4f, 0.45f, 0.4f);
    return stool;
  };
  lab.connectScene(&scene, meshes, ScriptLabController::WindowHooks());
  LabExample::Prop seat;
  seat.name = "Seat";
  seat.shape = "mesh";
  seat.meshFile = "/objects/Seat/stool.glb";
  seat.position = QVector3D(1, 2, 3);
  QVERIFY(lab.addExampleProp(seat));
  Prop* prop = scene.getPropByName("Seat");
  QVERIFY(prop);
  QCOMPARE(prop->propType(), Prop::MeshShape);
  QCOMPARE(prop->meshFile(), seat.meshFile);
  QCOMPARE(prop->position(), QVector3D(1, 2, 3));
  QVERIFY(qAbs(prop->scale().x() - 0.4f * 39.37f) < 1e-3f);
  QVERIFY(qAbs(prop->scale().y() - 0.45f * 39.37f) < 1e-3f);
  // a size from the example stays as it is
  LabExample::Prop broken = seat;
  broken.name = "Broken";
  broken.meshFile = "/objects/Broken/broken.obj";
  broken.scale = QVector3D(5, 6, 7);
  QVERIFY(lab.addExampleProp(broken));
  Prop* other = scene.getPropByName("Broken");
  QVERIFY(other);
  QCOMPARE(other->propType(), Prop::MeshShape);
  QCOMPARE(other->meshFile(), broken.meshFile);
  QCOMPARE(other->scale(), QVector3D(5, 6, 7));
  QCOMPARE(asked, QStringList({seat.meshFile, broken.meshFile}));
  // no meshBends hook: nothing is worn
  QVERIFY(!prop->worn());
}

// WP-10 A2: a prim's mesh that is bound to the skeleton is worn by the figure; another mesh is not
void TestScriptLabController::riggedPrimMeshIsWorn()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  Scene scene(50);
  const QSharedPointer<Mesh> box(new Mesh(QString(), Mesh::Shape::SPHERE));
  ScriptLabController::Meshes meshes{box, box, box, box, {}, {}};
  meshes.meshFile = [&](const QString&, QVector3D& size) { size = QVector3D(0.3f, 0.3f, 0.3f); return box; };
  meshes.meshBends = [](const QString& file) { return file.endsWith("sleeve.glb"); };
  lab.connectScene(&scene, meshes, ScriptLabController::WindowHooks());
  LabExample::Prop sleeve;
  sleeve.name = "Sleeve";
  sleeve.shape = "mesh";
  sleeve.meshFile = "/objects/Shirt/sleeve.glb";
  QVERIFY(lab.addExampleProp(sleeve));
  LabExample::Prop stool = sleeve;
  stool.name = "Stool";
  stool.meshFile = "/objects/Shirt/stool.glb";
  QVERIFY(lab.addExampleProp(stool));
  QVERIFY(scene.getPropByName("Sleeve")->worn());
  QVERIFY(!scene.getPropByName("Stool")->worn());
}

// Help > Script Lab steps opens the panel with the steps
void TestScriptLabController::stepsAction()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  window.resize(1200, 800);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  QAction* steps = lab.makeStepsAction(&window);
  QVERIFY(steps);
  QCOMPARE(steps->parent(), &window);
  QVERIFY(lab.dock()->isHidden());
  steps->trigger();
  QVERIFY(!lab.dock()->isHidden());
  QVERIFY(lab.panel()->stepsShown());
}

// View > Reset layout: the Script Lab back on the right, docked and closed
void TestScriptLabController::resetLayout()
{
  QMainWindow window;
  ScriptLabController lab(&window);
  window.resize(1200, 800);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  window.addDockWidget(Qt::LeftDockWidgetArea, lab.dock());
  lab.dock()->show();
  lab.dock()->setFloating(true);
  lab.resetLayout();
  QVERIFY(!lab.dock()->isFloating());
  QCOMPARE(window.dockWidgetArea(lab.dock()), Qt::RightDockWidgetArea);
  QVERIFY(lab.dock()->isHidden());
}

QTEST_MAIN(TestScriptLabController)
#include "tst_scriptlabcontroller.moc"
