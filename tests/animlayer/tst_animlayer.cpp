/*
 * Tests of layered animations, a small motion on top of a dance (WP-11)
 *
 * src/animlayer.* (texts, which joints move, which dance frame plays), a real
 * animation from the program's start pose, and the wiring of the 3D view, the
 * File menu and the export, read from their source as tests/twofigures does.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QtTest>

#include <memory>

#include "animation.h"
#include "animlayer.h"
#include "bvh.h"
#include "bvhnode.h"
#include "../windowsource.h"

namespace
{
  QString source(const QString& file)
  {
    // the view's code is spread over several files (tests/windowsource.h)
    if (file == QLatin1String("src/animationview.cpp")) return ViewSource::read(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/animationview.cpp"));
    QFile f(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/") + file);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return QString();
    return QString::fromUtf8(f.readAll());
  }

  // the text of one function, from its first line to the next function of the class
  QString body(const QString& text, const QString& start)
  {
    const int begin = text.indexOf(start);
    if (begin < 0) return QString();
    const int end = text.indexOf(QStringLiteral("\n}\n"), begin);
    return text.mid(begin, end < 0 ? -1 : end - begin);
  }

  BVHNode* findNode(BVHNode* node, const QString& name)
  {
    if (!node) return nullptr;
    if (node->name() == name) return node;
    for (int i = 0; i < node->numChildren(); i++)
      if (BVHNode* found = findNode(node->child(i), name)) return found;
    return nullptr;
  }
}

class TestAnimLayer : public QObject
{
  Q_OBJECT

  private slots:
    void textsAreExact();
    void aJointMovesWhenAKeyLeavesFrameOne();
    void theHipPositionIsItsOwnTrack();
    void movingJointsInSkeletonOrder();
    void danceFramePlaysAlong();
    void statusAndExportLines();
    void aNewAnimationMovesNothingUntilAKey();
    void theViewTakesTheDanceForStillJoints();
    void theWindowWiresTheMenuAndTheExport();
    void theControlCommandIsListed();
};

void TestAnimLayer::textsAreExact()
{
  using namespace AnimLayer;
  QCOMPARE(tr(previewItem), QString("Preview on top of a dance..."));
  QCOMPARE(tr(previewTip), QString("Plays your animation on top of another one, as in Second Life. "
                                   "The joints you move come from it, the rest from the dance."));
  QCOMPARE(tr(stopItem), QString("Stop the dance preview"));
  QCOMPARE(tr(stopTip), QString("Shows your animation alone again."));
  QCOMPARE(tr(noDance), QString("No dance is playing under your animation. Use Preview on top of a dance first."));
  QCOMPARE(tr(dialogTitle), QString("Choose the dance to play under your animation"));
  QCOMPARE(tr(fileTypes), QString("Animations (*.dingle *.bvh *.avm *.anim)"));
  QCOMPARE(tr(off), QString("The dance preview is off. Your animation plays alone."));
  QCOMPARE(tr(notRead), QString("The dance could not be read.\n%1\nPick another file, then try again."));
  QCOMPARE(tr(exportBox), QString("Only the joints this animation moves (a layer)"));
  QCOMPARE(layerPriority, 5);
  // the menu item names its dialog with "...", the one without a dialog does not (MenuSpec)
  QVERIFY(tr(previewItem).endsWith(QStringLiteral("...")));
  QVERIFY(!tr(stopItem).endsWith(QStringLiteral("...")));
}

void TestAnimLayer::aJointMovesWhenAKeyLeavesFrameOne()
{
  BVHNode joint(QStringLiteral("chest"));
  QVERIFY(!AnimLayer::moves(nullptr));
  QVERIFY(!AnimLayer::moves(&joint));                                 // no keys at all
  joint.addKeyframe(0, QVector3D(), QVector3D(5, 0, 0));
  QVERIFY(!AnimLayer::moves(&joint));                                 // only the reference
  joint.addKeyframe(4, QVector3D(), QVector3D(5.04f, 0, -0.04f));
  QVERIFY(!AnimLayer::moves(&joint));                                 // inside the tolerance
  joint.addKeyframe(8, QVector3D(), QVector3D(5, 0, 12));
  QVERIFY(AnimLayer::moves(&joint));
  QVERIFY(!AnimLayer::moves(&joint, true));                           // its position stays

  BVHNode end(QStringLiteral("Site"));
  end.type = BVH_END;
  end.addKeyframe(0, QVector3D(), QVector3D());
  end.addKeyframe(3, QVector3D(), QVector3D(40, 0, 0));
  QVERIFY(!AnimLayer::moves(&end));
}

void TestAnimLayer::theHipPositionIsItsOwnTrack()
{
  BVHNode position(QStringLiteral("position"));
  position.type = BVH_POS;
  position.addKeyframe(0, QVector3D(0, 43.5f, 0), QVector3D());
  position.addKeyframe(5, QVector3D(0, 43.5f, 0.04f), QVector3D());
  QVERIFY(!AnimLayer::moves(&position, true));
  position.addKeyframe(9, QVector3D(0, 41.0f, 0), QVector3D());
  QVERIFY(AnimLayer::moves(&position, true));
}

void TestAnimLayer::movingJointsInSkeletonOrder()
{
  std::unique_ptr<BVHNode> hip(new BVHNode(QStringLiteral("hip")));
  hip->type = BVH_ROOT;
  BVHNode* abdomen = new BVHNode(QStringLiteral("abdomen"));
  BVHNode* chest = new BVHNode(QStringLiteral("chest"));
  BVHNode* thigh = new BVHNode(QStringLiteral("lThigh"));
  BVHNode* site = new BVHNode(QStringLiteral("Site"));
  site->type = BVH_END;
  hip->addChild(abdomen);
  abdomen->addChild(chest);
  hip->addChild(thigh);
  thigh->addChild(site);
  for (BVHNode* node : {hip.get(), abdomen, chest, thigh, site}) node->addKeyframe(0, QVector3D(), QVector3D());
  QVERIFY(AnimLayer::movingJoints(hip.get()).isEmpty());
  QVERIFY(AnimLayer::movingJoints(nullptr).isEmpty());
  thigh->addKeyframe(6, QVector3D(), QVector3D(0, 20, 0));
  hip->addKeyframe(6, QVector3D(), QVector3D(0, 0, 8));
  site->addKeyframe(6, QVector3D(), QVector3D(0, 0, 8));
  chest->addKeyframe(2, QVector3D(), QVector3D(3, 0, 0));
  QCOMPARE(AnimLayer::movingJoints(hip.get()), (QStringList{"hip", "chest", "lThigh"}));
  delete site;
  delete thigh;
  delete chest;
  delete abdomen;
}

void TestAnimLayer::danceFramePlaysAlong()
{
  using AnimLayer::danceFrame;
  // frame 0 is the reference of both
  QCOMPARE(danceFrame(0, 1.0 / 30, 100, 1.0 / 30), 0);
  // the same speed: frame for frame
  QCOMPARE(danceFrame(1, 1.0 / 30, 100, 1.0 / 30), 1);
  QCOMPARE(danceFrame(50, 1.0 / 30, 100, 1.0 / 30), 50);
  // the dance at half the frames a second: half the frame number, rounded
  QCOMPARE(danceFrame(21, 1.0 / 30, 100, 1.0 / 15), 11);
  // a shorter dance plays again from its first played frame (frames 1..9 here)
  QCOMPARE(danceFrame(9, 0.1, 10, 0.1), 9);
  QCOMPARE(danceFrame(10, 0.1, 10, 0.1), 1);
  QCOMPARE(danceFrame(12, 0.1, 10, 0.1), 3);
  // a dance with only its reference, or one played frame, and broken times
  QCOMPARE(danceFrame(7, 0.1, 1, 0.1), 0);
  QCOMPARE(danceFrame(7, 0.1, 2, 0.1), 1);
  QCOMPARE(danceFrame(7, 0.0, 50, 0.1), 1);
  QCOMPARE(danceFrame(7, 0.1, 50, 0.0), 1);
}

void TestAnimLayer::statusAndExportLines()
{
  QCOMPARE(AnimLayer::statusText(QStringLiteral("salsa.bvh"), {QStringLiteral("hip"), QStringLiteral("abdomen")}),
           QString("Playing on top of salsa.bvh. Your animation moves: hip, abdomen. The dance moves the rest."));
  QCOMPARE(AnimLayer::statusText(QStringLiteral("salsa.bvh"), {}),
           QString("Playing on top of salsa.bvh. Your animation moves no joint yet, so you see only the dance. "
                   "Set keys on the joints you want to change."));
  QCOMPARE(AnimLayer::exportJointsText({QStringLiteral("mHead")}), QString("Writes 1 joint: mHead."));
  QCOMPARE(AnimLayer::exportJointsText({QStringLiteral("mPelvis"), QStringLiteral("mTorso")}),
           QString("Writes 2 joints: mPelvis, mTorso."));
  QCOMPARE(AnimLayer::exportJointsText({}), QString("This animation moves no joint yet, so there is nothing to write."));
  QCOMPARE(AnimLayer::exportNoteText({QStringLiteral("mHead")}, 5),
           QString("Writes 1 joint: mHead.\nPriority 5 beats most dances, which use 3 or 4."));
  QCOMPARE(AnimLayer::exportNoteText({QStringLiteral("mHead")}, 4),
           QString("Writes 1 joint: mHead.\nPriority 4 may lose to the dance. Most dances use 3 or 4. Choose 5 or 6."));
  QCOMPARE(AnimLayer::exportNoteText({}, 6), QString("This animation moves no joint yet, so there is nothing to write."));
}

// the program's start pose (data/TPose.dingle) moves nothing; a key on one joint makes it the layer
void TestAnimLayer::aNewAnimationMovesNothingUntilAKey()
{
  BVH bvh;
  Animation anim(&bvh);
  anim.setNumberOfFrames(10);
  QVERIFY(anim.loadProblems().isEmpty());
  QVERIFY(AnimLayer::movingJoints(anim.getMotion()).isEmpty());
  QVERIFY(!AnimLayer::moves(anim.getNode(0), true));

  BVHNode* chest = findNode(anim.getMotion(), QStringLiteral("chest"));
  QVERIFY(chest);
  const FrameData start = chest->frameData(0);
  chest->addKeyframe(4, start.position(), start.rotation() + QVector3D(0, 15, 0));
  QCOMPARE(AnimLayer::movingJoints(anim.getMotion()), QStringList{QStringLiteral("chest")});

  BVHNode* position = anim.getNode(0);
  const FrameData hip = position->frameData(0);
  position->addKeyframe(4, hip.position() + QVector3D(2, 0, 0), hip.rotation());
  QVERIFY(AnimLayer::moves(position, true));
}

void TestAnimLayer::theViewTakesTheDanceForStillJoints()
{
  const QString view = source(QStringLiteral("src/animationview.cpp"));
  QVERIFY(!view.isEmpty());
  // drawFigure decides once per figure, with the joints the layer moves
  const QString draw = body(view, QStringLiteral("void AnimationView::drawFigure("));
  QVERIFY(draw.contains(QStringLiteral("m_drawDance=m_dance && anim==m_layerAnim && index!=EffectFigureIndex;")));
  QVERIFY(draw.contains(QStringLiteral("AnimLayer::danceFrame(anim->getFrame(),anim->frameTime(),m_dance->getNumberOfFrames(),m_dance->frameTime())")));
  QVERIFY(draw.contains(QStringLiteral("if(AnimLayer::moves(node)) m_layerMoved.insert(node);")));
  QVERIFY(draw.contains(QStringLiteral("if(m_drawDance && !AnimLayer::moves(anim->getNode(0),true) && m_dance->getNode(0))")));
  // drawPart: a joint the layer does not move turns as the dance's joint of that name, except
  // while a pull shows its turns
  const QString part = body(view, QStringLiteral("void AnimationView::drawPart("));
  QVERIFY(part.contains(QStringLiteral("if(m_drawDance && previewed==m_pullPreview.constEnd() && !m_layerMoved.contains(motion))")));
  QVERIFY(part.contains(QStringLiteral("rotation=danceJoint->frameData(m_danceFrame).rotation();")));
  // the body (MODE_COLLECT) and the parts are drawn by the same drawPart, so the skin follows
  QVERIFY(draw.indexOf(QStringLiteral("m_drawDance=")) < draw.indexOf(QStringLiteral("MODE_COLLECT")));
  const QString set = body(view, QStringLiteral("void AnimationView::setDanceBase("));
  QVERIFY(set.contains(QStringLiteral("m_layerAnim=dance ? layer : nullptr;")));
  QVERIFY(set.contains(QStringLiteral("m_danceNodes.insert(node->name(),node);")));
}

void TestAnimLayer::theWindowWiresTheMenuAndTheExport()
{
  const QString layer = source(QStringLiteral("src/pinglymotionwindowlayer.cpp"));
  QVERIFY(!layer.isEmpty());
  const QString setup = body(layer, QStringLiteral("void PinglyMotionWindow::setupDancePreview()"));
  QVERIFY(setup.contains(QStringLiteral("setObjectName(QStringLiteral(\"fileDancePreviewAction\"))")));
  QVERIFY(setup.contains(QStringLiteral("setObjectName(QStringLiteral(\"fileDanceStopAction\"))")));
  // under Export, above Add a second figure..., in this order (tests/smoke_close.py counts the
  // File menu's items from the bottom, so nothing new goes below Add a second figure)
  QVERIFY(setup.contains(QStringLiteral("QAction* before=ui->fileAddAction;")));
  QVERIFY(setup.indexOf(QStringLiteral("insertAction(before,m_dancePreviewAction)")) <
          setup.indexOf(QStringLiteral("insertAction(before,m_danceStopAction)")));
  QVERIFY(setup.contains(QStringLiteral("connect(ui->menuFile,&QMenu::aboutToShow,this,&PinglyMotionWindow::updateDanceActions);")));
  // greyed with a reason (charter P6): no animation open, no dance playing
  const QString update = body(layer, QStringLiteral("void PinglyMotionWindow::updateDanceActions()"));
  QVERIFY(update.contains(QStringLiteral("MenuSpec::openFirst")));
  QVERIFY(update.contains(QStringLiteral("AnimLayer::noDance")));
  QVERIFY(update.contains(QStringLiteral("m_danceStopAction->setToolTip(stopTip);")));
  // the dance goes when its animation goes, and the view never keeps a pointer to a deleted one
  const QString start = body(layer, QStringLiteral("QString PinglyMotionWindow::startDancePreview("));
  QVERIFY(start.contains(QStringLiteral("connect(layer,&QObject::destroyed,this,[this]() { stopDancePreview(false); });")));
  QVERIFY(start.contains(QStringLiteral("AnimImportConvert::fromBytes(bytes,*skeleton.animation)")));
  QVERIFY(start.indexOf(QStringLiteral("stopDancePreview(false);")) < start.indexOf(QStringLiteral("ui->animationView->setDanceBase(layer,m_dance);")));
  const QString stop = body(layer, QStringLiteral("void PinglyMotionWindow::stopDancePreview("));
  QVERIFY(stop.indexOf(QStringLiteral("setDanceBase(nullptr,nullptr)")) < stop.indexOf(QStringLiteral("delete m_dance;")));

  const QString window = source(QStringLiteral("src/pinglymotionwindow.cpp"));
  QVERIFY(window.contains(QStringLiteral("  buildTopBar();\n  // File > Preview on top of a dance... (WP-11, src/pinglymotionwindowlayer.cpp)\n  setupDancePreview();")));
  QVERIFY(body(window, QStringLiteral("PinglyMotionWindow::~PinglyMotionWindow()")).contains(QStringLiteral("stopDancePreview(false);\n  fileExit();")));
  // the export starts as a layer while a dance plays under the animation
  const QString file = source(QStringLiteral("src/pinglymotionwindowfile.cpp"));
  QVERIFY(body(file, QStringLiteral("void PinglyMotionWindow::fileExportAnim()"))
            .contains(QStringLiteral("AnimExportDialog dialog(AnimExportUi::durationSeconds(model),this,AnimExport::movingJoints(model),m_dance!=nullptr);")));
}

void TestAnimLayer::theControlCommandIsListed()
{
  bool found = false;
  const QString commands = source(QStringLiteral("tools/mcp/commands.json"));
  found = commands.contains(QStringLiteral("\"dance_preview\""));
  QVERIFY2(found, "tools/mcp/commands.json has no dance_preview: run PINGLYMOTION_UPDATE_COMMANDS=1 pinglymotion_control_tests");
}

QTEST_MAIN(TestAnimLayer)
#include "tst_animlayer.moc"
