/*
 * PinglyMotion control interface tests: the commands, and the local server.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <memory>

#include <QBuffer>
#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QMessageAuthenticationCode>
#include <QtTest>
#include <climits>
#include <QSignalSpy>
#include <QEventLoop>
#include <QJsonDocument>
#include <QTcpSocket>
#include <QNetworkInterface>
#include <QSet>
#include <QDirIterator>
#include <QHostAddress>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QSettings>
#include <QToolButton>
#include <QDialog>

#include <cmath>

#ifdef Q_OS_UNIX
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "laterfile.h"
#include "lslclock.h"
#include "scriptlab/labfolder.h"
#include "scriptlab/labimprove.h"
#include "scriptlab/labweight.h"
#include "animation.h"
#include "handmotion.h"
#include "animcompare.h"
#include "animexport.h"
#include "animexportdialog.h"
#include "animimport.h"
#include "bvh.h"
#include "bvhnode.h"
#include "constants.h"
#include "camera.h"
#include "controlapi.h"
#include "scriptlab/lsl/expect.h"
#include "applog.h"
#include "aiassistant.h"
#include "controlindicator.h"
#include "controlserver.h"
#include "dialogguard.h"
#include "emptystate.h"
#include "posedescribe.h"
#include "scenestate.h"
#include "screenshotsheet.h"
#include "usersettings.h"

// stand-in for the window
class FakeHost : public ControlHost
{
  public:
    explicit FakeHost(Animation* animation) : m_animation(animation) {}

    Animation* animation() override { return m_animation; }
    void goToFrame(int frame) override
    {
      // like the window's frame slider: setting the value it already has does nothing
      if (staleSlider >= 0) { if (frame == staleSlider) return; staleSlider = frame; }
      m_animation->setFrame(frame);
    }
    int staleSlider = -1;
    void refresh() override { refreshed++; }
    void selectJoint(const QString& name) override { selected = name; }
    // a grey picture; for a screenshot request it also finds the joints on the
    // picture the way the 3D view does: the real camera and projection, the
    // joints' world positions at the current frame
    QImage screenshot(int width, int height) override
    {
      QImage image(width, height, QImage::Format_RGB32);
      image.fill(QColor(128, 128, 128));
      shots++;
      ScreenshotSheet::Request* request = ScreenshotSheet::current();
      if (!request) return image;
      if (request->wantMarks)
      {
        Camera camera;
        if (request->overrideCamera) camera.orbit(request->height, request->angle, request->distance);
        else
        {
          camera.orbit(m_camera.x(), m_camera.y(), m_camera.z());
          // set_camera with a joint: looks at it the way the window's host does
          if (focused) camera.lookAt(focusTarget.x(), focusTarget.y(), focusTarget.z(), m_camera.z());
        }
        camera.setModelView();
        const QMatrix4x4 view = SceneState::modelview();
        const QRectF rect(0, 0, width, height);
        const QMatrix4x4 projection = shiftedPerspective(60.0f, rect, rect.center(), 1.0f, 2000.0f);
        QList<QPair<QString, QVector3D>> world;
        const QHash<BVHNode*, QMatrix4x4> transforms = PoseDescribe::worldTransforms(m_animation, m_animation->getFrame());
        for (auto it = transforms.constBegin(); it != transforms.constEnd(); ++it)
          world.append(qMakePair(it.key()->name(), it.value().map(QVector3D())));
        request->marks = ScreenshotSheet::project(world, projection * view, QSize(width, height));
      }
      request->drawn = true;
      // copied after the marks are filled in, so a test can read them
      requests << *request;
      return image;
    }
    ControlResult newAnimation() override { return {}; }
    ControlResult openFile(const QString& path) override { opened = path; openedData.clear(); m_file = path; return {}; }
    ControlResult openFileData(const QString& path, const QByteArray& data) override { opened = path; openedData = data; m_file = path; return {}; }
    QByteArray openedData;
    ControlResult saveFile(const QString& path) override
    {
      existedAtSave = QFileInfo::exists(path);
      if (failSave) return {"Could not write " + QFileInfo(path).fileName() + ": simulated"};
      const Animation::SaveResult saved = m_animation->saveBVH(path);
      if (!saved.ok()) return {saved.error};
      m_file = path;
      return {};
    }
    bool existedAtSave = false;
    bool failSave = false;
    void setPlaying(bool on) override { isPlaying = on; }
    bool playing() override { return isPlaying; }
    QString fileName() override { return m_file; }
    bool unsavedChanges() override { return m_animation->dirty(); }
    bool male() override { return m_animation->getFigureType() == Animation::FIGURE_MALE; }
    void setMale(bool male) override { m_animation->setFigureType(male ? Animation::FIGURE_MALE : Animation::FIGURE_FEMALE); }
    void setCamera(float height, float angle, float distance) override { m_camera = QVector3D(height, angle, distance); focused = false; }
    void setCameraFocus(float height, float angle, float distance, const QVector3D& target) override
    {
      m_camera = QVector3D(height, angle, distance);
      focusTarget = target;
      focused = true;
    }
    void resetCamera() override { m_camera = QVector3D(10, 0, 100); focused = false; }
    bool focused = false;
    QVector3D focusTarget;
    QVector3D camera() override { return m_camera; }

    int refreshed = 0;
    int shots = 0;
    QList<ScreenshotSheet::Request> requests;
    QString opened;
    QString m_file;
    QString selected;
    bool isPlaying = false;

  private:
    Animation* m_animation;
    QVector3D m_camera = QVector3D(10, 0, 100);
};

// what an answer shows for a path: the home folder is "<home>" (on a Windows runner the temp folder is under it)
static QString shown(const QString& path)
{
  return AppLog::scrubPersonalData(path, QDir::homePath());
}

static QJsonObject json(const char* text)
{
  return QJsonDocument::fromJson(text).object();
}

static BVHNode* findNodeOrNull(Animation* animation, const QString& name)
{
  for (int i = 1; i < 400; i++)
  {
    const QString found = animation->getPartName(i);
    if (found.isEmpty()) return nullptr;
    if (found == name) return animation->getNode(i);
  }
  return nullptr;
}

class ControlTest : public QObject
{
  Q_OBJECT

  private slots:
    void gridSizeUsesWideMath();
    void projectKeepsBigPicturesExact();
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void commandsAreListed();
    void mcpCommandListIsUpToDate();
    void unknownAndMissingCommands();
    void stateShowsTheAnimation();
    void jointsHaveLimits();
    void setPoseRotatesAndKeys();
    void frameIsReachedWhenTheSliderIsStale();
    void framesStartAtOne();
    void anglesAreClampedToTheLimits();
    void badPoseChangesNothing();
    void wrongJointNameGetsAHint();
    void deleteKeyAndKeys();
    void firstFrameKeepsItsKeys();
    void frameCountAndFps();
    void firstFrameIsProtected();
    void positionMoves();
    void saveWritesBvh();
    void saveFailureIsReported();
    void filesStayInWorkFolder();
    void stateHidesTheHomeFolder();
    void answersNeverHoldTheHomeFolder();
    void saveFileMakesNewNamesFirst();
    void unusualNamesAreRefusedByText();
    void openFileAcceptsDingle();
    void importMotionOpensANewFile();
    void putOnFloorMovesThePlayedFrames();
    void importMotionRefusesBadRequests();
    void importMotionReadsAUserFolder();
    void combineMotionSitsAndWaves();
    void combineMotionRefusesBadRequests();
    void findReferenceBySentence();
    void findReferenceReadsABigOwnLibrary();
    void easingIsSetAndRead();
    void unknownEasingMakesNoKey();
    void everyEasingKnownToTheProgramWorks();
    void loopPointsAreSetAndRoundTrip();
    void badLoopPointsChangeNothing();
    void unsavedChangesAreKept();
    void screenshotIsPng();
    void screenshotWithoutOptionsIsUnchanged();
    void screenshotViewsMakeAGrid();
    void screenshotFramesMakeAStrip();
    void screenshotLeavesCameraAndFrame();
    void screenshotLabelsShowTheFiguresSides();
    void screenshotTrailAndMarkers();
    void screenshotRefusesBadOptions();
    void playAndStop();
    void figureCanBeMale();
    void cameraTurnsWithoutChangingTheAnimation();
    void cameraFocusesOnAJoint();
    void cameraFocusKeepsTheOldCallsAsTheyWere();
    void cameraFocusRefusesUnknownJoints();
    void describePoseOnTPose();
    void describePoseOnSittingExample();
    void describePoseOnRaisedHand();
    void describePoseHandsAtRest();
    void describePosePalmTurns();
    void describePoseCurledFingerMovesItsTip();
    void setHandShapesBothHands();
    void setHandRefusesBadRequests();
    void setFaceMakesKeys();
    void setFaceRefusesBadRequests();
    void setFaceBlinksAndLooks();
    void setFaceOverTimeRefusesBadRequests();
    void describePoseReadsTheFace();
    void describeMotionOfAHandMadeArmLift();
    void describeMotionRefusesBadRanges();
    void describeMotionOfTheCmuWalk();
    void describeMotionOfTheCmuWave();
    void describeMotionOfTheGeneratedEdgeCases();
    void describeBodyGivesTheSizes();
    void jointPositionsOfTheStartPose();
    void jointPositionsFollowTheEasingBetweenKeys();
    void jointPositionsMeasurePairs();
    void jointPositionsRefuseBadRequests();
    void compareFindsTheChangedJointsAndFrames();
    void compareSeesASoftTransitionChange();
    void compareTwoFilesWithPairs();
    void compareRefusesBadRequests();
    void motionScriptReadsAndLoadsTheAnimation();
    void loadMotionScriptRefusesBadScripts();
    void loadMotionScriptMergesOnTopOfTheOpenAnimation();
    void loadMotionScriptMergeRefusesBadRequests();
    void checkAnimationFindsNothingMoving();
    void checkAnimationPassesAnArmLift();
    void checkAnimationFindsTooLong();
    void checkAnimationFindsFrameOnePosed();
    void checkAnimationFindsJointLimits();
    void checkAnimationFindsFeetUnderAndOverTheFloor();
    void checkAnimationFindsFootSliding();
    void keepFeetStillLeavesStillFeet();
    void checkAnimationFindsHipOffset();
    void checkAnimationFindsJerkAndLoopSeam();
    void checkAnimationFindsDeadStart();
    void checkAnimationFindsIdenticalKeys();
    void checkAnimationFindsFingerProblems();
    void describeMotionFollowsTheFingers();
    void exportAnimGivesFingersTheirOwnPriority();
    void exportAnimAsALayer();
    void dancePreviewCommand();
    void checkAnimationOfFiles();
    void exportAnimWritesTheJump();
    void exportAnimMatchesTheExporter();
    void exportAnimRefusesBadPathsAndOptions();
    void exportAnimRefusesCheckErrors();

    void findReferenceSearchesTheLibrary();
    void findReferenceRefusesBadOptions();
    void loadReferenceOpensALibraryClip();
    void loadReferenceGivesLivingHands();
    void emptyStateStartChoicesOpenTheRightClip();
    void commandsThatStartAnAnimationWorkWithNoneOpen();
    void loadReferenceRefusesChangedAndOutsideFiles();
    void loadReferenceAcceptsWindowsLineEnds();
    void scriptLabLslCommands();
    void scriptLabLslRlv();
    void readerParsesTheGivenBytes();
    void downloadedClipsAreMarked();

    void serverAnswersWithKey();
    void serverRefusesWithoutKey();
    void serverProvesItKnowsTheKey();
    void serverRefusesWebPages();
    void serverRefusesWrongHost();
    void serverRefusesBadRequests();
    void serverChecksKeyBeforeBody();
    void serverLimitsConnections();
    void serverRefusalReachesAClientThatSentFirst();
    void serverClosesConnectionsWithoutKeyQuickly();
    void serverRefusesLargeHeaders();
    void serverListensOnLoopbackOnly();
    void serverIsNotReachableOnOtherAddresses();
    void everyStartMakesANewKeyAndStopRemovesIt();
    void connectionFileHasAddressAndKey();
    void connectionFileReplacesStaleFile();
    void connectionFileFailureStopsTheServer();
    void connectionFileFailureKeepsTheOldFile();
    void serverReportsClientAndCommand();
    void serverRefusesChangesWhileADialogIsOpen();
    void serverRefusesChangesWhileAFilePickerIsOpen();
    void onlyReadingCommandsRunWhileADialogIsOpen();
    void indicatorShowsTheState();
    void rlvAcceptanceCheck();
    void rlvAnswersEveryCommand();
    void rlvInputIsValidated();
    void rlvWorksWithoutAnAnimation();
    void rlvaModeSwitch();
    void rlvaModeInputIsValidated();
    void scriptLabLiveCommands();
    void aiReadFolders();
    void saveScript();
    void lslRunFiles();
    void lslCrawlPressesEveryButton();
    void smallerRunAnswers();
    void expectInRunAndWatch();
    // last on purpose: it watches a folder, and a watched folder on Windows can hold a file for a moment
    void labWatchWritesNothing();

  private:
    QJsonObject run(const char* text) { return m_api->execute(json(text)); }
    void runAll(const QStringList& requests);
    QByteArray exchange(const QByteArray& raw);
    QByteArray post(const QByteArray& body, const QByteArray& extraHeaders = QByteArray(), bool withKey = true);

    BVH* m_bvh = nullptr;
    Animation* m_animation = nullptr;
    FakeHost* m_host = nullptr;
    ControlApi* m_api = nullptr;
    ControlServer* m_server = nullptr;
    // the server writes control.json when it starts: never into the user's real data folder
    QTemporaryDir m_controlDir;
    // Script Lab runs here never reach the real-time limit by accident: on a busy machine a script
    // must still stop at the limit the test expects (tests/lslclock.h)
    std::unique_ptr<LslClock::Frozen> m_frozenClock;
    QString m_controlFile;
};

void ControlTest::initTestCase()
{
  QVERIFY(m_controlDir.isValid());
  m_controlFile = m_controlDir.filePath("control.json");
  qputenv("PINGLYMOTION_CONTROL_FILE", m_controlFile.toUtf8());
  // the AI Assistant remembers the names of AIs in the settings: never the real ones of the person running the tests
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_controlDir.filePath("settings"));
  m_frozenClock = std::make_unique<LslClock::Frozen>();
}

void ControlTest::cleanupTestCase()
{
  m_frozenClock.reset();
  qunsetenv("PINGLYMOTION_CONTROL_FILE");
}

void ControlTest::init()
{
  UserSettings::setJointLimits(true);
  UserSettings::setProtectFirstFrame(true);
  m_bvh = new BVH();
  m_animation = new Animation(m_bvh);
  m_animation->setNumberOfFrames(30);
  m_host = new FakeHost(m_animation);
  m_api = new ControlApi(m_host);
  m_server = new ControlServer(m_api);
  QVERIFY(m_server->start(0).ok());
}

void ControlTest::cleanup()
{
  ControlServer::failConnectionFileStepForTests(ControlServer::FileStep::None);
  qputenv("PINGLYMOTION_CONTROL_FILE", m_controlFile.toUtf8());
  delete m_server;
  delete m_api;
  delete m_host;
  delete m_animation;
  delete m_bvh;
}

// ------------------------------------------------------------ commands

void ControlTest::commandsAreListed()
{
  const QJsonArray list = ControlApi::commandList();
  QVERIFY(list.size() >= 15);
  for (const QJsonValue& value : list)
  {
    const QJsonObject entry = value.toObject();
    QVERIFY(!entry["name"].toString().isEmpty());
    QVERIFY(!entry["description"].toString().isEmpty());
    QVERIFY(entry["parameters"].isObject());
    // every listed command must exist: an unknown command gives a different error
    const QJsonObject answer = m_api->execute(QJsonObject{{"command", entry["name"].toString()}});
    QVERIFY2(!answer["error"].toString().startsWith("Unknown command"), qPrintable(entry["name"].toString()));
  }
}

// tools/mcp/commands.json is the tool list of the MCP server when PinglyMotion is not running.
// Update it with: PINGLYMOTION_UPDATE_COMMANDS=1 pinglymotion_control_tests
void ControlTest::mcpCommandListIsUpToDate()
{
  const QString path = QString(PINGLYMOTION_TOOLS) + "/mcp/commands.json";
  const QByteArray current = QJsonDocument(QJsonObject{{"ok", true}, {"commands", ControlApi::commandList()}}).toJson(QJsonDocument::Indented);

  if (qEnvironmentVariableIsSet("PINGLYMOTION_UPDATE_COMMANDS"))
  {
    QFile out(path);
    QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
    out.write(current);
  }

  QFile file(path);
  QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(path));
  QVERIFY2(QJsonDocument::fromJson(file.readAll()) == QJsonDocument::fromJson(current),
           "tools/mcp/commands.json is out of date. Run: PINGLYMOTION_UPDATE_COMMANDS=1 pinglymotion_control_tests");
}

void ControlTest::unknownAndMissingCommands()
{
  QJsonObject answer = run(R"({"command":"fly"})");
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(answer["error"].toString().contains("Unknown command"));
  answer = run(R"({})");
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(answer["error"].toString().contains("Missing"));
}

void ControlTest::stateShowsTheAnimation()
{
  const QJsonObject answer = run(R"({"command":"state"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["frames"].toInt(), 30);
  QCOMPARE(answer["frame"].toInt(), 1);
  QVERIFY(answer["joint_limits"].toBool());
  QCOMPARE(answer["playing"].toBool(), false);
}

void ControlTest::jointsHaveLimits()
{
  const QJsonObject answer = run(R"({"command":"joints"})");
  QVERIFY(answer["ok"].toBool());
  const QJsonArray list = answer["joints"].toArray();
  QCOMPARE(list.size(), 133);
  bool foundElbow = false;
  for (const QJsonValue& value : list)
  {
    const QJsonObject joint = value.toObject();
    QCOMPARE(joint["min"].toArray().size(), 3);
    QCOMPARE(joint["max"].toArray().size(), 3);
    if (joint["name"].toString() == "lForeArm") foundElbow = true;
  }
  QVERIFY(foundElbow);
}

// issue #187: right after open_file the window's slider still holds the old
// animation's frame (frame 2) while the new animation is on frame 1; going to
// frame 2 must still reach it, for set_pose, get_pose and describe_pose
void ControlTest::frameIsReachedWhenTheSliderIsStale()
{
  BVHNode* shoulder = findNodeOrNull(m_animation, "lShldr");
  QVERIFY(shoulder);
  m_animation->setFrame(0);
  m_host->staleSlider = 1;

  const QJsonObject answer = run(R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,40]}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_animation->getFrame(), 1);
  QVERIFY(shoulder->isKeyframe(1));
  QVERIFY(!shoulder->isKeyframe(0) || qAbs(shoulder->frameData(0).rotation().z()) < 0.01);

  m_animation->setFrame(0);
  m_host->staleSlider = 1;
  const QJsonObject pose = run(R"({"command":"get_pose","frame":2})");
  QVERIFY(pose["ok"].toBool());
  QCOMPARE(pose["frame"].toInt(), 2);
  QCOMPARE(pose["joints"].toObject()["lShldr"].toArray().at(2).toDouble(), 40.0);

  m_animation->setFrame(0);
  m_host->staleSlider = 1;
  const QJsonObject described = run(R"({"command":"describe_pose","frame":2})");
  QVERIFY(described["ok"].toBool());
  QCOMPARE(described["frame"].toInt(), 2);
}

void ControlTest::setPoseRotatesAndKeys()
{
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  QVERIFY(elbow);
  QVERIFY(!elbow->isKeyframe(9));

  const QJsonObject answer = run(R"({"command":"set_pose","frame":10,"joints":{"lForeArm":[0,-45,0],"rHand":[10,0,0]}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(elbow->isKeyframe(9));
  QVERIFY(m_host->refreshed > 0);

  m_animation->setFrame(9);
  QVERIFY(qAbs(m_animation->getRotation(elbow).y() - (-45)) < 0.01);

  // and it can be read back
  const QJsonObject pose = run(R"({"command":"get_pose","frame":10})");
  QVERIFY(pose["ok"].toBool());
  const QJsonArray rotation = pose["joints"].toObject()["lForeArm"].toArray();
  QCOMPARE(rotation.size(), 3);
  QVERIFY(qAbs(rotation.at(1).toDouble() - (-45)) < 0.01);
  QVERIFY(pose["joints"].toObject().contains("rHand"));
}

void ControlTest::framesStartAtOne()
{
  QVERIFY(run(R"({"command":"set_frame","frame":1})")["ok"].toBool());
  QCOMPARE(m_animation->getFrame(), 0);
  QVERIFY(run(R"({"command":"set_frame","frame":30})")["ok"].toBool());
  QCOMPARE(m_animation->getFrame(), 29);
  QCOMPARE(run(R"({"command":"state"})")["frame"].toInt(), 30);

  for (const char* bad : {R"({"command":"set_frame","frame":0})", R"({"command":"set_frame","frame":31})",
                          R"({"command":"set_frame","frame":2.5})", R"({"command":"set_frame","frame":"3"})",
                          R"({"command":"set_frame"})"})
    QCOMPARE(run(bad)["ok"].toBool(), false);
  QCOMPARE(m_animation->getFrame(), 29);
}

void ControlTest::anglesAreClampedToTheLimits()
{
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  const RotationLimits limits = m_animation->getRotationLimits(elbow);

  const QJsonObject answer = run(R"({"command":"set_pose","frame":2,"joints":{"lForeArm":[0,-3000,0]}})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["clamped"].toArray().size(), 1);
  QVERIFY(answer.contains("note"));
  m_animation->setFrame(1);
  QVERIFY(qAbs(m_animation->getRotation(elbow).y() - limits.minimum.y()) < 0.01);   // reduced to the limit, not left at -3000

  // with limits off, angles up to 180 pass
  UserSettings::setJointLimits(false);
  const QJsonObject free = run(R"({"command":"set_pose","frame":3,"joints":{"lForeArm":[0,-170,0]}})");
  QVERIFY(!free.contains("clamped"));
  UserSettings::setJointLimits(true);
}

void ControlTest::badPoseChangesNothing()
{
  BVHNode* knee = findNodeOrNull(m_animation, "lShin");
  QVERIFY(knee);
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  QVERIFY(!knee->isKeyframe(4));

  // the second joint does not exist: the first must stay untouched
  QJsonObject answer = run(R"({"command":"set_pose","frame":5,"joints":{"lShin":[10,0,0],"mNoSuchBone":[0,0,0]}})");
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(!knee->isKeyframe(4));
  QCOMPARE(m_animation->getFrame(), 0);

  for (const char* bad : {R"({"command":"set_pose","joints":{"lForeArm":[1,2]}})",
                          R"({"command":"set_pose","joints":{"lForeArm":"up"}})",
                          R"({"command":"set_pose","joints":{"lForeArm":[1,2,"x"]}})",
                          R"({"command":"set_pose","joints":{"lForeArm":[1,2,99999]}})",
                          R"({"command":"set_pose","joints":[]})",
                          R"({"command":"set_pose","joints":{}})",
                          R"({"command":"set_pose"})",
                          R"({"command":"set_pose","frame":99,"joints":{"lForeArm":[0,0,0]}})"})
    QVERIFY2(!run(bad)["ok"].toBool(), bad);
}

void ControlTest::wrongJointNameGetsAHint()
{
  // wrong capitals, and an everyday word
  for (const char* wrong : {R"({"command":"set_pose","joints":{"lforearm":[0,0,-10]}})", R"({"command":"set_pose","joints":{"left elbow":[0,0,-10]}})"})
  {
    const QJsonObject answer = run(wrong);
    QCOMPARE(answer["ok"].toBool(), false);
    QVERIFY2(answer["error"].toString().contains("lForeArm"), qPrintable(answer["error"].toString()));
  }
  QVERIFY(!run(R"({"command":"set_pose","joints":{"knee":[0,0,-10]}})")["error"].toString().contains("mFace"));
}

void ControlTest::deleteKeyAndKeys()
{
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  QVERIFY(run(R"({"command":"set_pose","frame":8,"joints":{"lForeArm":[0,-30,0]}})")["ok"].toBool());

  QJsonObject keys = run(R"({"command":"keys","joint":"lForeArm"})");
  QVERIFY(keys["ok"].toBool());
  QVERIFY(keys["frames"].toArray().contains(8));
  QVERIFY(run(R"({"command":"keys"})")["joints"].toObject().contains("lForeArm"));

  QVERIFY(run(R"({"command":"delete_key","joint":"lForeArm","frame":8})")["ok"].toBool());
  QVERIFY(!elbow->isKeyframe(7));
  QVERIFY(!run(R"({"command":"delete_key","joint":"lForeArm","frame":8})")["ok"].toBool());
}

// Job A of docs/archive/AI_HELP_PLAN.md: easing on set_pose, read back with keys
void ControlTest::easingIsSetAndRead()
{
  QVERIFY(run(R"({"command":"set_frame_count","frames":61})")["ok"].toBool());
  QJsonObject answer = run(R"({"command":"set_pose","frame":31,"easing":"ease-out-overshoot","joints":{"lForeArm":[0,-45,0],"rShldr":[0,0,30]}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["easing"].toString(), QString("ease-out-overshoot"));
  // a key made without easing gets the default
  QVERIFY(run(R"({"command":"set_pose","frame":41,"joints":{"lForeArm":[0,-10,0]}})")["ok"].toBool());

  answer = run(R"({"command":"keys","joint":"lForeArm"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["easing"].toObject()["31"].toString(), QString("ease-out-overshoot"));
  QCOMPARE(answer["easing"].toObject()["41"].toString(), QString("ease-in-out"));
  QCOMPARE(answer["easing"].toObject()["1"].toString(), QString("ease-in-out"));
  QCOMPARE(answer["frames"].toArray().size(), 3);   // the frames list is as before

  // every key made by the same call got it
  answer = run(R"({"command":"keys"})");
  QCOMPARE(answer["easing"].toObject()["rShldr"].toObject()["31"].toString(), QString("ease-out-overshoot"));
  QCOMPARE(answer["easing"].toObject()["lForeArm"].toObject()["41"].toString(), QString("ease-in-out"));

  // posing the same key again without easing keeps its easing; with easing it changes
  QVERIFY(run(R"({"command":"set_pose","frame":31,"joints":{"lForeArm":[0,-50,0]}})")["ok"].toBool());
  QCOMPARE(run(R"({"command":"keys","joint":"lForeArm"})")["easing"].toObject()["31"].toString(), QString("ease-out-overshoot"));
  QVERIFY(run(R"({"command":"set_pose","frame":31,"easing":"constant","joints":{"lForeArm":[0,-50,0]}})")["ok"].toBool());
  QCOMPARE(run(R"({"command":"keys","joint":"lForeArm"})")["easing"].toObject()["31"].toString(), QString("constant"));
  QCOMPARE(run(R"({"command":"keys","joint":"rShldr"})")["easing"].toObject()["31"].toString(), QString("ease-out-overshoot"));
}

void ControlTest::unknownEasingMakesNoKey()
{
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  for (const char* bad : {"\"bounce\"", "\"Ease-In\"", "\"\"", "3", "null", "[\"linear\"]"})
  {
    const QString text = QString("{\"command\":\"set_pose\",\"frame\":10,\"easing\":%1,\"joints\":{\"lForeArm\":[0,-45,0]}}").arg(bad);
    const QJsonObject answer = run(text.toUtf8().constData());
    QVERIFY2(!answer["ok"].toBool(), bad);
    for (const char* name : {"linear", "ease-in", "ease-out", "ease-in-out", "ease-out-overshoot", "constant"})
      QVERIFY2(answer["error"].toString().contains(name), qPrintable(answer["error"].toString()));
    QVERIFY(!elbow->isKeyframe(9));
  }
}

// the command knows exactly the easing kinds the program has: a new kind in
// src/easing.* fails here until set_pose, the command list and the docs know it
void ControlTest::everyEasingKnownToTheProgramWorks()
{
  QCOMPARE(Easing::PresetCount, 6);
  QVERIFY(run(R"({"command":"set_frame_count","frames":30})")["ok"].toBool());
  QStringList names;
  for (int i = 0; i < Easing::PresetCount; i++)
  {
    const Easing::Preset preset = static_cast<Easing::Preset>(i);
    const QString name = QString::fromLatin1(Easing::technicalName(preset));
    QVERIFY2(!name.isEmpty(), qPrintable(QString("easing %1 has no technical name").arg(i)));
    names << name;
    const int frame = 2 + i;
    const QJsonObject answer = QJsonDocument::fromJson(QString("{\"command\":\"set_pose\",\"frame\":%1,\"easing\":\"%2\",\"joints\":{\"lForeArm\":[0,%3,0]}}")
                                                       .arg(frame).arg(name).arg(-10 - i).toUtf8()).object();
    const QJsonObject result = m_api->execute(answer);
    QVERIFY2(result["ok"].toBool(), qPrintable(name + ": " + result["error"].toString()));
    QCOMPARE(run("{\"command\":\"keys\",\"joint\":\"lForeArm\"}")["easing"].toObject()[QString::number(frame)].toString(), name);
  }
  QCOMPARE(names.size(), 6);
  QCOMPARE(names, QStringList({"linear", "ease-in", "ease-out", "ease-in-out", "ease-out-overshoot", "constant"}));

  // the command list offers the same names
  QStringList offered;
  for (const QJsonValue& command : ControlApi::commandList())
    if (command.toObject()["name"].toString() == "set_pose")
      for (const QJsonValue& name : command.toObject()["parameters"].toObject()["easing"].toObject()["enum"].toArray())
        offered << name.toString();
  QCOMPARE(offered, names);
}

// set_loop shows in state, and loop points and easing names survive save as
// .dingle and open
void ControlTest::loopPointsAreSetAndRoundTrip()
{
  QVERIFY(run(R"({"command":"set_frame_count","frames":62})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_pose","frame":10,"easing":"ease-in","joints":{"lForeArm":[0,-5,0]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_pose","frame":31,"easing":"ease-out-overshoot","joints":{"lForeArm":[0,-45,0]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_pose","frame":61,"easing":"constant","joints":{"lForeArm":[0,-5,0]}})")["ok"].toBool());

  QJsonObject answer = run(R"({"command":"set_loop","in":2,"out":61})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["loop_in"].toInt(), 2);
  QCOMPARE(answer["loop_out"].toInt(), 61);
  answer = run(R"({"command":"state"})");
  QCOMPARE(answer["loop_in"].toInt(), 2);
  QCOMPARE(answer["loop_out"].toInt(), 61);
  QVERIFY(m_animation->dirty());

  answer = run(R"({"command":"keys","joint":"lForeArm"})");
  QCOMPARE(answer["easing"].toObject()["10"].toString(), QString("ease-in"));
  QCOMPARE(answer["easing"].toObject()["31"].toString(), QString("ease-out-overshoot"));
  QCOMPARE(answer["easing"].toObject()["61"].toString(), QString("constant"));

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString file = dir.filePath("loop.dingle");
  const BVH::WriteResult written = m_bvh->dingleWrite(m_animation, file);
  QVERIFY2(written.ok(), qPrintable(written.error));

  // new_animation, then open_file: the program's own reader gives the same animation
  m_animation->setDirty(false);
  QVERIFY(run(R"({"command":"new_animation"})")["ok"].toBool());
  BVH bvh;
  Animation reopened(&bvh, file);
  FakeHost host(&reopened);
  ControlApi api(&host);
  answer = api.execute(QJsonObject{{"command", "state"}});
  QCOMPARE(answer["frames"].toInt(), 62);
  QCOMPARE(answer["loop_in"].toInt(), 2);
  QCOMPARE(answer["loop_out"].toInt(), 61);
  answer = api.execute(QJsonObject{{"command", "keys"}, {"joint", "lForeArm"}});
  QCOMPARE(answer["easing"].toObject()["10"].toString(), QString("ease-in"));
  QCOMPARE(answer["easing"].toObject()["31"].toString(), QString("ease-out-overshoot"));
  QCOMPARE(answer["easing"].toObject()["61"].toString(), QString("constant"));
  QCOMPARE(answer["easing"].toObject()["1"].toString(), QString("ease-in-out"));

  // off goes back to the default: the whole animation, from frame 2 (first frame is protected)
  answer = run(R"({"command":"set_loop","off":true})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["loop_in"].toInt(), 2);
  QCOMPARE(answer["loop_out"].toInt(), 62);
}

void ControlTest::badLoopPointsChangeNothing()
{
  QVERIFY(run(R"({"command":"set_loop","in":3,"out":20})")["ok"].toBool());
  m_animation->setDirty(false);
  for (const char* bad : {R"({"command":"set_loop","in":20,"out":3})", R"({"command":"set_loop","in":5,"out":5})",
                          R"({"command":"set_loop","in":0,"out":10})", R"({"command":"set_loop","in":2,"out":31})",
                          R"({"command":"set_loop","in":-4,"out":10})", R"({"command":"set_loop","in":2})",
                          R"({"command":"set_loop","out":10})", R"({"command":"set_loop","in":2.5,"out":10})",
                          R"({"command":"set_loop","in":"2","out":10})", R"({"command":"set_loop"})",
                          R"({"command":"set_loop","off":true,"in":2,"out":10})", R"({"command":"set_loop","off":"yes"})",
                          R"({"command":"set_loop","in":1e30,"out":1e31})"})
  {
    const QJsonObject answer = run(bad);
    QVERIFY2(!answer["ok"].toBool(), bad);
    QVERIFY2(!answer["error"].toString().isEmpty(), bad);
    const QJsonObject state = run(R"({"command":"state"})");
    QCOMPARE(state["loop_in"].toInt(), 3);
    QCOMPARE(state["loop_out"].toInt(), 20);
    QVERIFY2(!m_animation->dirty(), bad);
  }
}

void ControlTest::firstFrameKeepsItsKeys()
{
  const QJsonObject answer = run(R"({"command":"delete_key","joint":"lForeArm","frame":1})");
  QCOMPARE(answer["ok"].toBool(), false);
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  QVERIFY(elbow->isKeyframe(0));
}

void ControlTest::frameCountAndFps()
{
  QVERIFY(run(R"({"command":"set_frame_count","frames":60})")["ok"].toBool());
  QCOMPARE(m_animation->getNumberOfFrames(), 60);
  QVERIFY(!run(R"({"command":"set_frame_count","frames":0})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"set_frame_count","frames":100000})")["ok"].toBool());
  QCOMPARE(m_animation->getNumberOfFrames(), 60);

  QVERIFY(run(R"({"command":"set_fps","fps":24})")["ok"].toBool());
  QCOMPARE(m_animation->fps(), 24);
  QVERIFY(!run(R"({"command":"set_fps","fps":0})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"set_fps","fps":500})")["ok"].toBool());
  QCOMPARE(m_animation->fps(), 24);
}

void ControlTest::firstFrameIsProtected()
{
  BVHNode* elbow = findNodeOrNull(m_animation, "lForeArm");
  QVERIFY(elbow);
  const QVector3D before = m_animation->getRotation(elbow);

  // refused, for frame 1 given as a number and for the frame we are on
  QJsonObject answer = run(R"({"command":"set_pose","frame":1,"joints":{"lForeArm":[0,-45,0]}})");
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(answer["error"].toString().contains("protected"));
  QCOMPARE(m_animation->getRotation(elbow), before);
  QVERIFY(!run(R"({"command":"set_pose","joints":{"lForeArm":[0,-45,0]}})")["ok"].toBool());   // we are on frame 1
  QVERIFY(!run(R"({"command":"set_position","frame":1,"x":1,"y":2,"z":3})")["ok"].toBool());

  // allowed once the option is off
  UserSettings::setProtectFirstFrame(false);
  QVERIFY(run(R"({"command":"set_pose","frame":1,"joints":{"lForeArm":[0,-45,0]}})")["ok"].toBool());
  UserSettings::setProtectFirstFrame(true);
}

void ControlTest::positionMoves()
{
  const QJsonObject answer = run(R"({"command":"set_position","frame":4,"x":1,"y":2,"z":3})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QVector3D position = m_animation->getPosition();
  QVERIFY(qAbs(position.x() - 1) < 0.01 && qAbs(position.y() - 2) < 0.01 && qAbs(position.z() - 3) < 0.01);
  QVERIFY(!run(R"({"command":"set_position","x":1,"y":2})")["ok"].toBool());
}

void ControlTest::saveWritesBvh()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  const QString path = dir.filePath("test.bvh");
  QVERIFY(run(R"({"command":"set_pose","frame":5,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());

  const QJsonObject answer = m_api->execute(QJsonObject{{"command", "save_file"}, {"path", path}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QFile file(path);
  QVERIFY(file.open(QIODevice::ReadOnly));
  QVERIFY(file.readAll().startsWith("HIERARCHY"));

  QVERIFY(!m_api->execute(QJsonObject{{"command", "save_file"}, {"path", dir.filePath("test.txt")}})["ok"].toBool());
  QVERIFY(!run(R"({"command":"open_file","path":"/nonexistent/file.bvh"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"open_file","path":"/etc/passwd"})")["ok"].toBool());
}

// issue #14: a file that cannot be written is reported, not "ok"
void ControlTest::saveFailureIsReported()
{
#ifdef Q_OS_WIN
  QSKIP("read-only folders work differently on Windows");
#else
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  QVERIFY(QDir(dir.path()).mkdir("locked"));
  QVERIFY(QFile::setPermissions(dir.filePath("locked"), QFile::ReadOwner | QFile::ExeOwner));
  if (QFileInfo(dir.filePath("locked")).isWritable()) QSKIP("running as root, folder stays writable");

  QVERIFY(run(R"({"command":"set_pose","frame":5,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());
  const QJsonObject answer = run(R"({"command":"save_file","path":"locked/pose.bvh"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY2(answer["error"].toString().startsWith("Could not write"), qPrintable(answer["error"].toString()));
  QVERIFY(!QFileInfo::exists(dir.filePath("locked/pose.bvh")));
  QVERIFY(m_animation->dirty());                 // the changes are still marked as unsaved
  QVERIFY(m_host->fileName().isEmpty());          // and the animation did not get that file name
  QFile::setPermissions(dir.filePath("locked"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
#endif
}

// issue #8: remote control may only read and write inside the work folder,
// and never replaces a file other than the open one
// the state answer never holds the user's home folder (and with it the account name)
void ControlTest::stateHidesTheHomeFolder()
{
  const QString work = QDir::homePath() + "/PinglyMotion-state-test";
  m_api->setWorkFolder(work);
  const QString folder = run(R"({"command":"state"})")["folder"].toString();
  QCOMPARE(folder, QDir::toNativeSeparators(QStringLiteral("<home>/PinglyMotion-state-test")));
  QVERIFY(!folder.contains(QDir::homePath(), Qt::CaseInsensitive));
  QVERIFY(!folder.contains(QDir::toNativeSeparators(QDir::homePath()), Qt::CaseInsensitive));
}

// no answer to the AI app holds an absolute path or the home folder: not state, not save_file, not errors
void ControlTest::answersNeverHoldTheHomeFolder()
{
  const QString home = QDir::homePath();
  const QString work = home + "/PinglyMotion-leak-test";
  QDir(work).removeRecursively();
  m_api->setWorkFolder(work);
  auto clean = [&](const QJsonObject& answer, const char* what)
  {
    const QString text = QString::fromUtf8(QJsonDocument(answer).toJson(QJsonDocument::Compact));
    QVERIFY2(!text.contains(home, Qt::CaseInsensitive), what);
    QVERIFY2(!text.contains(QDir::toNativeSeparators(home), Qt::CaseInsensitive), what);
  };
  const QJsonObject saved = run(R"({"command":"save_file","path":"leak.dingle"})");
  QVERIFY(saved["ok"].toBool());
  QCOMPARE(saved["file"].toString().contains('/') || saved["file"].toString().contains('\\'), false);
  clean(saved, "save_file");
  const QJsonObject state = run(R"({"command":"state"})");
  QCOMPARE(state["file"].toString(), QStringLiteral("leak.dingle"));
  clean(state, "state");
  clean(run(R"({"command":"open_file","path":"missing.dingle"})"), "open_file error");
  clean(run(R"({"command":"open_file","path":"../outside.dingle"})"), "path outside error");
  clean(run(R"({"command":"export_anim","path":"leak.anim"})"), "export_anim");
  QDir(work).removeRecursively();
}

void ControlTest::filesStayInWorkFolder()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString work = root.filePath("work");
  m_api->setWorkFolder(work);

  QVERIFY(!run(R"({"command":"save_file"})")["ok"].toBool());   // no file name yet
  // a plain name lands in the work folder, which is made if missing
  QJsonObject answer = run(R"({"command":"save_file","path":"pose.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(QFileInfo(work + "/pose.bvh").isFile());
  QCOMPARE(run(R"({"command":"state"})")["folder"].toString(), AppLog::scrubPersonalData(QDir::toNativeSeparators(work), QDir::homePath()));

  // saving again to the open file is fine
  QVERIFY(run(R"({"command":"save_file"})")["ok"].toBool());
  QVERIFY(run(R"({"command":"save_file","path":"pose.bvh"})")["ok"].toBool());

  // another existing file is not replaced
  QFile other(work + "/other.bvh");
  QVERIFY(other.open(QIODevice::WriteOnly));
  other.write("USER DATA");
  other.close();
  QVERIFY(!run(R"({"command":"save_file","path":"other.bvh"})")["ok"].toBool());
  QVERIFY(other.open(QIODevice::ReadOnly));
  QCOMPARE(other.readAll(), QByteArray("USER DATA"));
  other.close();

  // outside the folder: absolute paths, "..", and a link pointing out
  QFile outsideFile(root.filePath("outside.bvh"));
  QVERIFY(outsideFile.open(QIODevice::WriteOnly));
  outsideFile.write("OUTSIDE");
  outsideFile.close();
  const QStringList outside = {root.filePath("new.bvh"), "../new.bvh", "../outside.bvh", "sub/../../new.bvh", root.filePath("outside.bvh")};
  for (const QString& path : outside)
  {
    QVERIFY2(!m_api->execute(QJsonObject{{"command", "save_file"}, {"path", path}})["ok"].toBool(), qPrintable(path));
    const QJsonObject open = m_api->execute(QJsonObject{{"command", "open_file"}, {"path", path}});
    QVERIFY2(!open["ok"].toBool(), qPrintable(path));
    // the answer does not tell whether a file outside exists
    QVERIFY2(open["error"].toString().startsWith("Files can only be opened and saved in the PinglyMotion folder"), qPrintable(open["error"].toString()));
  }
  QVERIFY(!QFileInfo::exists(root.filePath("new.bvh")));
#ifndef Q_OS_WIN
  QVERIFY(QFile::link(root.path(), work + "/escape"));
  QVERIFY(!run(R"({"command":"save_file","path":"escape/new.bvh"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"open_file","path":"escape/outside.bvh"})")["ok"].toBool());
  QVERIFY(QFile::link(root.filePath("outside.bvh"), work + "/link.bvh"));
  QVERIFY(!run(R"({"command":"open_file","path":"link.bvh"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"save_file","path":"link.bvh"})")["ok"].toBool());
  QVERIFY(!QFileInfo::exists(root.filePath("new.bvh")));
#endif

  // inside the folder, opening works with a plain name or the full path
  QVERIFY(run(R"({"command":"open_file","path":"other.bvh"})")["ok"].toBool());
  QCOMPARE(QFileInfo(m_host->opened).fileName(), QString("other.bvh"));
  QVERIFY(m_api->execute(QJsonObject{{"command", "open_file"}, {"path", work + "/pose.bvh"}})["ok"].toBool());
  answer = run(R"({"command":"open_file","path":"missing.bvh"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().startsWith("No such file"));
}

// issue #26 (job 4): open_file accepts a .dingle file, and the file it hands
// to the window opens with the program's open path
// issue 248: a new name is made with NewOnly before the program writes it, so a file that
// appears in between is never replaced; a failed save leaves no empty file behind
void ControlTest::saveFileMakesNewNamesFirst()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  m_api->setWorkFolder(root.path());
  const QString work = QFileInfo(root.path()).canonicalFilePath();

  QJsonObject answer = run(R"({"command":"save_file","path":"new.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(m_host->existedAtSave);                  // made before the save
  QVERIFY(QFileInfo(work + "/new.bvh").size() > 0);  // and then written

  // saving again to the open file does not make it first
  QVERIFY(run(R"({"command":"save_file"})")["ok"].toBool());
  QVERIFY(m_host->existedAtSave);

  // a failed save of a new name leaves nothing behind
  m_host->failSave = true;
  answer = run(R"({"command":"save_file","path":"failed.bvh"})");
  QVERIFY(!answer["ok"].toBool());
  QCOMPARE(answer["error"].toString(), QString("Could not write failed.bvh: simulated"));
  QVERIFY(!QFileInfo::exists(work + "/failed.bvh"));

  // a failed save to the open file keeps that file
  answer = run(R"({"command":"save_file"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(QFileInfo(work + "/new.bvh").size() > 0);
  m_host->failSave = false;
}

// issue 244: unusual names are refused by their text alone, before any file system call
void ControlTest::unusualNamesAreRefusedByText()
{
  const QString work = "/pm-work/PinglyMotion";
  const QStringList refused = {
    "//example.invalid/s/a.bvh", "\\\\example.invalid\\s\\a.bvh", "/etc/a.bvh", "\\a.bvh",
    "C:/a.bvh", "c:a.bvh", "a.bvh:stream", "file://example.invalid/a.bvh",
    "../a.bvh", "sub/../a.bvh", "sub\\..\\..\\a.bvh", "a//b.bvh", "sub/",
    "CON", "nul.bvh", "Aux.dingle", "sub/COM1.bvh", "lpt9.bvh", "com\u00b9.bvh", "CONIN$.bvh",
    "a.bvh.", "a.bvh ", "a\tb.bvh", "", "/pm-work/other/a.bvh", "/pm-work/PinglyMotion/../a.bvh",
    "/pm-work/PinglyMotionX/a.bvh"};
  for (const QString& path : refused)
  {
    QString relative = "unchanged";
    QVERIFY2(!ControlApi::plainNameInWorkFolder(work, path, relative), qPrintable(path));
    QVERIFY(relative.isEmpty());
  }

  const QList<QPair<QString, QString>> accepted = {
    {"pose.bvh", "pose.bvh"}, {"sub/pose.dingle", "sub/pose.dingle"}, {"sub\\pose.bvh", "sub/pose.bvh"},
    {"./pose.bvh", "./pose.bvh"}, {"console.bvh", "console.bvh"}, {"com10.bvh", "com10.bvh"},
    {"my pose.bvh", "my pose.bvh"}, {"/pm-work/PinglyMotion/pose.bvh", "pose.bvh"},
    {"/pm-work/PinglyMotion/sub/pose.bvh", "sub/pose.bvh"}};
  for (const auto& pair : accepted)
  {
    QString relative;
    QVERIFY2(ControlApi::plainNameInWorkFolder(work, pair.first, relative), qPrintable(pair.first));
    QCOMPARE(relative, pair.second);
  }

  // through the commands: the answer comes before the work folder is even made, so no file
  // system call happened for the name
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString missing = root.filePath("not-made-yet");
  m_api->setWorkFolder(missing);
  for (const QString& command : {QString("open_file"), QString("save_file"), QString("export_anim")})
  {
    for (const QString& path : {QString("//example.invalid/s/a.bvh"), QString("\\\\example.invalid\\s\\a.bvh"), QString("NUL.bvh")})
    {
      QString name = path;
      if (command == "export_anim") name.replace(".bvh", ".anim");
      const QJsonObject answer = m_api->execute(QJsonObject{{"command", command}, {"path", name}});
      QVERIFY2(!answer["ok"].toBool(), qPrintable(command + " " + name));
      QVERIFY2(answer["error"].toString().startsWith("Files can only be opened and saved in the PinglyMotion folder"),
               qPrintable(command + " " + name + ": " + answer["error"].toString()));
    }
  }
  QVERIFY(!QFileInfo::exists(missing));
}

void ControlTest::openFileAcceptsDingle()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString work = root.filePath("work");
  QVERIFY(QDir().mkpath(work));
  m_api->setWorkFolder(work);
  QVERIFY(QFile::copy(PINGLYMOTION_TOOLS "/../examples/jump.dingle", work + "/jump.dingle"));
  m_animation->setDirty(false);   // nothing to lose: opening is allowed

  QJsonObject answer = run(R"({"command":"open_file","path":"jump.dingle"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(QFileInfo(m_host->opened).fileName(), QString("jump.dingle"));

  // what the window does with it (PinglyMotionWindow::checkAnimationFile, then Animation)
  QString error;
  error = BVH::checkFile(m_host->opened).error;
  QVERIFY2(error.isEmpty(), qPrintable(error));
  BVH bvh;
  Animation jump(&bvh, m_host->opened);
  QCOMPARE(jump.getNumberOfFrames(), 30);
  QCOMPARE(jump.getLoopInPoint(), 9);
  QCOMPARE(jump.getLoopOutPoint(), 19);

  // any case of the ending; other endings are refused and the error names .dingle
  // (another base name: on Windows and macOS file names ignore case, so JUMP.DINGLE would be jump.dingle itself)
  QVERIFY(QFile::copy(work + "/jump.dingle", work + "/UPPER.DINGLE"));
  QVERIFY(run(R"({"command":"open_file","path":"UPPER.DINGLE"})")["ok"].toBool());
  answer = run(R"({"command":"open_file","path":"jump.txt"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY2(answer["error"].toString().contains(".dingle"), qPrintable(answer["error"].toString()));
  answer = run(R"({"command":"open_file","path":"missing.dingle"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().startsWith("No such file"));
}

// WP-02 task F1: a BVH from an outside text-to-motion tool, moved onto the Second Life skeleton,
// saved as a new file in the work folder and opened (src/controlapiimport.cpp)
void ControlTest::importMotionOpensANewFile()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString work = root.filePath("work");
  QVERIFY(QDir().mkpath(work));
  m_api->setWorkFolder(work);
  QVERIFY(QFile::copy(PINGLYMOTION_TEST_SOURCE "/retargetsmpl/smpl22_momask.bvh", work + "/wave.bvh"));
  m_animation->setDirty(false);

  QJsonObject answer = run(R"({"command":"import_motion","path":"wave.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject import = answer["import"].toObject();
  QCOMPARE(import["source"].toString(), QString("wave.bvh"));
  QCOMPARE(import["saved_as"].toString(), QString("wave_sl.bvh"));
  QVERIFY2(import["skeleton"].toString().contains("SMPL 22"), qPrintable(import["skeleton"].toString()));
  QCOMPARE(import["source_frames"].toInt(), 20);
  QCOMPARE(import["source_fps"].toDouble(), 20.0);
  QCOMPARE(import["fps"].toDouble(), 30.0);
  QCOMPARE(import["steps"].toArray(), QJsonArray({"resample", "foot_lock", "start_pose", "floor"}));
  QVERIFY(import["matched"].toInt() >= 19);
  QVERIFY(answer["note"].toString().contains("check_animation"));
  QCOMPARE(QFileInfo(m_host->opened).fileName(), QString("wave_sl.bvh"));
  // the source is untouched, the result is a BVH on the Second Life skeleton that the program opens
  QCOMPARE(QFileInfo(work + "/wave.bvh").size(), QFileInfo(PINGLYMOTION_TEST_SOURCE "/retargetsmpl/smpl22_momask.bvh").size());
  QString error = BVH::checkFile(m_host->opened).error;
  QVERIFY2(error.isEmpty(), qPrintable(error));
  BVH bvh;
  Animation imported(&bvh, m_host->opened);
  QCOMPARE(imported.getNumberOfFrames(), import["frames"].toInt());
  QVERIFY(findNodeOrNull(&imported, "lForeArm"));

  // again: a new name, never the old file; save_as and the switches
  answer = run(R"({"command":"import_motion","path":"wave.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["import"].toObject()["saved_as"].toString(), QString("wave_sl_2.bvh"));
  answer = run(R"({"command":"import_motion","path":"wave.bvh","save_as":"loop.bvh","resample":false,"start_pose":false,"loop_seam":true,"floor":false,"foot_lock":false})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["import"].toObject()["steps"].toArray(), QJsonArray({"loop_seam"}));
  QCOMPARE(answer["import"].toObject()["frames"].toInt(), 20);
  QVERIFY(QFileInfo::exists(work + "/loop.bvh"));
}

// a clip whose played frames float 10 inches comes down; frame 1 and the turns stay (src/flooropen.*)
void ControlTest::putOnFloorMovesThePlayedFrames()
{
  m_animation->setDirty(false);
  QJsonObject answer = run(R"({"command":"put_on_floor"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["moved_inches"].toDouble(), 0.0);
  QVERIFY(answer["note"].toString().contains("Already on the floor"));
  QVERIFY(!m_animation->dirty());

  m_animation->setFrame(0);
  const QVector3D start = m_animation->getPosition();
  for (int frame : {2, 30})
    QVERIFY(m_api->execute(QJsonObject{{"command", "set_position"}, {"frame", frame}, {"x", start.x()}, {"y", start.y() + 10.0},
                                       {"z", start.z()}})["ok"].toBool());
  QVERIFY(run(R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());
  BVHNode* shoulder = findNodeOrNull(m_animation, "lShldr");
  QVERIFY(shoulder);
  m_animation->setFrame(9);
  const QVector3D turn = m_animation->getRotation(shoulder);
  m_animation->setDirty(false);

  answer = run(R"({"command":"put_on_floor"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY2(qAbs(answer["gap_inches"].toDouble() - 10.0) < 0.2, qPrintable(QString::number(answer["gap_inches"].toDouble())));
  QVERIFY2(qAbs(answer["moved_inches"].toDouble() + 10.0) < 0.2, qPrintable(QString::number(answer["moved_inches"].toDouble())));
  QCOMPARE(answer["lowest_part"].toString(), QString("feet"));
  QVERIFY(m_animation->dirty());
  for (int frame : {0, 1, 14, 29})
  {
    m_animation->setFrame(frame);
    QVERIFY2(qAbs(m_animation->getPosition().y() - start.y()) < 0.05, qPrintable(QString::number(frame)));
  }
  m_animation->setFrame(9);
  QCOMPARE(m_animation->getRotation(shoulder), turn);
  // and now it stands on the floor
  QCOMPARE(run(R"({"command":"put_on_floor"})")["moved_inches"].toDouble(), 0.0);
}

void ControlTest::importMotionRefusesBadRequests()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString work = root.filePath("work");
  QVERIFY(QDir().mkpath(work));
  m_api->setWorkFolder(work);
  QVERIFY(QFile::copy(PINGLYMOTION_TEST_SOURCE "/retargetsmpl/smpl22_momask.bvh", work + "/wave.bvh"));
  QFile junk(work + "/junk.bvh");
  QVERIFY(junk.open(QIODevice::WriteOnly));
  junk.write("not a bvh file");
  junk.close();
  QFile taken(work + "/taken.bvh");
  QVERIFY(taken.open(QIODevice::WriteOnly));
  taken.write("keep me");
  taken.close();
  m_animation->setDirty(false);
  const QStringList before = QDir(work).entryList(QDir::Files);

  const struct { const char* request; const char* says; } cases[] = {
    {R"({"command":"import_motion"})", "needs \"path\""},
    {R"({"command":"import_motion","path":"wave.bvh","speed":2})", "unknown option"},
    {R"({"command":"import_motion","path":"wave.bvh","in_place":"yes"})", "true or false"},
    {R"({"command":"import_motion","path":"wave.fbx"})", "Only .bvh"},
    {R"({"command":"import_motion","path":"missing.bvh"})", "No such file"},
    {R"({"command":"import_motion","path":"../wave.bvh"})", "PinglyMotion folder"},
    {R"({"command":"import_motion","path":"/etc/wave.bvh"})", "PinglyMotion folder"},
    {R"({"command":"import_motion","path":"wave.bvh","save_as":"taken.bvh"})", "already exists"},
    {R"({"command":"import_motion","path":"wave.bvh","save_as":"wave.bvh"})", "already exists"},
    {R"({"command":"import_motion","path":"wave.bvh","save_as":"x.anim"})", "ending in .bvh"},
    {R"({"command":"import_motion","path":"junk.bvh"})", "not a BVH file"},
  };
  for (const auto& c : cases)
  {
    const QJsonObject answer = run(c.request);
    QVERIFY2(!answer["ok"].toBool(), c.request);
    QVERIFY2(answer["error"].toString().contains(c.says), qPrintable(QString(c.request) + " -> " + answer["error"].toString()));
  }
  // unsaved changes: nothing is written or opened
  m_animation->setDirty(true);
  QJsonObject answer = run(R"({"command":"import_motion","path":"wave.bvh"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().contains("unsaved changes"));
  QCOMPARE(QDir(work).entryList(QDir::Files), before);
  QVERIFY(m_host->opened.isEmpty());
  QFile kept(work + "/taken.bvh");
  QVERIFY(kept.open(QIODevice::ReadOnly));
  QCOMPARE(kept.readAll(), QByteArray("keep me"));
}

// text to motion part 1: two clips put together by body part, saved as a new file and opened
// (src/controlapicombine.cpp); the clips are CC0 Mesh2Motion clips of the library
void ControlTest::combineMotionSitsAndWaves()
{
  QTemporaryDir root, nothing;
  QVERIFY(root.isValid() && nothing.isValid());
  const QString work = root.filePath("work");
  QVERIFY(QDir().mkpath(work));
  m_api->setWorkFolder(work);
  m_api->setLibraryFolder(QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library"));
  m_api->setReferenceFolder(nothing.path());
  m_animation->setDirty(false);

  QJsonObject answer = run(R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","length":"top"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject combine = answer["combine"].toObject();
  QCOMPARE(combine["saved_as"].toString(), QString("combined.bvh"));
  QCOMPARE(combine["base"].toObject()["id"].toString(), QString("m2m-sitting-idle"));
  QCOMPARE(combine["top"].toObject()["id"].toString(), QString("m2m-greeting"));
  QCOMPARE(combine["base"].toObject()["licence"].toString(), QString("CC0 1.0"));
  QVERIFY(combine["top"].toObject()["credit"].toString().contains("Mesh2Motion"));
  QCOMPARE(combine["from_top"].toArray().size(), 8);
  QVERIFY(combine["from_top"].toArray().contains("mShoulderRight"));
  QCOMPARE(combine["missing_in_top"].toArray().size(), 0);
  QCOMPARE(combine["steps"].toArray(), QJsonArray({"start_pose"}));
  QCOMPARE(combine["fps"].toInt(), 30);
  QCOMPARE(combine["frames"].toInt(), combine["top_frames_used"].toInt() + 1);
  QCOMPARE(combine["top_plays"].toDouble(), 1.0);
  QVERIFY(combine["base_plays"].toDouble() > 1.0);
  QVERIFY(combine["start_pose_left_out"].toObject()["base"].toBool());
  QVERIFY(answer["note"].toString().contains("check_animation"));
  QCOMPARE(QFileInfo(m_host->opened).fileName(), QString("combined.bvh"));
  QString error = BVH::checkFile(m_host->opened).error;
  QVERIFY2(error.isEmpty(), qPrintable(error));
  BVH bvh;
  Animation combined(&bvh, m_host->opened);
  QCOMPARE(combined.getNumberOfFrames(), combine["frames"].toInt());

  // again: a new name; a .bvh file in the work folder as a clip, save_as, parts, seconds and switches
  answer = run(R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["combine"].toObject()["saved_as"].toString(), QString("combined_2.bvh"));
  answer = run(R"({"command":"combine_motion","base":"combined.bvh","top":"m2m-head-nod","parts":["head","head"],"seconds":3,"shorter":"hold","blend_frames":0,"start_pose":false,"save_as":"nod.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["combine"].toObject()["base"].toObject()["file"].toString(), QString("combined.bvh"));
  QCOMPARE(answer["combine"].toObject()["frames"].toInt(), 90);
  QCOMPARE(answer["combine"].toObject()["steps"].toArray(), QJsonArray());
  QVERIFY(answer["combine"].toObject()["from_top"].toArray().contains("mHead"));
  QVERIFY(!answer["combine"].toObject()["from_top"].toArray().contains("mShoulderLeft"));
  QVERIFY(QFileInfo::exists(work + "/nod.bvh"));
}

void ControlTest::combineMotionRefusesBadRequests()
{
  QTemporaryDir root, nothing;
  QVERIFY(root.isValid() && nothing.isValid());
  const QString work = root.filePath("work");
  QVERIFY(QDir().mkpath(work));
  m_api->setWorkFolder(work);
  m_api->setLibraryFolder(QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library"));
  m_api->setReferenceFolder(nothing.path());
  QVERIFY(QFile::copy(PINGLYMOTION_TEST_SOURCE "/retargetsmpl/smpl22_momask.bvh", work + "/other.bvh"));
  QFile junk(work + "/junk.bvh");
  QVERIFY(junk.open(QIODevice::WriteOnly));
  junk.write("not a bvh file");
  junk.close();
  QFile taken(work + "/taken.bvh");
  QVERIFY(taken.open(QIODevice::WriteOnly));
  taken.write("keep me");
  taken.close();
  m_animation->setDirty(false);
  const QStringList before = QDir(work).entryList(QDir::Files);

  const struct { const char* request; const char* says; } cases[] = {
    {R"({"command":"combine_motion"})", "needs \"base\""},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle"})", "needs \"top\""},
    {R"({"command":"combine_motion","base":7,"top":"m2m-greeting"})", "needs \"base\""},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","speed":2})", "unknown option"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","parts":["tail"]})", "Unknown body part"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","parts":[]})", "list of body parts"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","parts":"arms"})", "list of body parts"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","length":"short"})", "base, top or longest"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","length":"top","seconds":2})", "not both"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","seconds":100})", "\"seconds\""},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","seconds":"2"})", "\"seconds\""},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","shorter":"cut"})", "loop or hold"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","blend_frames":2.5})", "whole number"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","blend_frames":61})", "whole number"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","foot_lock":"yes"})", "true or false"},
    {R"({"command":"combine_motion","base":"no-such-clip","top":"m2m-greeting"})", "No reference clip"},
    {R"({"command":"combine_motion","base":"/etc/passwd","top":"m2m-greeting"})", "No reference clip"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"missing.bvh"})", "No such file"},
    {R"({"command":"combine_motion","base":"../x.bvh","top":"m2m-greeting"})", "PinglyMotion folder"},
    {R"({"command":"combine_motion","base":"/etc/x.bvh","top":"m2m-greeting"})", "PinglyMotion folder"},
    {R"({"command":"combine_motion","base":"junk.bvh","top":"m2m-greeting"})", "not a BVH file"},
    {R"({"command":"combine_motion","base":"other.bvh","top":"m2m-greeting"})", "not on the Second Life skeleton"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","save_as":"taken.bvh"})", "already exists"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","save_as":"x.anim"})", "ending in .bvh"},
    {R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting","save_as":"../x.bvh"})", "PinglyMotion folder"},
  };
  for (const auto& c : cases)
  {
    const QJsonObject answer = run(c.request);
    QVERIFY2(!answer["ok"].toBool(), c.request);
    QVERIFY2(answer["error"].toString().contains(c.says), qPrintable(QString(c.request) + " -> " + answer["error"].toString()));
  }
  // unsaved changes: nothing is written or opened
  m_animation->setDirty(true);
  QJsonObject answer = run(R"({"command":"combine_motion","base":"m2m-sitting-idle","top":"m2m-greeting"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().contains("unsaved changes"));
  QCOMPARE(QDir(work).entryList(QDir::Files), before);
  QVERIFY(m_host->opened.isEmpty());
  QFile kept(work + "/taken.bvh");
  QVERIFY(kept.open(QIODevice::ReadOnly));
  QCOMPARE(kept.readAll(), QByteArray("keep me"));
}

// text to motion part 2: find_reference with a sentence (src/motionsearch.*) on the real library
void ControlTest::findReferenceBySentence()
{
  QTemporaryDir nothing;
  m_api->setLibraryFolder(QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library"));
  m_api->setReferenceFolder(nothing.path());

  QJsonObject answer = run(R"({"command":"find_reference","sentence":"sitter og vinker med høyre hånd"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray phrases = answer["phrases"].toArray();
  QCOMPARE(phrases.size(), 2);
  QCOMPARE(phrases[0].toObject()["action"].toString(), QString("sit"));
  QCOMPARE(phrases[0].toObject()["role"].toString(), QString("body"));
  QCOMPARE(phrases[1].toObject()["role"].toString(), QString("arms"));
  QCOMPARE(phrases[1].toObject()["side"].toString(), QString("right"));
  QCOMPARE(phrases[0].toObject()["hits"].toArray().size(), 5);
  const QJsonObject first = phrases[0].toObject()["hits"].toArray()[0].toObject();
  QCOMPARE(first["id"].toString(), QString("m2m-sitting-idle"));
  QVERIFY(first["score"].toInt() > 0);
  QVERIFY(first["loadable"].toBool());
  QVERIFY(first.contains("licence") && first.contains("use"));
  QCOMPARE(answer["whole"].toArray().size(), 0);
  const QJsonObject suggestion = answer["suggestion"].toObject();
  QCOMPARE(suggestion["command"].toString(), QString("combine_motion"));
  QCOMPARE(suggestion["base"].toString(), QString("m2m-sitting-idle"));
  QCOMPARE(suggestion["top"].toString(), QString("m2m-greeting"));
  QCOMPARE(suggestion["parts"].toArray(), QJsonArray({"right_arm"}));
  QVERIFY(answer["note"].toString().contains("clear licence"));
  QVERIFY(answer["library_clips"].toInt() > 500);

  // a clip with every action: load it; limit per phrase; a card on request
  answer = run(R"({"command":"find_reference","sentence":"sits and talks","limit":2,"card":true})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["whole"].toArray()[0].toObject()["id"].toString(), QString("m2m-sitting-talking"));
  QCOMPARE(answer["suggestion"].toObject()["command"].toString(), QString("load_reference"));
  QCOMPARE(answer["suggestion"].toObject()["id"].toString(), QString("m2m-sitting-talking"));
  QCOMPARE(answer["phrases"].toArray()[1].toObject()["hits"].toArray().size(), 2);
  QVERIFY(answer["whole"].toArray()[0].toObject()["card"].toString().startsWith("Steps:"));

  // one action: the best clip; nothing understood: a note, no suggestion
  answer = run(R"({"command":"find_reference","sentence":"løper fort"})");
  QCOMPARE(answer["suggestion"].toObject()["id"].toString(), QString("m2m-sprint"));
  answer = run(R"({"command":"find_reference","sentence":"juggles oranges"})");
  QVERIFY(answer["ok"].toBool());
  QVERIFY(!answer.contains("suggestion"));
  QVERIFY(answer["note"].toString().contains("No action word"));
  QCOMPARE(answer["phrases"].toArray()[0].toObject()["not_understood"].toArray(), QJsonArray({"juggles", "oranges"}));

  // face and hands from the sentence: extras with set_face and set_hand on frame 2, which the program accepts
  answer = run(R"({"command":"find_reference","sentence":"smiler og vinker"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["phrases"].toArray().size(), 1);
  QCOMPARE(answer["phrases"].toArray()[0].toObject()["face"].toArray(), QJsonArray({"smile"}));
  QCOMPARE(answer["suggestion"].toObject()["command"].toString(), QString("load_reference"));
  QCOMPARE(answer["suggestion"].toObject()["hands"].toString(), QString("still"));   // living hands would cover the hand
  QJsonArray extras = answer["extras"].toArray();
  QCOMPARE(extras.size(), 2);
  QCOMPARE(extras[0].toObject()["command"].toString(), QString("set_face"));
  QCOMPARE(extras[0].toObject()["expression"].toArray(), QJsonArray({"smile"}));
  QCOMPARE(extras[0].toObject()["frame"].toInt(), 2);
  QCOMPARE(extras[1].toObject()["command"].toString(), QString("set_hand"));
  QCOMPARE(extras[1].toObject()["hand"].toString(), QString("right"));
  QCOMPARE(extras[1].toObject()["spread"].toInt(), 12);
  QVERIFY(answer["note"].toString().contains("extras"));
  for (const QJsonValue& extra : extras)
  {
    QJsonObject command = extra.toObject();
    command.remove("why");
    const QJsonObject done = run(QJsonDocument(command).toJson(QJsonDocument::Compact).constData());
    QVERIFY2(done["ok"].toBool(), qPrintable(done["error"].toString()));
  }
  const QJsonObject pose = run(R"({"command":"describe_pose","frame":2})");
  QCOMPARE(pose["face"].toObject()["mouth"].toObject()["expression"].toString(), QString("smile"));

  // a combine_motion suggestion keeps its own form; the left hand waves, the figure laughs
  answer = run(R"({"command":"find_reference","sentence":"sitter og vinker med venstre hånd og ler"})");
  QCOMPARE(answer["suggestion"].toObject()["command"].toString(), QString("combine_motion"));
  QVERIFY(!answer["suggestion"].toObject().contains("hands"));
  extras = answer["extras"].toArray();
  QCOMPARE(extras[0].toObject()["expression"].toArray(), QJsonArray({"big_smile"}));
  QCOMPARE(extras[1].toObject()["hand"].toString(), QString("left"));
  // every hand word gives a set_hand the program accepts
  for (const char* sentence : {"klapper", "peker", "tommel opp", "knyttet neve", "ok-tegn", "horns", "v-tegn", "drikker"})
  {
    const QJsonObject found = run(QJsonDocument(QJsonObject{{"command", "find_reference"}, {"sentence", sentence}}).toJson(QJsonDocument::Compact).constData());
    const QJsonArray steps = found["extras"].toArray();
    QVERIFY2(steps.size() == 1, sentence);
    QJsonObject command = steps[0].toObject();
    command.remove("why");
    const QJsonObject done = run(QJsonDocument(command).toJson(QJsonDocument::Compact).constData());
    QVERIFY2(done["ok"].toBool(), qPrintable(QString(sentence) + ": " + done["error"].toString()));
  }
  QVERIFY(!run(R"({"command":"find_reference","sentence":"sits and nods"})").contains("extras"));

  // refused
  const struct { const char* request; const char* says; } cases[] = {
    {R"({"command":"find_reference","sentence":"sits","text":"sit"})", "cannot be used with"},
    {R"({"command":"find_reference","sentence":"sits","tags":["sit"]})", "cannot be used with"},
    {R"({"command":"find_reference","sentence":"sits","max_seconds":3})", "cannot be used with"},
    {R"({"command":"find_reference","sentence":7})", "must be text"},
    {R"({"command":"find_reference","sentence":"   "})", "must be text"},
    {R"({"command":"find_reference","sentence":"sits","limit":0})", "limit"},
  };
  for (const auto& c : cases)
  {
    const QJsonObject refused = run(c.request);
    QVERIFY2(!refused["ok"].toBool(), c.request);
    QVERIFY2(refused["error"].toString().contains(c.says), qPrintable(QString(c.request) + " -> " + refused["error"].toString()));
  }
  const QByteArray tooLong = QString(R"({"command":"find_reference","sentence":"%1"})").arg(QString(201, 'a')).toUtf8();
  QVERIFY(!run(tooLong.constData())["ok"].toBool());
}

void ControlTest::importMotionReadsAUserFolder()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString work = root.filePath("work");
  const QString added = root.filePath("kimodo out");
  const QString other = root.filePath("other");
  QVERIFY(QDir().mkpath(work) && QDir().mkpath(added) && QDir().mkpath(other));
  m_api->setWorkFolder(work);
  QVERIFY(QFile::copy(PINGLYMOTION_TEST_SOURCE "/retargetsoma/soma77_kimodo.bvh", added + "/walk.bvh"));
  QVERIFY(QFile::copy(PINGLYMOTION_TEST_SOURCE "/retargetsoma/soma77_kimodo.bvh", other + "/walk.bvh"));
  m_animation->setDirty(false);

  // a folder the user did not add is refused, and nothing is written
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "import_motion"}, {"path", other + "/walk.bvh"}});
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(QDir(work).entryList(QDir::Files).isEmpty());

  // once the user added it in the AI Assistant window, the file is read there and the result lands in the work folder
  m_api->setAiReadFolders(QStringList{added});
  answer = m_api->execute(QJsonObject{{"command", "import_motion"}, {"path", added + "/walk.bvh"}, {"in_place", true}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject import = answer["import"].toObject();
  QVERIFY2(import["skeleton"].toString().contains("SOMA 77"), qPrintable(import["skeleton"].toString()));
  QVERIFY(import["left_out_count"].toInt() > 0);
  QCOMPARE(import["left_out"].toArray().size(), qMin(import["left_out_count"].toInt(), 40));
  QCOMPARE(import["steps"].toArray(), QJsonArray({"resample", "foot_lock", "in_place", "start_pose", "floor"}));
  QCOMPARE(QFileInfo(m_host->opened).absolutePath(), QFileInfo(work).canonicalFilePath());
  QCOMPARE(QDir(added).entryList(QDir::Files), QStringList{"walk.bvh"});
  // still nothing from the other folder
  answer = m_api->execute(QJsonObject{{"command", "import_motion"}, {"path", other + "/walk.bvh"}});
  QVERIFY(!answer["ok"].toBool());
}

// issue #8: new_animation and open_file do not throw away unsaved work
void ControlTest::unsavedChangesAreKept()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  QFile file(dir.filePath("a.bvh"));
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.close();

  QVERIFY(run(R"({"command":"set_pose","frame":5,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());
  QVERIFY(m_animation->dirty());
  QJsonObject answer = run(R"({"command":"new_animation"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().contains("unsaved"));
  QVERIFY(!run(R"({"command":"open_file","path":"a.bvh"})")["ok"].toBool());
  QVERIFY(m_host->opened.isEmpty());
  QVERIFY(m_animation->dirty());

  QVERIFY(run(R"({"command":"save_file","path":"saved.bvh"})")["ok"].toBool());
  QVERIFY(run(R"({"command":"new_animation"})")["ok"].toBool());
  QVERIFY(run(R"({"command":"open_file","path":"a.bvh"})")["ok"].toBool());
}

void ControlTest::screenshotIsPng()
{
  const QJsonObject answer = run(R"({"command":"screenshot","width":320})");
  QVERIFY(answer["ok"].toBool());
  QImage image;
  QVERIFY(image.loadFromData(QByteArray::fromBase64(answer["png_base64"].toString().toLatin1()), "PNG"));
  QCOMPARE(image.width(), 320);
  QCOMPARE(image.height(), 240);
  QVERIFY(!run(R"({"command":"screenshot","width":50})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"screenshot","width":99999})")["ok"].toBool());
}

// readable screenshots (job C of docs/archive/AI_HELP_PLAN.md)
static QImage decodePng(const QJsonObject& answer)
{
  return QImage::fromData(QByteArray::fromBase64(answer["png_base64"].toString().toLatin1()), "PNG");
}

void ControlTest::screenshotWithoutOptionsIsUnchanged()
{
  const QJsonObject answer = run(R"({"command":"screenshot","width":320})");
  QVERIFY(answer["ok"].toBool());
  // exactly the host's picture as PNG, as before the options existed
  QImage expected(320, 240, QImage::Format_RGB32);
  expected.fill(QColor(128, 128, 128));
  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  expected.save(&buffer, "PNG");
  QCOMPARE(answer["png_base64"].toString(), QString::fromLatin1(png.toBase64()));
  QCOMPARE(answer.keys(), (QStringList{"height", "mime_type", "ok", "png_base64", "width"}));
  QCOMPARE(answer["width"].toInt(), 320);
  // and the 3D view got no request
  QVERIFY(m_host->requests.isEmpty());
}

void ControlTest::screenshotViewsMakeAGrid()
{
  const QJsonObject answer = run(R"({"command":"screenshot","width":200,"views":["front","left","back","right"]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["width"].toInt(), 400);
  QCOMPARE(answer["height"].toInt(), 300);
  const QImage image = decodePng(answer);
  QCOMPARE(image.size(), QSize(400, 300));
  QCOMPARE(answer["columns"].toInt(), 2);
  QCOMPARE(answer["rows"].toInt(), 2);
  const QJsonArray cells = answer["cells"].toArray();
  QCOMPARE(cells.size(), 4);
  const QStringList order = {"front", "left", "back", "right"};
  for (int i = 0; i < 4; i++)
  {
    QCOMPARE(cells[i].toObject()["view"].toString(), order[i]);
    QCOMPARE(cells[i].toObject()["row"].toInt(), i / 2 + 1);
    QCOMPARE(cells[i].toObject()["column"].toInt(), i % 2 + 1);
  }
  // each picture was taken from its own side
  QCOMPARE(m_host->requests.size(), 4);
  const QList<float> angles = {0.0f, 270.0f, 180.0f, 90.0f};
  for (int i = 0; i < 4; i++)
  {
    QVERIFY(m_host->requests[i].overrideCamera);
    QCOMPARE(m_host->requests[i].angle, angles[i]);
  }

  // the default cell width with views is 400; 3 views give 2 columns, 2 rows
  const QJsonObject three = run(R"({"command":"screenshot","views":["front","left","three_quarter"]})");
  QVERIFY(three["ok"].toBool());
  QCOMPARE(decodePng(three).size(), QSize(800, 600));
  QCOMPARE(three["cells"].toArray().size(), 3);
}

void ControlTest::screenshotFramesMakeAStrip()
{
  m_animation->setFrameTime(1.0 / 30.0);
  const QJsonObject answer = run(R"({"command":"screenshot","width":100,"frames":[2,5,10,20,30]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["columns"].toInt(), 4);
  QCOMPARE(answer["rows"].toInt(), 2);
  QCOMPARE(decodePng(answer).size(), QSize(400, 150));
  const QJsonArray cells = answer["cells"].toArray();
  QCOMPARE(cells.size(), 5);
  const QList<int> frames = {2, 5, 10, 20, 30};
  for (int i = 0; i < 5; i++)
  {
    QCOMPARE(cells[i].toObject()["frame"].toInt(), frames[i]);
    QCOMPARE(cells[i].toObject()["seconds"].toDouble(), std::round((frames[i] - 1) / 30.0 * 100.0) / 100.0);
  }

  // frames and views together: one row per frame, one column per view
  const QJsonObject both = run(R"({"command":"screenshot","width":100,"frames":[2,9],"views":["front","back","left"]})");
  QVERIFY(both["ok"].toBool());
  QCOMPARE(decodePng(both).size(), QSize(300, 150));
  QCOMPARE(both["cells"].toArray()[4].toObject()["view"].toString(), QString("back"));
  QCOMPARE(both["cells"].toArray()[4].toObject()["frame"].toInt(), 9);
}

void ControlTest::screenshotLeavesCameraAndFrame()
{
  QVERIFY(run(R"({"command":"set_camera","angle":33,"height":20,"distance":150})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_frame","frame":7})")["ok"].toBool());
  const QJsonObject before = run(R"({"command":"state"})");
  for (const char* request : {R"({"command":"screenshot","width":100,"views":["back","left"],"labels":true})",
                              R"({"command":"screenshot","width":100,"frames":[2,12,30],"trail":true})",
                              R"({"command":"screenshot","width":100,"markers":false})",
                              R"({"command":"screenshot","width":100,"frames":[99]})"})
  {
    run(request);
    QCOMPARE(run(R"({"command":"state"})"), before);
    QCOMPARE(m_animation->getFrame(), 6);
  }
}

// the figure's left joints in the left colour: on the right of a front picture
// (the figure faces the camera) and on the left of a back picture
static double meanX(const QImage& image, const QColor& color)
{
  double sum = 0.0;
  int count = 0;
  for (int y = 0; y < image.height(); y++)
    for (int x = 0; x < image.width(); x++)
      if (image.pixelColor(x, y) == color) { sum += x; count++; }
  return count ? sum / count : -1.0;
}

void ControlTest::screenshotLabelsShowTheFiguresSides()
{
  // a T-pose: the arms straight out to the sides
  QVERIFY(run(R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,-80],"rShldr":[0,0,-80]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_frame","frame":2})")["ok"].toBool());
  const QColor left = ScreenshotSheet::colorOf(ScreenshotSheet::Side::Left);
  const QColor right = ScreenshotSheet::colorOf(ScreenshotSheet::Side::Right);
  QVERIFY(left != right);
  QCOMPARE(ScreenshotSheet::sideOf("lHand"), ScreenshotSheet::Side::Left);
  QCOMPARE(ScreenshotSheet::sideOf("rFoot"), ScreenshotSheet::Side::Right);
  QCOMPARE(ScreenshotSheet::sideOf("hip"), ScreenshotSheet::Side::Middle);

  const QJsonObject answer = run(R"({"command":"screenshot","width":400,"views":["front","back"],"labels":true})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(answer["legend"].toString().contains("left"));
  QVERIFY(!answer.contains("note"));
  const QImage sheet = decodePng(answer).convertToFormat(QImage::Format_RGB32);
  const QImage front = sheet.copy(0, 0, 400, 300), back = sheet.copy(400, 0, 400, 300);

  const double frontLeft = meanX(front, left), frontRight = meanX(front, right);
  const double backLeft = meanX(back, left), backRight = meanX(back, right);
  QVERIFY(frontLeft >= 0 && frontRight >= 0 && backLeft >= 0 && backRight >= 0);
  QVERIFY2(frontLeft > 200 && frontRight < 200, qPrintable(QString("front: left %1, right %2").arg(frontLeft).arg(frontRight)));
  QVERIFY2(backLeft < 200 && backRight > 200, qPrintable(QString("back: left %1, right %2").arg(backLeft).arg(backRight)));

  // labels on the plain single picture keep its size
  const QJsonObject single = run(R"({"command":"screenshot","width":320,"labels":true})");
  QVERIFY(single["ok"].toBool());
  QCOMPARE(decodePng(single).size(), QSize(320, 240));
  QCOMPARE(m_host->requests.last().overrideCamera, false);
}

void ControlTest::screenshotTrailAndMarkers()
{
  QVERIFY(run(R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,-80]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_pose","frame":30,"joints":{"lShldr":[0,0,60]}})")["ok"].toBool());
  m_host->requests.clear();
  const QJsonObject answer = run(R"({"command":"screenshot","width":200,"trail":true,"markers":false})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // 29 sampled frames (2 to 30) and the picture itself, all without markers
  QCOMPARE(m_host->requests.size(), 30);
  for (const ScreenshotSheet::Request& request : m_host->requests) QVERIFY(request.hideMarkers);
  const QImage image = decodePng(answer).convertToFormat(QImage::Format_RGB32);
  QVERIFY(meanX(image, ScreenshotSheet::colorOf(ScreenshotSheet::Side::Left)) >= 0);
  QVERIFY(meanX(image, ScreenshotSheet::colorOf(ScreenshotSheet::Side::Right)) >= 0);

  m_host->requests.clear();
  QVERIFY(run(R"({"command":"screenshot","width":200,"markers":true})")["ok"].toBool());
  QCOMPARE(m_host->requests.size(), 1);
  QVERIFY(!m_host->requests.first().hideMarkers);
}

void ControlTest::screenshotRefusesBadOptions()
{
  const int before = m_host->shots;
  for (const char* request : {
         R"({"command":"screenshot","views":["front","back","left","right","front","back","left"]})",
         R"({"command":"screenshot","views":["top"]})",
         R"({"command":"screenshot","views":[]})",
         R"({"command":"screenshot","views":"front"})",
         R"({"command":"screenshot","frames":[1,2,3,4,5,6,7,8,9,10,11,12,13]})",
         R"({"command":"screenshot","frames":[0]})",
         R"({"command":"screenshot","frames":[31]})",
         R"({"command":"screenshot","frames":[2.5]})",
         R"({"command":"screenshot","labels":"yes"})",
         R"({"command":"screenshot","markers":0})",
         R"({"command":"screenshot","width":2000,"views":["front","back","left","right","front"]})",
       })
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY2(!answer["error"].toString().isEmpty(), request);
  }
  QCOMPARE(m_host->shots, before);
}

void ControlTest::playAndStop()
{
  QVERIFY(run(R"({"command":"play"})")["ok"].toBool());
  QVERIFY(m_host->isPlaying);
  QVERIFY(run(R"({"command":"state"})")["playing"].toBool());
  QVERIFY(run(R"({"command":"stop"})")["ok"].toBool());
  QVERIFY(!m_host->isPlaying);
}

// ------------------------------------------------------------ server

// sends raw bytes to the server and returns everything it answers
QByteArray ControlTest::exchange(const QByteArray& raw)
{
  QTcpSocket socket;
  QByteArray answer;
  QEventLoop loop;
  connect(&socket, &QTcpSocket::readyRead, [&]() { answer += socket.readAll(); });
  connect(&socket, &QTcpSocket::disconnected, &loop, &QEventLoop::quit);
  connect(&socket, &QTcpSocket::connected, [&]() { socket.write(raw); });
  // only a safety net, so a busy machine has time to answer: an answer ends the wait at once. It stays
  // well under the server's 15 seconds for a connection, so a server that waits for a body that never
  // comes gives no answer here (serverChecksKeyBeforeBody)
  QTimer::singleShot(10000, &loop, &QEventLoop::quit);
  socket.connectToHost(QHostAddress::LocalHost, m_server->port());
  loop.exec();
  answer += socket.readAll();
  return answer;
}

QByteArray ControlTest::post(const QByteArray& body, const QByteArray& extraHeaders, bool withKey)
{
  QByteArray request = "POST /api HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n";
  if (withKey) request += "Authorization: Bearer " + m_server->token().toLatin1() + "\r\n";
  request += extraHeaders;
  request += "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
  return exchange(request);
}

static int statusOf(const QByteArray& response)
{
  return response.mid(9, 3).toInt();
}

static QJsonObject bodyOf(const QByteArray& response)
{
  return QJsonDocument::fromJson(response.mid(response.indexOf("\r\n\r\n") + 4)).object();
}

void ControlTest::serverAnswersWithKey()
{
  const QByteArray response = post(R"({"command":"state"})");
  QCOMPARE(statusOf(response), 200);
  QVERIFY(bodyOf(response)["ok"].toBool());
  QCOMPARE(bodyOf(response)["frames"].toInt(), 30);

  const QByteArray commands = exchange("GET /api/commands HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port())
                                       + "\r\nAuthorization: Bearer " + m_server->token().toLatin1() + "\r\n\r\n");
  QCOMPARE(statusOf(commands), 200);
  QVERIFY(bodyOf(commands)["commands"].toArray().size() >= 15);

  // a pose over the connection reaches the animation
  QCOMPARE(statusOf(post(R"({"command":"set_pose","frame":3,"joints":{"lShin":[30,0,0]}})")), 200);
  BVHNode* shin = findNodeOrNull(m_animation, "lShin");
  QVERIFY(shin);
  QVERIFY(shin->isKeyframe(2));
}

// issue #15: the client can check that it talks to PinglyMotion before it sends the key
void ControlTest::serverProvesItKnowsTheKey()
{
  const QByteArray nonce = "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff";
  const QByteArray hostLine = "Host: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n";
  QByteArray response = exchange("GET /api/hello?nonce=" + nonce + " HTTP/1.1\r\n" + hostLine + "\r\n");
  QCOMPARE(statusOf(response), 200);
  const QByteArray expected = QMessageAuthenticationCode::hash("pinglymotion-hello:" + nonce, m_server->token().toLatin1(), QCryptographicHash::Sha256).toHex();
  QCOMPARE(bodyOf(response)["proof"].toString().toLatin1(), expected);
  QVERIFY(!bodyOf(response).contains("token"));
  QVERIFY(!response.contains(m_server->token().toLatin1()));

  // the answer depends on the nonce
  const QByteArray other = QByteArray(64, 'a');
  QVERIFY(bodyOf(exchange("GET /api/hello?nonce=" + other + " HTTP/1.1\r\n" + hostLine + "\r\n"))["proof"].toString().toLatin1() != expected);

  // bad nonces, web pages and wrong Host are refused
  QCOMPARE(statusOf(exchange("GET /api/hello?nonce=abc HTTP/1.1\r\n" + hostLine + "\r\n")), 400);
  QCOMPARE(statusOf(exchange("GET /api/hello?nonce=" + QByteArray(64, 'G') + " HTTP/1.1\r\n" + hostLine + "\r\n")), 400);
  QCOMPARE(statusOf(exchange("GET /api/hello?nonce=" + nonce + " HTTP/1.1\r\n" + hostLine + "Origin: https://evil.example\r\n\r\n")), 403);
  QCOMPARE(statusOf(exchange("GET /api/hello?nonce=" + nonce + " HTTP/1.1\r\nHost: evil.example\r\n\r\n")), 403);
  // other paths still need the key
  QCOMPARE(statusOf(exchange("GET /api/commands HTTP/1.1\r\n" + hostLine + "\r\n")), 401);
}

void ControlTest::serverRefusesWithoutKey()
{
  QCOMPARE(statusOf(post(R"({"command":"state"})", QByteArray(), false)), 401);
  QCOMPARE(statusOf(post(R"({"command":"state"})", "Authorization: Bearer wrong\r\n", false)), 401);
  QCOMPARE(statusOf(post(R"({"command":"set_pose","frame":3,"joints":{"lShin":[30,0,0]}})", QByteArray(), false)), 401);
  BVHNode* shin = findNodeOrNull(m_animation, "lShin");
  QVERIFY(shin);
  QVERIFY(!shin->isKeyframe(2));
}

void ControlTest::serverRefusesWebPages()
{
  // a web page in a browser always sends Origin; even with the right key it is refused
  QCOMPARE(statusOf(post(R"({"command":"state"})", "Origin: https://example.com\r\n")), 403);
  // simple requests (an image, a link, a form) may come without Origin, but browsers
  // add Sec-Fetch-* headers to them; each one alone is refused, any spelling
  QCOMPARE(statusOf(post(R"({"command":"state"})", "Sec-Fetch-Site: cross-site\r\n")), 403);
  QCOMPARE(statusOf(post(R"({"command":"state"})", "Sec-Fetch-Mode: no-cors\r\n")), 403);
  QCOMPARE(statusOf(post(R"({"command":"state"})", "sec-fetch-dest: image\r\n")), 403);
  // also before the key: the hello answer is not given to a web page
  const QByteArray hostLine = "Host: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n";
  QCOMPARE(statusOf(exchange("GET /api/hello?nonce=" + QByteArray(32, 'a') + " HTTP/1.1\r\n" + hostLine + "Sec-Fetch-Site: same-site\r\n\r\n")), 403);
  // a normal client without these headers still works
  QCOMPARE(statusOf(post(R"({"command":"state"})")), 200);
}

void ControlTest::serverRefusesWrongHost()
{
  // DNS rebinding: a web address that points to 127.0.0.1 has another Host header
  const QByteArray body = R"({"command":"state"})";
  const QByteArray request = "POST /api HTTP/1.1\r\nHost: evil.example.com:" + QByteArray::number(m_server->port())
      + "\r\nAuthorization: Bearer " + m_server->token().toLatin1() + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
  QCOMPARE(statusOf(exchange(request)), 403);
}

void ControlTest::serverRefusesBadRequests()
{
  QCOMPARE(statusOf(post("not json")), 400);
  QCOMPARE(statusOf(post("[1,2,3]")), 400);

  const QByteArray host = "Host: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n";
  const QByteArray key = "Authorization: Bearer " + m_server->token().toLatin1() + "\r\n";
  QCOMPARE(statusOf(exchange("POST /other HTTP/1.1\r\n" + host + key + "Content-Length: 2\r\n\r\n{}")), 404);
  QCOMPARE(statusOf(exchange("GET /api HTTP/1.1\r\n" + host + key + "\r\n")), 404);
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + key + "Content-Length: 99999999\r\n\r\n")), 413);
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + key + "Content-Length: abc\r\n\r\n")), 400);
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + key + "Content-Length: -5\r\n\r\n")), 400);
  QCOMPARE(statusOf(exchange(QByteArray(20000, 'a'))), 413);

  // the server still works afterwards
  QCOMPARE(statusOf(post(R"({"command":"state"})")), 200);
}

// issue #10: without the key the answer comes after the headers, before any body
void ControlTest::serverChecksKeyBeforeBody()
{
  const QByteArray host = "Host: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n";
  const QByteArray key = "Authorization: Bearer " + m_server->token().toLatin1() + "\r\n";

  // headers promise a body that never comes: refused at once, not after the timeout (a server that
  // waited for the body would give exchange() no answer at all, so the status would be 0)
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + "Content-Length: 60000\r\n\r\n")), 401);
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + "Authorization: Bearer wrong\r\nContent-Length: 60000\r\n\r\n")), 401);
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\nHost: evil.example\r\nContent-Length: 60000\r\n\r\n")), 403);

  // with the key the body limit is 64 KB
  const QByteArray big = "{\"command\":\"state\",\"x\":\"" + QByteArray(70 * 1024, 'a') + "\"}";
  const QByteArray refused = exchange("POST /api HTTP/1.1\r\n" + host + key + "Content-Length: " + QByteArray::number(big.size()) + "\r\n\r\n" + big);
  QCOMPARE(statusOf(refused), 413);
  // the answer names the fixed limit, the size and the way around it for many Script Lab scripts (Anafin HUD test)
  QCOMPARE(bodyOf(refused)["ok"].toBool(true), false);
  QCOMPARE(bodyOf(refused)["error"].toString(),
           QString("Request too large: the body may be at most 65536 bytes (64 KB), a fixed safety limit. This one is %1 bytes."
                   " For many or long Script Lab scripts, put them in a folder and use lab_watch"
                   " (linkset: true runs the folder as one object with several scripts) instead of lsl_run.").arg(big.size()));
  const QByteArray pose = "{\"command\":\"state\",\"x\":\"" + QByteArray(30 * 1024, 'a') + "\"}";
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\n" + host + key + "Content-Length: " + QByteArray::number(pose.size()) + "\r\n\r\n" + pose)), 200);
}

// issue #10: at most 8 connections at a time; the server works again when they close
void ControlTest::serverLimitsConnections()
{
  QList<QTcpSocket*> idle;
  for (int i = 0; i < 8; i++)
  {
    QTcpSocket* socket = new QTcpSocket(this);
    socket->connectToHost(QHostAddress::LocalHost, m_server->port());
    QVERIFY(socket->waitForConnected(2000));
    idle.append(socket);
  }
  QTRY_COMPARE_WITH_TIMEOUT(statusOf(post(R"({"command":"state"})")), 503, 10000);

  for (QTcpSocket* socket : idle)
  {
    socket->abort();
    delete socket;
  }
  QTRY_COMPARE_WITH_TIMEOUT(statusOf(post(R"({"command":"state"})")), 200, 10000);
}

// The refusal must reach a client whose request is already waiting when the server accepts it.
// The server used to answer and close without reading that request; closing a socket with
// unread data sends a reset, and on Windows a reset throws away the answer the client had
// already received, so the client saw no answer at all (the Windows `control` test failed
// now and then in serverLimitsConnections with status 0 instead of 503).
void ControlTest::serverRefusalReachesAClientThatSentFirst()
{
  // the test does not return to the event loop until the request is sent, so the server
  // accepts all nine connections only after the ninth one's request has arrived
  QList<QTcpSocket*> idle;
  auto closeIdle = qScopeGuard([&]() { qDeleteAll(idle); });
  for (int i = 0; i < 8; i++)
  {
    QTcpSocket* socket = new QTcpSocket();
    idle.append(socket);
    socket->connectToHost(QHostAddress::LocalHost, m_server->port());
    QVERIFY(socket->waitForConnected(2000));
  }
  const QByteArray body = R"({"command":"state"})";
  QTcpSocket socket;
  socket.connectToHost(QHostAddress::LocalHost, m_server->port());
  QVERIFY(socket.waitForConnected(2000));
  socket.write("POST /api HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\nAuthorization: Bearer " +
               m_server->token().toLatin1() + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
  QVERIFY(socket.waitForBytesWritten(2000));

  QByteArray answer;
  connect(&socket, &QTcpSocket::readyRead, this, [&]() { answer += socket.readAll(); });
  QTRY_COMPARE_WITH_TIMEOUT(socket.state(), QAbstractSocket::UnconnectedState, 10000);
  answer += socket.readAll();
  QCOMPARE(statusOf(answer), 503);
  QCOMPARE(socket.error(), QAbstractSocket::RemoteHostClosedError);

#ifdef Q_OS_UNIX
  // Linux keeps an answer that arrived before a reset, so the check above passes there even with
  // the bug; a plain socket shows how the connection ended: an orderly end reads as 0 bytes, a
  // reset as ECONNRESET
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  QVERIFY(fd >= 0);
  auto closeFd = qScopeGuard([fd]() { ::close(fd); });
  sockaddr_in address {};
  address.sin_family = AF_INET;
  address.sin_port = htons(m_server->port());
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  QCOMPARE(::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)), 0);
  const QByteArray request = "POST /api HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\nAuthorization: Bearer " +
                             m_server->token().toLatin1() + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
  QCOMPARE(::send(fd, request.constData(), request.size(), 0), ssize_t(request.size()));

  QByteArray rawAnswer;
  int endErrno = -1;   // stays -1 while the connection is open, 0 for an orderly end
  QDeadlineTimer deadline(10000);   // only a safety net: the server ends the connection at once
  while (endErrno < 0 && !deadline.hasExpired())
  {
    QCoreApplication::processEvents();
    pollfd waiting { fd, POLLIN, 0 };
    if (::poll(&waiting, 1, 10) <= 0) continue;
    char chunk[4096];
    const ssize_t got = ::recv(fd, chunk, sizeof(chunk), 0);
    if (got > 0) rawAnswer.append(chunk, got);
    else endErrno = got == 0 ? 0 : errno;
  }
  QCOMPARE(statusOf(rawAnswer), 503);
  QVERIFY2(endErrno == 0, endErrno == ECONNRESET ? "the server reset the connection" : qPrintable(QString::number(endErrno)));
#endif
}

// issue 249: a connection must send its whole request header within 2 seconds; the key then
// gives it the longer time for the body. The waits below end as soon as the server acts, and their
// limits stay under the 15 seconds after which the server closes any connection, so a busy machine
// cannot fail the test while a server without the 2-second rule still does.
void ControlTest::serverClosesConnectionsWithoutKeyQuickly()
{
  const auto silent = [this]()
  {
    auto* socket = new QTcpSocket(this);
    socket->connectToHost(QHostAddress::LocalHost, m_server->port());
    return socket;
  };

  // a silent connection is closed by the server after about 2 seconds, not 15
  {
    std::unique_ptr<QTcpSocket> socket(silent());
    QVERIFY(socket->waitForConnected(10000));
    QElapsedTimer timer;   // a timer never fires early, however busy the machine is
    timer.start();
    socket->write("POST /api HTTP/1.1\r\nHost: 127.0.0.1\r\n");   // the header never ends
    QTRY_COMPARE_WITH_TIMEOUT(socket->state(), QAbstractSocket::UnconnectedState, 12000);
    QVERIFY2(timer.elapsed() >= 1500, qPrintable(QString::number(timer.elapsed())));
  }

  // eight silent connections free their slots by themselves
  QList<QTcpSocket*> idle;
  auto deleteIdle = qScopeGuard([&]() { qDeleteAll(idle); });
  for (int i = 0; i < 8; i++)
  {
    idle.append(silent());
    QVERIFY(idle.last()->waitForConnected(10000));
  }
  QTRY_COMPARE_WITH_TIMEOUT(statusOf(post(R"({"command":"state"})")), 503, 10000);
  QTRY_COMPARE_WITH_TIMEOUT(statusOf(post(R"({"command":"state"})")), 200, 12000);

  // an admitted request may send its body later than 2 seconds: two silent connections, each opened
  // after the one before was closed, show that the 2 seconds are over for the admitted one, too
  const QByteArray body = R"({"command":"state"})";
  QTcpSocket socket;
  QByteArray answer;
  connect(&socket, &QTcpSocket::readyRead, [&]() { answer += socket.readAll(); });
  socket.connectToHost(QHostAddress::LocalHost, m_server->port());
  QVERIFY(socket.waitForConnected(10000));
  socket.write("POST /api HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\nAuthorization: Bearer " +
               m_server->token().toLatin1() + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n");
  for (int i = 0; i < 2; i++)
  {
    std::unique_ptr<QTcpSocket> later(silent());
    QVERIFY(later->waitForConnected(10000));
    QTRY_COMPARE_WITH_TIMEOUT(later->state(), QAbstractSocket::UnconnectedState, 12000);
  }
  QCOMPARE(socket.state(), QAbstractSocket::ConnectedState);
  socket.write(body);
  QTRY_VERIFY_WITH_TIMEOUT(answer.contains("\r\n\r\n") && answer.endsWith("}"), 10000);
  QCOMPARE(statusOf(answer), 200);
}

// issue #145: the complete header block may be at most 16 KB, also when its end has arrived
void ControlTest::serverRefusesLargeHeaders()
{
  const QByteArray body = R"({"command":"state"})";
  const auto request = [&](int padding)
  {
    return "POST /api HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port())
        + "\r\nAuthorization: Bearer " + m_server->token().toLatin1()
        + "\r\nX-Padding: " + QByteArray(padding, 'a')
        + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
  };
  for (const int size : {20, 40, 60, 120})
    QCOMPARE(statusOf(exchange(request(size * 1024))), 413);
  // without the key, too: refused for its size before the key is looked at
  QCOMPARE(statusOf(exchange("POST /api HTTP/1.1\r\nX-Padding: " + QByteArray(20 * 1024, 'a') + "\r\n\r\n")), 413);

  // a header block of exactly 16 KB is still fine, one byte more is not
  const int base = request(0).indexOf("\r\n\r\n");
  QCOMPARE(statusOf(exchange(request(16 * 1024 - base))), 200);
  QCOMPARE(statusOf(exchange(request(16 * 1024 - base + 1))), 413);

  // the server still works afterwards
  QCOMPARE(statusOf(post(R"({"command":"state"})")), 200);
}

void ControlTest::serverListensOnLoopbackOnly()
{
  QCOMPARE(m_server->url(), QString("http://127.0.0.1:%1").arg(m_server->port()));
  QTcpSocket probe;
  QVERIFY(m_server->token().length() >= 64);
  QVERIFY(m_server->running());
}

static QJsonObject readJson(const QString& path);

// the socket itself is bound to 127.0.0.1: no other address of this PC (a network card, IPv6)
// reaches it, only the loopback address does
void ControlTest::serverIsNotReachableOnOtherAddresses()
{
  const quint16 port = m_server->port();
  {
    QTcpSocket loopback;
    loopback.connectToHost(QHostAddress(QHostAddress::LocalHost), port);
    QVERIFY(loopback.waitForConnected(3000));
  }
  {
    QTcpSocket ipv6;
    ipv6.connectToHost(QHostAddress(QHostAddress::LocalHostIPv6), port);
    QVERIFY(!ipv6.waitForConnected(1500));
  }
  int others = 0;
  for (const QHostAddress& address : QNetworkInterface::allAddresses())
  {
    if (address.isLoopback() || address.protocol() != QAbstractSocket::IPv4Protocol) continue;
    ++others;
    QTcpSocket socket;
    socket.connectToHost(address, port);
    QVERIFY2(!socket.waitForConnected(1500), qPrintable("reachable on " + address.toString()));
  }
  if (others == 0) qInfo("this machine has only the loopback address: only IPv6 and loopback were tried");
}

// a new secret key every time it is turned on; turning it off stops the server and deletes the key file
void ControlTest::everyStartMakesANewKeyAndStopRemovesIt()
{
  QStringList keys;
  for (int round = 0; round < 3; ++round)
  {
    m_server->stop();
    QVERIFY(m_server->start(0).ok());
    keys << m_server->token();
    QCOMPARE(readJson(m_controlFile)["token"].toString(), m_server->token());
  }
  QCOMPARE(QSet<QString>(keys.begin(), keys.end()).size(), 3);
  for (const QString& key : keys) QVERIFY(key.length() >= 64);

  // what the "off" button does (PinglyMotionWindow::setRemoteControl(false))
  const quint16 port = m_server->port();
  m_server->removeConnectionFile();
  m_server->stop();
  QVERIFY(!m_server->running());
  QVERIFY(!QFile::exists(m_controlFile));
  QTcpSocket socket;
  socket.connectToHost(QHostAddress(QHostAddress::LocalHost), port);
  QVERIFY(!socket.waitForConnected(1500));
}

static QJsonObject readJson(const QString& path)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return QJsonObject();
  return QJsonDocument::fromJson(file.readAll()).object();
}

static bool onlyOwnerCanRead(const QString& path)
{
#ifdef Q_OS_WIN
  Q_UNUSED(path);
  return true;
#else
  const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                                          QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
  return !(QFile::permissions(path) & others);
#endif
}

void ControlTest::connectionFileHasAddressAndKey()
{
  // start() wrote it already
  QJsonObject info = readJson(m_controlFile);
  QCOMPARE(info["url"].toString(), m_server->url());
  QCOMPARE(info["token"].toString(), m_server->token());
  QVERIFY(onlyOwnerCanRead(m_controlFile));

  // the folder is made when it is missing
  QTemporaryDir dir;
  const QString path = dir.filePath("sub/control.json");
  qputenv("PINGLYMOTION_CONTROL_FILE", path.toUtf8());
  QVERIFY(m_server->writeConnectionFile().ok());
  info = readJson(path);
  QCOMPARE(info["token"].toString(), m_server->token());
  QVERIFY(onlyOwnerCanRead(path));
  // nothing but the file itself: no temporary file is left behind
  QCOMPARE(QDir(dir.filePath("sub")).entryList(QDir::Files | QDir::Hidden), QStringList{"control.json"});

  m_server->removeConnectionFile();
  QVERIFY(!QFile::exists(path));
}

// issue #144: a file left behind by a crash is removed when the server starts
void ControlTest::connectionFileReplacesStaleFile()
{
  m_server->stop();
  QFile stale(m_controlFile);
  QVERIFY(stale.open(QIODevice::WriteOnly | QIODevice::Truncate));
  stale.write(R"({"url":"http://127.0.0.1:1","token":"stale","pid":1})");
  stale.close();
  QVERIFY(stale.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther));

  const ControlServer::Result started = m_server->start(0);
  QVERIFY2(started.ok(), qPrintable(started.error));
  const QJsonObject info = readJson(m_controlFile);
  QCOMPARE(info["token"].toString(), m_server->token());
  QCOMPARE(info["url"].toString(), m_server->url());
  QVERIFY(onlyOwnerCanRead(m_controlFile));
}

// issue #144: when the file cannot be written safely the server does not run, and says why
void ControlTest::connectionFileFailureStopsTheServer()
{
  const QList<ControlServer::FileStep> steps = {ControlServer::FileStep::Open, ControlServer::FileStep::Permissions,
                                                ControlServer::FileStep::Write, ControlServer::FileStep::Commit};
  for (const ControlServer::FileStep step : steps)
  {
    m_server->stop();
    ControlServer::failConnectionFileStepForTests(step);
    const ControlServer::Result refused = m_server->start(0);
    QVERIFY(!refused.ok());
    QVERIFY(!m_server->running());
    QVERIFY(m_server->token().isEmpty());
    QVERIFY2(refused.error.contains("could not be written safely"), qPrintable(refused.error));
    // the stale file from the run before is gone and nothing half-written took its place
    QVERIFY(!QFile::exists(m_controlFile));
    QCOMPARE(QDir(m_controlDir.path()).entryList(QDir::Files | QDir::Hidden), QStringList());
  }
  ControlServer::failConnectionFileStepForTests(ControlServer::FileStep::None);

  // a real failure: the folder for the file cannot be made because a file has that name
  QTemporaryDir dir;
  QFile blocker(dir.filePath("blocked"));
  QVERIFY(blocker.open(QIODevice::WriteOnly));
  blocker.close();
  qputenv("PINGLYMOTION_CONTROL_FILE", dir.filePath("blocked/control.json").toUtf8());
  const ControlServer::Result blockedStart = m_server->start(0);
  QVERIFY(!blockedStart.ok());
  QVERIFY(!m_server->running());
  QVERIFY2(blockedStart.error.contains("could not be written safely"), qPrintable(blockedStart.error));

  // and it starts again when the file can be written
  qputenv("PINGLYMOTION_CONTROL_FILE", m_controlFile.toUtf8());
  const ControlServer::Result again = m_server->start(0);
  QVERIFY2(again.ok(), qPrintable(again.error));
  QCOMPARE(readJson(m_controlFile)["token"].toString(), m_server->token());
}

// issue #144: a failed rewrite leaves the old file as it was, never half-written
void ControlTest::connectionFileFailureKeepsTheOldFile()
{
  QFile file(m_controlFile);
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QByteArray before = file.readAll();
  file.close();
  QVERIFY(!before.isEmpty());

  const QList<ControlServer::FileStep> steps = {ControlServer::FileStep::Open, ControlServer::FileStep::Permissions,
                                                ControlServer::FileStep::Write, ControlServer::FileStep::Commit};
  for (const ControlServer::FileStep step : steps)
  {
    ControlServer::failConnectionFileStepForTests(step);
    const ControlServer::Result failed = m_server->writeConnectionFile();
    QVERIFY(!failed.ok());
    QVERIFY(!failed.error.isEmpty());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), before);
    file.close();
    QCOMPARE(QDir(m_controlDir.path()).entryList(QDir::Files | QDir::Hidden), QStringList{"control.json"});
  }
}

void ControlTest::figureCanBeMale()
{
  QJsonObject answer = run("{\"command\":\"set_figure\",\"figure\":\"male\"}");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  QCOMPARE(m_animation->getFigureType(), Animation::FIGURE_MALE);
  QCOMPARE(run("{\"command\":\"state\"}").value("figure").toString(), QString("male"));

  answer = run("{\"command\":\"set_figure\",\"figure\":\"dog\"}");
  QVERIFY(!answer.value("ok").toBool());
  QCOMPARE(m_animation->getFigureType(), Animation::FIGURE_MALE);

  QVERIFY(run("{\"command\":\"set_figure\",\"figure\":\"female\"}").value("ok").toBool());
  QCOMPARE(m_animation->getFigureType(), Animation::FIGURE_FEMALE);
}

void ControlTest::cameraTurnsWithoutChangingTheAnimation()
{
  const bool dirtyBefore = m_animation->dirty();

  QJsonObject answer = run("{\"command\":\"set_camera\",\"view\":\"left\"}");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  QCOMPARE(answer.value("camera").toObject().value("angle").toInt(), 270);
  QCOMPARE(answer.value("camera").toObject().value("height").toInt(), 10);

  answer = run("{\"command\":\"set_camera\",\"angle\":30,\"height\":45,\"distance\":200}");
  QVERIFY(answer.value("ok").toBool());
  QCOMPARE(answer.value("camera").toObject().value("angle").toInt(), 30);
  QCOMPARE(answer.value("camera").toObject().value("height").toInt(), 45);
  QCOMPARE(answer.value("camera").toObject().value("distance").toInt(), 200);

  QVERIFY(!run("{\"command\":\"set_camera\",\"view\":\"under\"}").value("ok").toBool());
  QVERIFY(!run("{\"command\":\"set_camera\",\"height\":90}").value("ok").toBool());
  QVERIFY(!run("{\"command\":\"set_camera\"}").value("ok").toBool());

  answer = run("{\"command\":\"set_camera\",\"reset\":true}");
  QCOMPARE(answer.value("camera").toObject().value("angle").toInt(), 0);

  QCOMPARE(m_animation->dirty(), dirtyBefore);
}

// phase 2c-a: set_camera with a joint looks at where that joint is now (a hand over the head),
// from the Picked joint (F key) distance, and the hand is in the middle of the picture
void ControlTest::cameraFocusesOnAJoint()
{
  // the right arm straight up: the right wrist ends up above the head
  QJsonObject answer = run(R"({"command":"set_pose","frame":2,"joints":{"rShldr":[0,0,-80]}})");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  BVHNode* hand = findNodeOrNull(m_animation, "rHand");
  BVHNode* head = findNodeOrNull(m_animation, "head");
  QVERIFY(hand && head);
  QCOMPARE(m_animation->getFrame(), 1);
  const QHash<BVHNode*, QMatrix4x4> world = PoseDescribe::worldTransforms(m_animation, 1);
  const QVector3D handAt = world.value(hand).map(QVector3D());
  QVERIFY2(handAt.y() > world.value(head).map(QVector3D()).y(), "the right hand is over the head");

  answer = run(R"({"command":"set_camera","joint":"rHand"})");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  QCOMPARE(answer.value("joint").toString(), QString("rHand"));
  // the camera looks at the joint: the target is the hand's position, to one decimal
  QVERIFY(m_host->focused);
  QCOMPARE(m_host->focusTarget, handAt);
  const QJsonArray target = answer.value("target").toArray();
  QCOMPARE(target.size(), 3);
  QCOMPARE(target.at(0).toDouble(), std::round(handAt.x() * 10.0) / 10.0);
  QCOMPARE(target.at(1).toDouble(), std::round(handAt.y() * 10.0) / 10.0);
  QCOMPARE(target.at(2).toDouble(), std::round(handAt.z() * 10.0) / 10.0);
  // the turn stays, the distance is the F key's for a hand
  const QJsonObject camera = answer.value("camera").toObject();
  QCOMPARE(camera.value("height").toInt(), 10);
  QCOMPARE(camera.value("angle").toInt(), 0);
  QCOMPARE(camera.value("distance").toInt(), 20);
  QCOMPARE(Camera::focusDistance("rHand"), 20.0f);
  QCOMPARE(Camera::focusDistance("mHandIndex1Left"), 20.0f);
  QCOMPARE(Camera::focusDistance("head"), 18.0f);
  QCOMPARE(Camera::focusDistance("mFaceJaw"), 18.0f);
  QCOMPARE(Camera::focusDistance("lShin"), 60.0f);

  // the picture: the hand is in the middle, and much bigger than in the start view, where the
  // camera looks at the middle of the figure
  auto marksNow = [this](QHash<QString, QPointF>& at) {
    const QJsonObject shot = run(R"({"command":"screenshot","width":400,"labels":true})");
    QVERIFY2(shot.value("ok").toBool(), qPrintable(shot.value("error").toString()));
    for (const ScreenshotSheet::Mark& mark : m_host->requests.last().marks) at.insert(mark.joint, mark.at);
  };
  QHash<QString, QPointF> focusedMarks;
  marksNow(focusedMarks);
  if (QTest::currentTestFailed()) return;
  QVERIFY(focusedMarks.contains("rHand") && focusedMarks.contains("rForeArm"));
  const QPointF handOnPicture = focusedMarks.value("rHand");
  QVERIFY2(qAbs(handOnPicture.x() - 200.0) < 1.0 && qAbs(handOnPicture.y() - 150.0) < 1.0,
           qPrintable(QString("hand at %1, %2").arg(handOnPicture.x()).arg(handOnPicture.y())));
  const double focusedForearm = QLineF(focusedMarks.value("rForeArm"), handOnPicture).length();

  QVERIFY(run(R"({"command":"set_camera","reset":true})").value("ok").toBool());
  QVERIFY(!m_host->focused);
  QHash<QString, QPointF> startMarks;
  marksNow(startMarks);
  if (QTest::currentTestFailed()) return;
  const double startForearm = QLineF(startMarks.value("rForeArm"), startMarks.value("rHand")).length();
  QVERIFY2(focusedForearm > 3.0 * startForearm, qPrintable(QString("%1 against %2").arg(focusedForearm).arg(startForearm)));

  // a view, height and distance go with the joint; nearer than 30 is allowed with a joint
  answer = run(R"({"command":"set_camera","joint":"rHand","view":"left","height":30,"distance":15})");
  QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("error").toString()));
  QCOMPARE(m_host->camera(), QVector3D(30, 270, 15));
  QCOMPARE(m_host->focusTarget, handAt);
  QVERIFY(!run(R"({"command":"set_camera","joint":"rHand","distance":5})").value("ok").toBool());
  QCOMPARE(run(R"({"command":"set_camera","joint":"rHand","distance":5})").value("error").toString(),
           QString("\"distance\" must be from 10 to 500 with a joint."));
}

// without a joint every call gives the same camera as before phase 2c-a
void ControlTest::cameraFocusKeepsTheOldCallsAsTheyWere()
{
  struct Case { const char* request; QVector3D camera; };
  const Case cases[] = {
    {R"({"command":"set_camera","view":"left"})", QVector3D(10, 270, 100)},
    {R"({"command":"set_camera","view":"three_quarter","height":20})", QVector3D(20, 45, 100)},
    {R"({"command":"set_camera","angle":30,"height":45,"distance":200})", QVector3D(45, 30, 200)},
    {R"({"command":"set_camera","distance":80})", QVector3D(45, 30, 80)},
    {R"({"command":"set_camera","reset":true})", QVector3D(10, 0, 100)},
  };
  for (const Case& entry : cases)
  {
    const QJsonObject answer = run(entry.request);
    QVERIFY2(answer.value("ok").toBool(), entry.request);
    QCOMPARE(m_host->camera(), entry.camera);
    QVERIFY(!m_host->focused);
    QVERIFY(!answer.contains("joint"));
    QVERIFY(!answer.contains("target"));
    QCOMPARE(answer.value("note").toString(), QString("The animation is not changed. Take a screenshot to see the new view."));
  }
  // the old limits and messages stay
  QCOMPARE(run(R"({"command":"set_camera","distance":20})").value("error").toString(), QString("\"distance\" must be from 30 to 500."));
  QCOMPARE(run(R"({"command":"set_camera"})").value("error").toString(), QString("Give a view, an angle, height, distance, a joint, or reset: true."));
}

void ControlTest::cameraFocusRefusesUnknownJoints()
{
  const QVector3D before = m_host->camera();
  QJsonObject answer = run(R"({"command":"set_camera","joint":"mNoSuchBone"})");
  QVERIFY(!answer.value("ok").toBool());
  QCOMPARE(answer.value("error").toString(), QString("Unknown joint \"mNoSuchBone\". Use the \"joints\" command to see the names."));
  // a near miss gets suggestions, as set_pose gives them
  answer = run(R"({"command":"set_camera","joint":"rhand"})");
  QVERIFY(!answer.value("ok").toBool());
  QVERIFY2(answer.value("error").toString().startsWith("Unknown joint \"rhand\". Did you mean: "), qPrintable(answer.value("error").toString()));
  QVERIFY(answer.value("error").toString().contains("rHand"));
  for (const char* bad : {R"({"command":"set_camera","joint":""})", R"({"command":"set_camera","joint":7})",
                          R"({"command":"set_camera","joint":["rHand"]})"})
  {
    answer = run(bad);
    QVERIFY2(!answer.value("ok").toBool(), bad);
    QCOMPARE(answer.value("error").toString(), QString("\"joint\" must be a joint name, for example rHand. Use the \"joints\" command to see the names."));
  }
  QCOMPARE(run(R"({"command":"set_camera","joint":"rHand","reset":true})").value("error").toString(), QString("Give either reset or joint, not both."));
  QCOMPARE(m_host->camera(), before);
  QVERIFY(!m_host->focused);
}

// issue #129: describe_pose on the T-pose (a new animation's frame 1).
// The legs are straight, so the ankles sit well above the assumed floor
// (y = 0, the height a standing, straight-legged start pose puts them at);
// nothing else is notable, and frame 1 cannot differ from itself.
void ControlTest::describePoseOnTPose()
{
  const QJsonObject answer = run(R"({"command":"describe_pose"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frame"].toInt(), 1);
  QCOMPARE(answer["sentences"].toArray(), QJsonArray{"both feet lifted off the floor"});
  QCOMPARE(answer["summary"].toString(), QString("Both feet lifted off the floor."));
  QCOMPARE(answer["changed_joints"].toArray(), QJsonArray());
  QCOMPARE(answer["symmetry"].toArray(), (QJsonArray{"arms are symmetric", "legs are symmetric"}));

  const QJsonObject head = answer["positions"].toObject()["head"].toObject();
  QCOMPARE(head["x"].toDouble(), 0.0);
  QCOMPARE(head["y"].toDouble(), 67.78);
  const QJsonObject lFoot = answer["positions"].toObject()["lFoot"].toObject();
  QCOMPARE(lFoot["above_floor"].toDouble(), 4.16);
}

// the seated key (frame 2) of examples/throne.dingle: thighs forward and
// knees bent, as docs/ASSISTANT_GUIDE.md section 3 describes it.
void ControlTest::describePoseOnSittingExample()
{
  BVH bvh;
  Animation throne(&bvh, PINGLYMOTION_TOOLS "/../examples/throne.dingle");
  FakeHost host(&throne);
  ControlApi api(&host);

  const QJsonObject answer = api.execute(json(R"({"command":"describe_pose","frame":2})"));
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frame"].toInt(), 2);
  QCOMPARE(answer["sentences"].toArray(),
           (QJsonArray{"knees bent", "left elbow bent", "right elbow bent", "both feet lifted off the floor"}));
  QCOMPARE(answer["summary"].toString(),
           QString("Knees bent; left elbow bent; right elbow bent; both feet lifted off the floor."));
  QCOMPARE(answer["symmetry"].toArray(), (QJsonArray{"arms are symmetric", "legs are symmetric"}));

  QStringList changed;
  for (const QJsonValue& value : answer["changed_joints"].toArray()) changed << value.toObject()["joint"].toString();
  changed.sort();
  QCOMPARE(changed, (QStringList{"lForeArm", "lHand", "lShin", "lThigh", "rForeArm", "rHand", "rShin", "rThigh"}));
  for (const QJsonValue& value : answer["changed_joints"].toArray())
  {
    QCOMPARE(value.toObject()["direction"].toString(), QString("more"));
    if (value.toObject()["joint"].toString() == "lForeArm")
    {
      QCOMPARE(value.toObject()["friendly"].toString(), QString("left elbow"));
      QCOMPARE(value.toObject()["verb"].toString(), QString("bends"));
    }
  }
}

// raising the left hand above the head (lShldr turned up to its own limit,
// see docs/ASSISTANT_GUIDE.md's calibration table: lShldr Z+ = left hand up)
void ControlTest::describePoseOnRaisedHand()
{
  QJsonObject answer = run(R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,90]}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  answer = run(R"({"command":"describe_pose","frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["sentences"].toArray(), (QJsonArray{"left hand above head", "both feet lifted off the floor"}));
  QCOMPARE(answer["summary"].toString(), QString("Left hand above head; both feet lifted off the floor."));
  QCOMPARE(answer["symmetry"].toArray(),
           (QJsonArray{"arms are not symmetric: the left shoulder moved more", "legs are symmetric"}));

  const QJsonArray changed = answer["changed_joints"].toArray();
  QCOMPARE(changed.size(), 1);
  QCOMPARE(changed.first().toObject()["joint"].toString(), QString("lShldr"));
  QCOMPARE(changed.first().toObject()["friendly"].toString(), QString("left shoulder"));
  QCOMPARE(changed.first().toObject()["verb"].toString(), QString("turns"));
  QCOMPARE(changed.first().toObject()["direction"].toString(), QString("more"));

  const QJsonObject lHand = answer["positions"].toObject()["lHand"].toObject();
  const QJsonObject head = answer["positions"].toObject()["head"].toObject();
  QVERIFY(lHand["y"].toDouble() > head["y"].toDouble());
}

// phase 2c: describe_pose's "hands" on the T-pose. Arms straight out to the
// side, palms to the floor, fingers straight out from the wrist; the numbers
// are the sums of the finger offsets in bin/data/SLFemale.bvh (wrist to the
// End Site after joint 3). The right hand is the mirror image, so in the
// character's own directions (out = away from the body's middle) both hands
// read the same.
void ControlTest::describePoseHandsAtRest()
{
  const QJsonObject answer = run(R"({"command":"describe_pose"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject hands = answer["hands"].toObject();
  QCOMPARE(hands.keys(), (QStringList{"lHand", "rHand"}));

  for (const QString& side : {QStringLiteral("lHand"), QStringLiteral("rHand")})
  {
    const QJsonObject hand = hands[side].toObject();
    QCOMPARE(hand["palm"].toString(), QString("down"));
    QCOMPARE(hand["palm_vector"].toObject(), (QJsonObject{{"forward", 0.0}, {"up", -1.0}, {"out", 0.0}}));

    const QJsonObject tips = hand["fingertips"].toObject();
    QCOMPARE(tips.keys(), (QStringList{"index", "middle", "pinky", "ring", "thumb"}));
    for (const QJsonValue& tip : tips) QCOMPARE(tip.toObject()["points"].toString(), QString("out"));

    const QJsonObject index = tips["index"].toObject()["from_wrist"].toObject();
    QCOMPARE(index["forward"].toDouble(), 3.15);
    QCOMPARE(index["up"].toDouble(), -0.04);
    QCOMPARE(index["out"].toDouble(), 7.48);
    // the text is short: fingertips come in inches only (a metre is 0.0254 of the unit)
    QCOMPARE(index.keys(), (QStringList{"forward", "out", "up"}));
    const QJsonObject indexEntry = tips["index"].toObject();
    QCOMPARE(indexEntry.keys(), (QStringList{"distance", "from_wrist", "points", "position"}));
    QCOMPARE(indexEntry["position"].toObject().keys(), (QStringList{"x", "y", "z"}));

    const QJsonObject thumb = tips["thumb"].toObject()["from_wrist"].toObject();
    QCOMPARE(thumb["forward"].toDouble(), 3.82);
    QCOMPARE(thumb["up"].toDouble(), 0.08);
    QCOMPARE(thumb["out"].toDouble(), 4.49);

    const QJsonObject middle = tips["middle"].toObject();
    QCOMPARE(middle["from_wrist"].toObject()["out"].toDouble(), 8.78);
    QCOMPARE(middle["from_wrist"].toObject()["up"].toDouble(), -0.2);
    QCOMPARE(middle["distance"].toDouble(), 8.79);
  }

  // the world position of a fingertip is the wrist plus the offsets: the
  // left index tip lies further out to the figure's left (+x) than the wrist
  const QJsonObject wrist = answer["positions"].toObject()["lHand"].toObject();
  const QJsonObject tip = hands["lHand"].toObject()["fingertips"].toObject()["index"].toObject()["position"].toObject();
  QCOMPARE(tip["x"].toDouble(), qRound((wrist["x"].toDouble() + 7.480316) * 100.0) / 100.0);
  QCOMPARE(tip["z"].toDouble(), qRound((wrist["z"].toDouble() + 3.149606) * 100.0) / 100.0);
}

// phase 2c: the palm word follows the arm. Rolling the left arm forward
// (lShldr X -90: "front goes down" turned the other way) turns the palm to
// face forward; the forearm rolling the same way again turns it up; the arm
// raised straight up (lShldr Z +90, the forearm unrolled again) turns it out,
// away from the body. The
// right hand is not posed and keeps facing down.
void ControlTest::describePosePalmTurns()
{
  struct Case { const char* request; const char* palm; QJsonObject vector; };
  const QList<Case> cases = {
    {R"({"command":"set_pose","frame":2,"joints":{"lShldr":[-90,0,0]}})", "forward",
     QJsonObject{{"forward", 1.0}, {"up", 0.0}, {"out", 0.0}}},
    {R"({"command":"set_pose","frame":3,"joints":{"lShldr":[-90,0,0],"lForeArm":[-90,0,0]}})", "up",
     QJsonObject{{"forward", 0.0}, {"up", 1.0}, {"out", 0.0}}},
    {R"({"command":"set_pose","frame":4,"joints":{"lShldr":[0,0,90],"lForeArm":[0,0,0]}})", "out",
     QJsonObject{{"forward", 0.0}, {"up", 0.0}, {"out", 1.0}}},
  };
  int frame = 2;
  for (const Case& c : cases)
  {
    QJsonObject answer = run(c.request);
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
    answer = run(QString(R"({"command":"describe_pose","frame":%1})").arg(frame++).toUtf8().constData());
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
    const QJsonObject hands = answer["hands"].toObject();
    QCOMPARE(hands["lHand"].toObject()["palm"].toString(), QString(c.palm));
    QCOMPARE(hands["lHand"].toObject()["palm_vector"].toObject(), c.vector);
    QCOMPARE(hands["rHand"].toObject()["palm"].toString(), QString("down"));
  }
}

// phase 2c: curling the left index finger (joints 1 and 2 turned down by 90,
// Z- on a left finger = tip down, as lHand Z+ = tip up in the calibration
// table) folds its tip back under the knuckles: from 7.48 out from the wrist
// to 1.34, and a little below the wrist. The finger's sideways offset
// (forward 3.15) does not change, so the tip now points mostly forward. The
// other tips stay.
void ControlTest::describePoseCurledFingerMovesItsTip()
{
  QJsonObject answer = run(R"({"command":"set_pose","frame":2,"joints":{"mHandIndex1Left":[0,0,-90],"mHandIndex2Left":[0,0,-90]}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = run(R"({"command":"describe_pose","frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  const QJsonObject tips = answer["hands"].toObject()["lHand"].toObject()["fingertips"].toObject();
  const QJsonObject index = tips["index"].toObject();
  const QJsonObject from = index["from_wrist"].toObject();
  QCOMPARE(from["forward"].toDouble(), 3.15);
  QCOMPARE(from["up"].toDouble(), -0.43);
  QCOMPARE(from["out"].toDouble(), 1.34);
  QCOMPARE(index["points"].toString(), QString("forward"));
  QCOMPARE(index["distance"].toDouble(), 3.45);

  // the middle finger was not touched
  QCOMPARE(tips["middle"].toObject()["from_wrist"].toObject()["out"].toDouble(), 8.78);
  QCOMPARE(answer["hands"].toObject()["lHand"].toObject()["palm"].toString(), QString("down"));
}

// issue #129: describe_motion on a hand-made arm lift: the left arm goes up
// from frame 2 to 10 and down again by frame 20, then holds to frame 30
void ControlTest::describeMotionOfAHandMadeArmLift()
{
  // straight lines, so the speed below is a plain division (new keys are ease-in-out unless told)
  for (const char* request : {R"({"command":"set_pose","frame":2,"easing":"linear","joints":{"lShldr":[0,0,0]}})",
                              R"({"command":"set_pose","frame":10,"easing":"linear","joints":{"lShldr":[0,0,90]}})",
                              R"({"command":"set_pose","frame":20,"easing":"linear","joints":{"lShldr":[0,0,0]}})",
                              R"({"command":"set_frame","frame":5})"})
  {
    const QJsonObject answer = run(request);
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  }

  const QJsonObject answer = run(R"({"command":"describe_motion"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // frame 1 is not played by Second Life, so the range starts at frame 2
  QCOMPARE(answer["from"].toInt(), 2);
  QCOMPARE(answer["to"].toInt(), 30);
  QCOMPARE(answer["frames"].toInt(), 29);
  // the command never moves the current frame
  QCOMPARE(m_animation->getFrame(), 4);

  QCOMPARE(answer["order"].toArray(), QJsonArray{"lShldr"});
  const QJsonArray joints = answer["joints"].toArray();
  QCOMPARE(joints.size(), 1);
  const QJsonObject shoulder = joints.first().toObject();
  QCOMPARE(shoulder["friendly"].toString(), QString("left shoulder"));
  QCOMPARE(shoulder["axis"].toString(), QString("Z"));
  QCOMPARE(shoulder["reach"].toDouble(), 90.0);
  QCOMPARE(shoulder["travel"].toDouble(), 180.0);
  QCOMPARE(shoulder["first_moves"].toInt(), 2);
  // 90 degrees in 8 frames at 30 per second: 337.5 degrees per second
  QCOMPARE(shoulder["top_speed"].toDouble(), 338.0);
  QCOMPARE(shoulder["speed"].toString(), QString("fast"));

  const QJsonArray segments = shoulder["segments"].toArray();
  QCOMPARE(segments.size(), 3);
  QCOMPARE(segments[0].toObject(), (QJsonObject{{"from", 2}, {"to", 10}, {"change", "increases"}, {"degrees", 90.0},
                                                {"top_speed", 338.0}, {"speed", "fast"}}));
  QCOMPARE(segments[1].toObject(), (QJsonObject{{"from", 10}, {"to", 20}, {"change", "decreases"}, {"degrees", 90.0},
                                                {"top_speed", 270.0}, {"speed", "fast"}}));
  QCOMPARE(segments[2].toObject(), (QJsonObject{{"from", 20}, {"to", 30}, {"change", "holds"}}));

  QCOMPARE(answer["still"].toArray().size(), 18);
  QVERIFY(!answer["still"].toArray().contains("lShldr"));

  // the left hand swings up and comes back down: two moves, relative to the hip
  const QJsonArray moves = answer["paths"].toObject()["lHand"].toObject()["moves"].toArray();
  QCOMPARE(moves.size(), 2);
  QCOMPARE(moves[0].toObject()["from"].toInt(), 2);
  QCOMPARE(moves[0].toObject()["to"].toInt(), 10);
  QCOMPARE(moves[0].toObject()["shape"].toString(), QString("arc"));
  QVERIFY(moves[0].toObject()["height"].toString().startsWith("rises "));
  QCOMPARE(moves[1].toObject()["to"].toInt(), 20);
  QVERIFY(moves[1].toObject()["height"].toString().startsWith("lowers "));
  QCOMPARE(answer["paths"].toObject()["rHand"].toObject()["moves"].toArray(), QJsonArray());

  // nothing moves the legs: both feet stay down, no landings, no sliding
  const QJsonObject contact = answer["contact"].toObject();
  for (const char* foot : {"lFoot", "rFoot"})
  {
    QCOMPARE(contact[foot].toObject()["on_floor_percent"].toDouble(), 100.0);
    QCOMPARE(contact[foot].toObject()["landings"].toInt(), 0);
    QCOMPARE(contact[foot].toObject()["slide_top_speed"].toDouble(), 0.0);
  }
  QCOMPARE(contact["weight"].toArray(), (QJsonArray{QJsonObject{{"from", 2}, {"to", 30}, {"on", "both feet"}}}));

  QCOMPARE(answer["hip"].toObject()["bob"].toDouble(), 0.0);
  QCOMPARE(answer["rhythm"].toObject()["repeats"].toBool(), false);
  QCOMPARE(answer["rhythm"].toObject()["arms"].toString(), QString("not both moving"));

  const QJsonObject loop = answer["loop"].toObject();
  QCOMPARE(loop["loop_in"].toInt(), 2);
  QCOMPARE(loop["loop_out"].toInt(), 30);
  QCOMPARE(loop["seam"].toString(), QString("smooth"));

  // keys at 2, 10 and 20 (and the end of the range): what changes between them
  const QJsonObject keys = answer["keys"].toObject();
  const QJsonArray table = keys["table"].toArray();
  QCOMPARE(table.size(), 3);
  QCOMPARE(table[0].toObject()["from"].toInt(), 2);
  QCOMPARE(table[0].toObject()["to"].toInt(), 10);
  QCOMPARE(table[0].toObject()["changes"].toArray(),
           (QJsonArray{QJsonObject{{"joint", "lShldr"}, {"friendly", "left shoulder"}, {"axis", "Z"}, {"degrees", 90.0}}}));
  QCOMPARE(table[1].toObject()["changes"].toArray().first().toObject()["degrees"].toDouble(), -90.0);
  QCOMPARE(table[2].toObject()["from"].toInt(), 20);
  QCOMPARE(table[2].toObject()["to"].toInt(), 30);
  QCOMPARE(table[2].toObject()["changes"].toArray(), QJsonArray());

  QCOMPARE(answer["summary"].toString(),
           QString("0.93 s at 30 fps (frames 2 to 30); 1 joint move, the left shoulder most (turns up to 90 degrees, fast); "
                   "weight on both feet throughout; loop seam smooth."));

  // a part of the range: only the lift
  const QJsonObject part = run(R"({"command":"describe_motion","from":2,"to":10})");
  QVERIFY2(part["ok"].toBool(), qPrintable(part["error"].toString()));
  QCOMPARE(part["joints"].toArray().first().toObject()["segments"].toArray().size(), 1);
  QCOMPARE(part["loop"].toObject()["seam"].toString(), QString("smooth"));   // the loop points do not change with the range
}

void ControlTest::describeMotionRefusesBadRanges()
{
  const char* bad[] = {
    R"({"command":"describe_motion","from":0})",
    R"({"command":"describe_motion","to":31})",
    R"({"command":"describe_motion","from":2.5})",
    R"({"command":"describe_motion","from":"2"})",
    R"({"command":"describe_motion","from":10,"to":10})",
    R"({"command":"describe_motion","from":20,"to":10})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY(!answer["error"].toString().isEmpty());
  }

  QJsonObject answer = run(R"({"command":"set_frame_count","frames":1})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = run(R"({"command":"describe_motion"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().contains("only one frame"));

  // two frames: the range is frames 1 to 2
  answer = run(R"({"command":"set_frame_count","frames":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = run(R"({"command":"describe_motion"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["from"].toInt(), 1);
  QCOMPARE(answer["to"].toInt(), 2);
}

static QJsonObject describeMotionOfFile(const QString& path)
{
  BVH bvh;
  Animation animation(&bvh, path);
  FakeHost host(&animation);
  ControlApi api(&host);
  return api.execute(QJsonObject{{"command", "describe_motion"}});
}

// the CMU walk (tests/motions): a walk repeats about once a second, legs and
// arms swing in opposition, the feet land in turn and the hip travels forward
void ControlTest::describeMotionOfTheCmuWalk()
{
  const QJsonObject answer = describeMotionOfFile(PINGLYMOTION_TOOLS "/../tests/motions/cmu_02_01_walk.bvh");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  const QJsonObject rhythm = answer["rhythm"].toObject();
  QVERIFY(rhythm["repeats"].toBool());
  QVERIFY2(rhythm["period_seconds"].toDouble() > 0.9 && rhythm["period_seconds"].toDouble() < 1.3,
           qPrintable(QString::number(rhythm["period_seconds"].toDouble())));
  QCOMPARE(rhythm["legs"].toString(), QString("move in opposition"));
  QCOMPARE(rhythm["arms"].toString(), QString("move in opposition"));
  QVERIFY(rhythm["feet_alternate"].toBool());

  const QJsonObject contact = answer["contact"].toObject();
  QVERIFY(contact["lFoot"].toObject()["landings"].toInt() + contact["rFoot"].toObject()["landings"].toInt() >= 3);
  QVERIFY(answer["hip"].toObject()["forward"].toDouble() > 100.0);

  // the knees bend most, quickly; the swing of a hand is a series of arcs
  QCOMPARE(answer["joints"].toArray().first().toObject()["joint"].toString(), QString("rShin"));
  for (const QJsonValue& move : answer["paths"].toObject()["rHand"].toObject()["moves"].toArray())
    QCOMPARE(move.toObject()["shape"].toString(), QString("arc"));
  QVERIFY(!answer["keys"].toObject().contains("table"));   // motion capture: no key table
  QVERIFY(answer["summary"].toString().contains("legs move in opposition; arms move in opposition; feet alternate"));
}

// the CMU wave: the right arm goes up, waves, and comes down
void ControlTest::describeMotionOfTheCmuWave()
{
  const QJsonObject answer = describeMotionOfFile(PINGLYMOTION_TOOLS "/../tests/motions/cmu/cmu_13_26_wave.bvh");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(answer["summary"].toString().contains("the right shoulder most"));

  const QJsonObject rHand = answer["paths"].toObject()["rHand"].toObject();
  const QJsonArray moves = rHand["moves"].toArray();
  QVERIFY(moves.size() >= 3);
  QVERIFY(moves.first().toObject()["height"].toString().startsWith("rises "));
  QVERIFY(moves.last().toObject()["height"].toString().startsWith("lowers "));
  QVERIFY2(rHand["highest"].toDouble() > 60.0, qPrintable(QString::number(rHand["highest"].toDouble())));   // above the shoulders

  // Euler angles near gimbal lock swing wildly; "reach" is one rotation and stays a real angle
  for (const QJsonValue& joint : answer["joints"].toArray())
    QVERIFY(joint.toObject()["reach"].toDouble() <= 180.0);
}

// every generated edge-case file that opens gets a well-formed answer: no
// crash, finite numbers, and the 180 degree wrap counted as 10 degrees, not 350
void ControlTest::describeMotionOfTheGeneratedEdgeCases()
{
  // the files the parser accepts (tests/data/generated/README.md); a refused
  // file would open a message box in Animation::loadBVH(). edge_max_frames.bvh
  // is left out: 10000 frames are slow to open in a debug build.
  const QDir folder(PINGLYMOTION_TOOLS "/../tests/data/generated");
  const QStringList files = {"edge_one_frame.bvh", "edge_root_only.bvh", "edge_all_identity.bvh",
                             "edge_extreme_rotations.bvh", "edge_wrap_180.bvh", "edge_large_translation.bvh",
                             "edge_min_frame_time.bvh", "edge_max_frame_time.bvh", "edge_loop_one_frame.bvh"};
  for (const QString& file : files)
  {
    QVERIFY2(folder.exists(file), qPrintable(file));
    BVH bvh;
    Animation animation(&bvh, folder.filePath(file));
    FakeHost host(&animation);
    ControlApi api(&host);
    const QJsonObject answer = api.execute(QJsonObject{{"command", "describe_motion"}});
    if (animation.getNumberOfFrames() < 2)
    {
      QVERIFY2(!answer["ok"].toBool() && answer["error"].toString().contains("only one frame"), qPrintable(file));
      continue;
    }
    QVERIFY2(answer["ok"].toBool(), qPrintable(file + ": " + answer["error"].toString()));
    QVERIFY2(!answer["summary"].toString().isEmpty(), qPrintable(file));
    const QByteArray text = QJsonDocument(answer).toJson(QJsonDocument::Compact);
    QVERIFY2(!text.contains("null") && !text.contains("nan") && !text.contains("inf"), qPrintable(file));

    if (file == "edge_wrap_180.bvh")
    {
      const QJsonObject hip = answer["joints"].toArray().first().toObject();
      QCOMPARE(hip["joint"].toString(), QString("hip"));
      QVERIFY2(hip["reach"].toDouble() < 20.0, qPrintable(QString::number(hip["reach"].toDouble())));
    }
  }
}

// issue #129: check_animation. Helpers: run requests that must succeed, and
// find one check's finding in the answer
void ControlTest::runAll(const QStringList& requests)
{
  for (const QString& request : requests)
  {
    const QJsonObject answer = m_api->execute(QJsonDocument::fromJson(request.toUtf8()).object());
    QVERIFY2(answer["ok"].toBool(), qPrintable(request + ": " + answer["error"].toString()));
  }
}

static QJsonObject finding(const QJsonObject& answer, const QString& check)
{
  for (const QJsonValue& value : answer["findings"].toArray())
    if (value.toObject()["check"].toString() == check) return value.toObject();
  return QJsonObject();
}

static QStringList checksOf(const QJsonObject& answer)
{
  QStringList out;
  for (const QJsonValue& value : answer["findings"].toArray()) out << value.toObject()["check"].toString();
  return out;
}

void ControlTest::describeBodyGivesTheSizes()
{
  const QString oldBody = UserSettings::body();
  auto restore = qScopeGuard([&] { UserSettings::setBody(oldBody); m_host->setMale(false); });
  UserSettings::setBody("ruth2");
  m_host->setMale(false);
  QJsonObject answer = run(R"({"command":"describe_body"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["figure"].toString(), QString("female"));
  QCOMPARE(answer["body"].toString(), QString("ruth2"));
  QCOMPARE(answer["body_name"].toString(), QString("Ruth2"));
  QCOMPARE(answer["scale"].toDouble(), 1.0);
  // measured on bin/data/SLFemale.bvh in the start pose: the floor is the lowest point of the feet
  const QJsonObject sizes = answer["sizes"].toObject();
  const struct { const char* key; double inches; double metres; } expected[] =
  {
    {"height", 70.5, 1.791}, {"eyes", 69.2, 1.758}, {"shoulder_height", 59.71, 1.517}, {"hip_height", 40.22, 1.022},
    {"knee_height", 20.89, 0.531}, {"ankle_height", 2.46, 0.063}, {"shoulder_width", 12.91, 0.328}, {"hip_width", 10.08, 0.256},
    {"upper_arm", 9.76, 0.248}, {"forearm", 8.07, 0.205}, {"hand", 8.79, 0.223}, {"arm", 26.62, 0.676},
    {"arm_span", 66.14, 1.68}, {"thigh", 19.42, 0.493}, {"shin", 18.46, 0.469}, {"foot", 9.49, 0.241},
    {"torso", 21.28, 0.541}, {"neck_and_head", 7.4, 0.188},
  };
  QCOMPARE(sizes.size(), int(std::size(expected)));
  for (const auto& entry : expected)
  {
    const QJsonObject size = sizes[entry.key].toObject();
    QVERIFY2(!size["what"].toString().isEmpty(), entry.key);
    QVERIFY2(qFuzzyCompare(size["inches"].toDouble(), entry.inches), qPrintable(QString("%1: %2").arg(entry.key).arg(size["inches"].toDouble())));
    QVERIFY2(qFuzzyCompare(size["metres"].toDouble(), entry.metres), qPrintable(QString("%1: %2").arg(entry.key).arg(size["metres"].toDouble())));
  }
  const QJsonObject proportions = answer["proportions"].toObject();
  QCOMPARE(proportions["legs_of_height"].toDouble(), 0.57);
  QCOMPARE(proportions["arm_span_of_height"].toDouble(), 0.94);
  QCOMPARE(proportions["shoulders_of_height"].toDouble(), 0.18);
  QCOMPARE(proportions["thigh_to_shin"].toDouble(), 1.05);
  QCOMPARE(proportions["upper_arm_to_forearm"].toDouble(), 1.21);
  QCOMPARE(answer["summary"].toString(), QString("Female figure, Ruth2 body: 1.79 m tall, legs 57 % of the height, arm span 1.68 m."));
  const QJsonArray sentences = answer["sentences"].toArray();
  QCOMPARE(sentences.size(), 6);
  QCOMPARE(sentences.at(1).toString(), QString("The figure is 1.79 m tall (70.5 inches) from the floor to the top of the skull, standing straight in the start pose; the eyes are at 1.76 m."));
  QCOMPARE(sentences.at(3).toString(), QString("With the arms out the span is 1.68 m fingertip to fingertip, less than the height. One arm is 0.68 m from shoulder to fingertip."));

  // the male figure and the Max body: the same skeleton, so the same sizes; a scale gets its own sentence
  UserSettings::setBody("max");
  m_host->setMale(true);
  m_animation->setAvatarScale(1.1f);
  answer = run(R"({"command":"describe_body"})");
  QCOMPARE(answer["figure"].toString(), QString("male"));
  QCOMPARE(answer["body"].toString(), QString("max"));
  QCOMPARE(answer["sizes"].toObject(), sizes);
  QCOMPARE(answer["scale"].toDouble(), 1.1);
  QCOMPARE(answer["summary"].toString(), QString("Male figure, Max body: 1.79 m tall, legs 57 % of the height, arm span 1.68 m."));
  QCOMPARE(answer["sentences"].toArray().size(), 7);
  QCOMPARE(answer["sentences"].toArray().at(5).toString(), QString("The 3D view draws the figure at 110 % of this size (Scale); the sizes here are those of the skeleton, which the animation file uses."));
}

// ------------------------------------------------------------ motion script (issue 129)

void ControlTest::motionScriptReadsAndLoadsTheAnimation()
{
  m_animation->setDirty(false);
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"script",
    "fps 30\nframes 31\nloop 2 31\n1 | position | 0 | 43.5 | 0 |\n2 | rShldr | -90 | 0 | -20 |\n0.5s | rForeArm | 0 | 110 | 0 | ease-out-overshoot\n31 | rShldr | 0 | 0 | 0 | linear\n31 | lShin | 170 | 0 | 0 |\n"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frames"].toInt(), 31);
  QCOMPARE(answer["fps"].toInt(), 30);
  QCOMPARE(answer["loop_in"].toInt(), 2);
  QCOMPARE(answer["loop_out"].toInt(), 31);
  QCOMPARE(answer["frame"].toInt(), 2);
  QCOMPARE(answer["keys"].toInt(), 5);
  QCOMPARE(answer["outside_limits"].toArray(), QJsonArray{"lShin"});
  QCOMPARE(answer["note"].toString(), QString("Some angles are past the joint's limits; they were kept. check_animation lists them."));

  // the keys are there, the same as set_pose would show them
  answer = run(R"({"command":"keys","joint":"rForeArm"})");
  QCOMPARE(answer["frames"].toArray(), (QJsonArray{1, 16}));
  QCOMPARE(answer["easing"].toObject()["16"].toString(), QString("ease-out-overshoot"));
  answer = run(R"({"command":"get_pose","frame":2})");
  QCOMPARE(answer["joints"].toObject()["rShldr"].toArray(), (QJsonArray{-90, 0, -20}));

  // and read back as the same table
  answer = run(R"({"command":"motion_script"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["rows"].toInt(), 5);
  QCOMPARE(answer["script"].toString(), QString(
    "# PinglyMotion motion script 1\n"
    "# frame = seconds x 30 + 1. Angles in degrees, position in inches. Easing: the movement into the key.\n"
    "fps 30\nframes 31\nloop 2 31\n\n"
    "frame | joint | x | y | z | easing\n"
    "1 | position | 0 | 43.5 | 0 |\n"
    "2 | rShldr | -90 | 0 | -20 | ease-in-out\n"
    "16 | rForeArm | 0 | 110 | 0 | ease-out-overshoot\n"
    "31 | rShldr | 0 | 0 | 0 | linear\n"
    "31 | lShin | 170 | 0 | 0 | ease-in-out\n"));
  QVERIFY(!answer.contains("custom"));

  answer = run(R"({"command":"motion_script","joints":["rForeArm","position"]})");
  QCOMPARE(answer["rows"].toInt(), 2);
  QVERIFY(answer["script"].toString().endsWith("1 | position | 0 | 43.5 | 0 |\n16 | rForeArm | 0 | 110 | 0 | ease-out-overshoot\n"));
  answer = run(R"({"command":"motion_script","joints":["elbow"]})");
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(answer["error"].toString().startsWith("Unknown joint \"elbow\". Did you mean: "));
  answer = run(R"({"command":"motion_script","joints":"rShldr"})");
  QCOMPARE(answer["error"].toString(), QString("\"joints\" must be a list of joint names, for example [\"rShldr\", \"rForeArm\"], or position for the hip position."));

  // a second load is refused while the first is not saved, and nothing changes
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"script", "frames 5\n3 | head | 0 | 10 | 0 |\n"}});
  QCOMPARE(answer["ok"].toBool(), false);
  QCOMPARE(answer["error"].toString(), QString("There are unsaved changes. Save with save_file first, or ask the user to save or close them in PinglyMotion."));
  QCOMPARE(m_animation->getNumberOfFrames(), 31);
}

void ControlTest::loadMotionScriptRefusesBadScripts()
{
  m_animation->setDirty(false);
  const Animation::Snapshot before = m_animation->snapshot();
  QJsonObject answer = run(R"({"command":"load_motion_script"})");
  QCOMPARE(answer["error"].toString(), QString("\"script\" must be the motion script as text."));
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"script", "frames 10\n2 | head | 0 | up | 0 |\n12 | head | 0 | 1 | 0 |\n"}});
  QCOMPARE(answer["ok"].toBool(), false);
  QCOMPARE(answer["error"].toString(), QString("The motion script was not loaded, nothing changed:\nLine 2: \"up\" is not a number for y: write a number from -360 to 360."));
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"script", "frames 10\n2 | rshldr | 0 | 1 | 0 |\n"}});
  QCOMPARE(answer["error"].toString(), QString("The motion script was not loaded, nothing changed:\nLine 2: unknown joint \"rshldr\". Did you mean: rShldr?"));
  QVERIFY(m_animation->snapshot() == before);
}

// issue 129: mode merge puts a table on top of the open animation; what it does not name stays
void ControlTest::loadMotionScriptMergesOnTopOfTheOpenAnimation()
{
  m_animation->setDirty(false);
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"script",
    "fps 30\nframes 31\nloop 2 31\n1 | position | 0 | 43.5 | 0 |\n2 | rShldr | -90 | 0 | -20 |\n16 | rForeArm | 0 | 110 | 0 | ease-out-overshoot\n31 | rShldr | 0 | 0 | 0 | linear\n"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  // the open animation has unsaved changes: merge works anyway, and is one change
  QVERIFY(m_api->execute(QJsonObject{{"command", "motion_script"}})["ok"].toBool());
  const Animation::Snapshot before = m_animation->snapshot();
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"mode", "merge"}, {"script",
    "frames 40\n10 | rShldr | -45 | 0 | 0 | linear\n16 | rForeArm | 0 | 90 | 0 |\n5 | lShin | 170 | 0 | 0 |\n"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["mode"].toString(), QString("merge"));
  QCOMPARE(answer["keys"].toInt(), 3);
  QCOMPARE(answer["added"].toInt(), 2);
  QCOMPARE(answer["changed"].toInt(), 1);
  QCOMPARE(answer["frames"].toInt(), 40);
  QCOMPARE(answer["loop_out"].toInt(), 40);
  QCOMPARE(answer["outside_limits"].toArray(), QJsonArray{"lShin"});
  QCOMPARE(answer["note"].toString(), QString("Some angles are past the joint's limits; they were kept. check_animation lists them."));

  answer = run(R"({"command":"motion_script"})");
  QCOMPARE(answer["script"].toString(), QString(
    "# PinglyMotion motion script 1\n"
    "# frame = seconds x 30 + 1. Angles in degrees, position in inches. Easing: the movement into the key.\n"
    "fps 30\nframes 40\nloop 2 40\n\n"
    "frame | joint | x | y | z | easing\n"
    "1 | position | 0 | 43.5 | 0 |\n"
    "2 | rShldr | -90 | 0 | -20 | ease-in-out\n"
    "5 | lShin | 170 | 0 | 0 | ease-in-out\n"
    "10 | rShldr | -45 | 0 | 0 | linear\n"
    "16 | rForeArm | 0 | 90 | 0 | ease-out-overshoot\n"
    "31 | rShldr | 0 | 0 | 0 | ease-in-out\n"));

  // one Undo step puts everything back
  const Animation::Snapshot after = m_animation->snapshot();
  QVERIFY(after != before);
  m_animation->restore(before);
  QCOMPARE(m_animation->getNumberOfFrames(), 31);
  QVERIFY(m_animation->snapshot() == before);

  // the same table again changes nothing
  m_animation->restore(after);
  m_animation->setDirty(false);
  answer = run(R"({"command":"motion_script"})");
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"mode", "merge"}, {"script", answer["script"].toString()}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["added"].toInt(), 0);
  QCOMPARE(answer["changed"].toInt(), 0);
  QVERIFY(m_animation->snapshot() == after);
  QVERIFY(!m_animation->dirty());
}

void ControlTest::loadMotionScriptMergeRefusesBadRequests()
{
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"mode", "add"}, {"script", "frames 5\n"}});
  QCOMPARE(answer["error"].toString(), QString("\"mode\" must be \"replace\" (a new animation, the default) or \"merge\" (on top of the open animation)."));
  m_animation->setDirty(false);
  const Animation::Snapshot before = m_animation->snapshot();
  // frame 1 is locked in these tests: a row there that would change it is refused
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"mode", "merge"}, {"script", "1 | head | 0 | 10 | 0 |\n"}});
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY(answer["error"].toString().startsWith("The motion script was not merged, nothing changed:\nLine 1: frame 1 is protected"));
  answer = m_api->execute(QJsonObject{{"command", "load_motion_script"}, {"mode", "merge"}, {"script", "3 | hed | 0 | 10 | 0 |\n"}});
  QVERIFY(answer["error"].toString().startsWith("The motion script was not merged, nothing changed:\nLine 1: unknown joint \"hed\"."));
  QVERIFY(m_animation->snapshot() == before);
  QVERIFY(!m_animation->dirty());
}

void ControlTest::checkAnimationFindsNothingMoving()
{
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["errors"].toInt(), 1);
  QCOMPARE(checksOf(answer), QStringList{"nothing_moves"});
  QCOMPARE(finding(answer, "nothing_moves")["severity"].toString(), QString("error"));
  QCOMPARE(answer["summary"].toString(), QString("1 error, 0 warnings: nothing moves."));
  QCOMPARE(answer["frames"].toInt(), 30);
  QCOMPARE(answer["seconds"].toDouble(), 0.93);
}

// the same arm lift as describeMotionOfAHandMadeArmLift: nothing wrong, the
// joints that never move are noted
void ControlTest::checkAnimationPassesAnArmLift()
{
  runAll({R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,90]}})",
          R"({"command":"set_pose","frame":20,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_frame","frame":5})"});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_animation->getFrame(), 4);   // never moves the current frame
  QCOMPARE(answer["errors"].toInt(), 0);
  QCOMPARE(answer["warnings"].toInt(), 0);
  QCOMPARE(checksOf(answer), QStringList{"dropped_joints"});
  QCOMPARE(finding(answer, "dropped_joints")["joints"].toArray().size(), 18);
  QVERIFY(!finding(answer, "dropped_joints")["joints"].toArray().contains("lShldr"));
  QCOMPARE(answer["summary"].toString(), QString("No errors or warnings; notes: 18 joints left out."));
  QCOMPARE(answer["passed"].toArray(),
           (QJsonArray{"length", "nothing_moves", "frame1_posed", "joint_limits", "finger_backwards", "thumb_range", "finger_crossing",
                       "fingers_missing", "hip_offset", "foot_under_floor", "floating",
                       "foot_sliding", "jerk", "dead_start", "loop_seam", "identical_keys"}));
}

void ControlTest::checkAnimationFindsTooLong()
{
  // 1900 frames at 30 per second: (1900 - 2) / 30 = 63.3 s, as the .anim export counts
  runAll({R"({"command":"set_frame_count","frames":1900})",
          R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,40]}})"});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject length = finding(answer, "length");
  QCOMPARE(length["severity"].toString(), QString("error"));
  QCOMPARE(length["seconds"].toDouble(), 63.27);
  QVERIFY(answer["summary"].toString().startsWith("1 error, "));
  QVERIFY(answer["summary"].toString().contains("too long (63.3 s)"));
}

void ControlTest::checkAnimationFindsFrameOnePosed()
{
  UserSettings::setProtectFirstFrame(false);
  runAll({R"({"command":"set_pose","frame":1,"joints":{"lShin":[60,0,0]}})",
          R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,40]}})"});
  UserSettings::setProtectFirstFrame(true);
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject posed = finding(answer, "frame1_posed");
  QCOMPARE(posed["severity"].toString(), QString("warning"));
  QCOMPARE(posed["joints"].toArray(), QJsonArray{"lShin"});
  QVERIFY(posed["message"].toString().contains("left knee keeps the frame-1 angle"));
}

void ControlTest::checkAnimationFindsJointLimits()
{
  // with the limits off, set_pose does not cut the angle; the check still knows the limit
  UserSettings::setJointLimits(false);
  runAll({R"({"command":"set_pose","frame":10,"joints":{"lShin":[-40,0,0]}})"});
  UserSettings::setJointLimits(true);
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject limits = finding(answer, "joint_limits");
  QCOMPARE(limits["severity"].toString(), QString("warning"));
  QCOMPARE(limits["count"].toInt(), 1);
  const QJsonObject key = limits["keys"].toArray().first().toObject();
  QCOMPARE(key["joint"].toString(), QString("lShin"));
  QCOMPARE(key["frame"].toInt(), 10);
  QCOMPARE(key["axis"].toString(), QString("X"));
  QCOMPARE(key["degrees"].toDouble(), -40.0);
  QVERIFY(key["limit"].toDouble() > -40.0);
}

// the hip lowered 10 inches with straight legs puts the feet under the floor;
// raised 10 inches for 2 seconds, the figure floats
void ControlTest::checkAnimationFindsFeetUnderAndOverTheFloor()
{
  const QVector3D start = m_animation->getNode(0)->frameData(0).position();
  runAll({R"({"command":"set_frame_count","frames":90})",
          QString(R"({"command":"set_position","frame":10,"x":%1,"y":%2,"z":%3})").arg(start.x()).arg(start.y() - 10).arg(start.z()),
          QString(R"({"command":"set_position","frame":20,"x":%1,"y":%2,"z":%3})").arg(start.x()).arg(start.y() + 10).arg(start.z()),
          QString(R"({"command":"set_position","frame":90,"x":%1,"y":%2,"z":%3})").arg(start.x()).arg(start.y() + 10).arg(start.z())});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  const QJsonObject under = finding(answer, "foot_under_floor");
  QCOMPARE(under["severity"].toString(), QString("warning"));
  QCOMPARE(under["inches"].toDouble(), 10.0);
  const QJsonObject first = under["frames"].toArray().first().toObject();
  QVERIFY(first["from"].toInt() <= 10 && first["to"].toInt() >= 10);

  const QJsonObject floating = finding(answer, "floating");
  QCOMPARE(floating["severity"].toString(), QString("warning"));
  QCOMPARE(floating["frames"].toArray().last().toObject()["to"].toInt(), 90);
}

// the hip moved 30 inches sideways in 8 frames with straight legs: the planted feet slide
void ControlTest::checkAnimationFindsFootSliding()
{
  const QVector3D start = m_animation->getNode(0)->frameData(0).position();
  runAll({QString(R"({"command":"set_position","frame":2,"x":%1,"y":%2,"z":%3})").arg(start.x()).arg(start.y()).arg(start.z()),
          QString(R"({"command":"set_position","frame":10,"x":%1,"y":%2,"z":%3})").arg(start.x() + 30).arg(start.y()).arg(start.z())});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject sliding = finding(answer, "foot_sliding");
  QCOMPARE(sliding["severity"].toString(), QString("warning"));
  QCOMPARE(sliding["frames"].toArray(),
           (QJsonArray{QJsonObject{{"from", 2}, {"to", 10}, {"foot", "left"}, {"what", "glides"}, {"inches", 30}},
                       QJsonObject{{"from", 2}, {"to", 10}, {"foot", "right"}, {"what", "glides"}, {"inches", 30}}}));
  QCOMPARE(sliding["glides"].toInt(), 2);
  QCOMPARE(sliding["strays"].toInt(), 0);

  // keep_feet_still lifts both gliding feet into a low step; then the check passes
  const QJsonObject kept = run(R"({"command":"keep_feet_still"})");
  QVERIFY2(kept["ok"].toBool(), qPrintable(QJsonDocument(kept).toJson()));
  QCOMPARE(kept["lifted"].toInt(), 2);
  QVERIFY(kept["held"].toInt() >= 2);
  QVERIFY(kept["changed_joints"].toInt() >= 2);
  const QJsonObject again = run(R"({"command":"check_animation"})");
  QVERIFY2(again["passed"].toArray().contains("foot_sliding"), qPrintable(QJsonDocument(again).toJson()));
}

// keep_feet_still on an animation where nothing slides changes nothing
void ControlTest::keepFeetStillLeavesStillFeet()
{
  const QJsonObject kept = run(R"({"command":"keep_feet_still"})");
  QVERIFY2(kept["ok"].toBool(), qPrintable(QJsonDocument(kept).toJson()));
  QCOMPARE(kept["lifted"].toInt(), 0);
  QCOMPARE(kept["changed_joints"].toInt(), 0);
  QVERIFY(kept.contains("note"));
}

void ControlTest::checkAnimationFindsHipOffset()
{
  const QVector3D start = m_animation->getNode(0)->frameData(0).position();
  runAll({QString(R"({"command":"set_position","frame":10,"x":%1,"y":%2,"z":%3})").arg(start.x()).arg(start.y()).arg(start.z() + 250)});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject hip = finding(answer, "hip_offset");
  QCOMPARE(hip["severity"].toString(), QString("error"));
  QCOMPARE(hip["inches"].toDouble(), 250.0);
  QVERIFY(hip["frame"].toInt() >= 10);
}

// the left arm jumps 60 degrees from frame 10 to 11 and stays up, so the
// loop also jumps back from frame 30 to frame 2
void ControlTest::checkAnimationFindsJerkAndLoopSeam()
{
  runAll({R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_pose","frame":11,"joints":{"lShldr":[0,0,60]}})"});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject jerk = finding(answer, "jerk");
  QCOMPARE(jerk["severity"].toString(), QString("warning"));
  QCOMPARE(jerk["count"].toInt(), 1);
  QCOMPARE(jerk["jumps"].toArray().first().toObject(),
           (QJsonObject{{"joint", "lShldr"}, {"from", 10}, {"to", 11}, {"degrees", 60.0}}));

  const QJsonObject seam = finding(answer, "loop_seam");
  QCOMPARE(seam["severity"].toString(), QString("warning"));
  QCOMPARE(seam["seam"].toString(), QString("jump"));
  QCOMPARE(seam["loop_in"].toInt(), 2);
  QCOMPARE(seam["loop_out"].toInt(), 30);
  QVERIFY(seam["message"].toString().contains("left shoulder 60 degrees"));
}

void ControlTest::checkAnimationFindsDeadStart()
{
  runAll({R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_pose","frame":20,"joints":{"lShldr":[0,0,0]}})",
          R"({"command":"set_pose","frame":30,"joints":{"lShldr":[0,0,40]}})"});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject dead = finding(answer, "dead_start");
  QCOMPARE(dead["severity"].toString(), QString("warning"));
  QCOMPARE(dead["frames"].toObject(), (QJsonObject{{"from", 2}, {"to", 20}}));
  QCOMPARE(dead["seconds"].toDouble(), 0.6);
}

void ControlTest::checkAnimationFindsIdenticalKeys()
{
  runAll({R"({"command":"set_pose","frame":2,"joints":{"lShldr":[0,0,30]}})",
          R"({"command":"set_pose","frame":5,"joints":{"lShldr":[0,0,30]}})",
          R"({"command":"set_pose","frame":8,"joints":{"lShldr":[0,0,30]}})",
          R"({"command":"set_pose","frame":20,"joints":{"lShldr":[0,0,0]}})"});
  const QJsonObject answer = run(R"({"command":"check_animation"})");
  const QJsonObject same = finding(answer, "identical_keys");
  QCOMPARE(same["severity"].toString(), QString("note"));
  QCOMPARE(same["count"].toInt(), 1);
  QCOMPARE(same["joints"].toArray(), (QJsonArray{QJsonObject{{"joint", "lShldr"}, {"keys", 1}}}));
}

// the bundled and test files: no crash, finite numbers; the CMU walk has no error
// WP-02 task C5: fingers bent backwards, the thumb out of range and fingers
// left out are warnings, never errors; a preset alone gives none of them
void ControlTest::checkAnimationFindsFingerProblems()
{
  // a whole preset on both hands: no finger warning
  runAll({R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,40]}})",
          R"({"command":"set_hand","hand":"both","preset":"Tight Grip","frame":10})",
          R"({"command":"set_hand","hand":"both","preset":"Thumbs Up","frame":20})"});
  QJsonObject answer = run(R"({"command":"check_animation"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  for (const QString& check : {QStringLiteral("finger_backwards"), QStringLiteral("thumb_range"), QStringLiteral("finger_crossing"),
                               QStringLiteral("fingers_missing")})
    QVERIFY2(answer["passed"].toArray().contains(check), qPrintable(check + " " + QJsonDocument(answer).toJson()));

  // the middle finger's base joint of the left hand bent 40 degrees backwards (left bend is Z
  // negative; the joint limits allow up to 45 backwards there, a hand about 30)
  runAll({R"({"command":"set_pose","frame":25,"joints":{"mHandMiddle1Left":[0,0,40]}})"});
  answer = run(R"({"command":"check_animation"})");
  QJsonObject back = finding(answer, "finger_backwards");
  QCOMPARE(back["severity"].toString(), QString("warning"));
  QCOMPARE(back["joints"].toArray().first().toObject()["joint"].toString(), QString("mHandMiddle1Left"));
  QCOMPARE(back["joints"].toArray().first().toObject()["degrees"].toDouble(), -40.0);
  QVERIFY2(back["message"].toString().startsWith("1 finger joint bends backwards further than a hand can, first mHandMiddle1Left at frame "),
           qPrintable(back["message"].toString()));
  QCOMPARE(answer["errors"].toInt(), 0);

  // the thumb's outer joint of the right hand bent 90 degrees backwards
  runAll({R"({"command":"set_pose","frame":25,"joints":{"mHandThumb3Right":[0,0,-90]}})"});
  answer = run(R"({"command":"check_animation"})");
  const QJsonObject thumb = finding(answer, "thumb_range");
  QCOMPARE(thumb["severity"].toString(), QString("warning"));
  QCOMPARE(thumb["joints"].toArray().first().toObject()["joint"].toString(), QString("mHandThumb3Right"));
  QVERIFY2(thumb["message"].toString().contains("Use set_hand with a thumb word"), qPrintable(thumb["message"].toString()));
  QCOMPARE(answer["errors"].toInt(), 0);

  // crossed fingers for luck on the right hand (as tests/assistant/fingers.py): frames 26 to 30 only
  runAll({R"({"command":"set_hand","hand":"right","bend":0,"frame":26})",
          R"({"command":"set_pose","frame":28,"joints":{"mHandMiddle1Right":[0,22,0],"mHandIndex1Right":[0,-22,0]}})"});
  answer = run(R"({"command":"check_animation"})");
  const QJsonObject crossing = finding(answer, "finger_crossing");
  QCOMPARE(crossing["severity"].toString(), QString("warning"));
  const QJsonObject first = crossing["crossings"].toArray().first().toObject();
  QCOMPARE(first["hand"].toString(), QString("right hand"));
  QCOMPARE(first["fingers"].toString(), QString("index crosses middle"));
  QVERIFY2(first["frames"].toObject()["from"].toInt() > 26 && first["frames"].toObject()["to"].toInt() == 30, qPrintable(QJsonDocument(first).toJson()));
  QVERIFY2(crossing["message"].toString().startsWith("Fingertips cross: right hand: index crosses middle (first on frames "),
           qPrintable(crossing["message"].toString()));
  QCOMPARE(answer["errors"].toInt(), 0);
}

// a fresh animation with only the index finger of the left hand animated: the
// other four fingers of that hand are missing; the right hand is not animated at all
void ControlTest::describeMotionFollowsTheFingers()
{
  runAll({R"({"command":"set_hand","hand":"left","bend":{"index":80},"frame":20})"});
  QJsonObject check = run(R"({"command":"check_animation"})");
  const QJsonObject missing = finding(check, "fingers_missing");
  QCOMPARE(missing["severity"].toString(), QString("warning"));
  QCOMPARE(missing["hands"].toArray(),
           (QJsonArray{QJsonObject{{"hand", "left hand"}, {"fingers", QJsonArray{"thumb", "middle", "ring", "pinky"}}}}));
  QVERIFY2(missing["message"].toString().startsWith("Some fingers are not in the animation: the thumb, middle, ring, pinky of the left hand never move"),
           qPrintable(missing["message"].toString()));

  // describe_motion: the index closes from 0 to 80 over frames 1 to 20, then all close to 100 at frame 30
  runAll({R"({"command":"set_hand","hand":"left","preset":"Tight Grip","frame":30})"});
  const QJsonObject answer = run(R"({"command":"describe_motion","from":1,"to":30})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject left = answer["hands"].toObject()["lHand"].toObject();
  const QJsonObject right = answer["hands"].toObject()["rHand"].toObject();
  QVERIFY(left["moves"].toBool());
  QVERIFY(!right["moves"].toBool());
  QCOMPARE(left["bend"].toObject()["index"].toObject()["from"].toInt(), 0);
  QCOMPARE(left["bend"].toObject()["index"].toObject()["to"].toInt(), 100);
  QCOMPARE(left["bend"].toObject()["middle"].toObject()["from"].toInt(), 0);
  QCOMPARE(left["bend"].toObject()["middle"].toObject()["max"].toInt(), 100);
  QCOMPARE(right["line"].toString(), QString("right fingers hold still"));
  QVERIFY2(left["line"].toString().startsWith("left fingers: bend thumb 0 to "), qPrintable(left["line"].toString()));
  // the closed fingers lie on the palm at the end, measured on the world positions
  bool onPalm = false;
  for (const QJsonValue& v : left["contacts"].toArray())
    if (v.toObject()["what"].toString() == "middle tip on the palm")
    {
      onPalm = true;
      QCOMPARE(v.toObject()["to"].toInt(), 30);
      QVERIFY(v.toObject()["from"].toInt() > 20);
    }
  QVERIFY2(onPalm, qPrintable(QJsonDocument(left).toJson()));
  QVERIFY2(answer["summary"].toString().contains("left fingers: bend"), qPrintable(answer["summary"].toString()));
  QVERIFY(!answer["summary"].toString().contains("right fingers"));
}

void ControlTest::checkAnimationOfFiles()
{
  const QStringList files = {
    PINGLYMOTION_TOOLS "/../examples/jump.dingle", PINGLYMOTION_TOOLS "/../examples/throne.dingle",
    PINGLYMOTION_TOOLS "/../tests/motions/cmu_02_01_walk.bvh",
    PINGLYMOTION_TOOLS "/../tests/data/generated/edge_one_frame.bvh", PINGLYMOTION_TOOLS "/../tests/data/generated/edge_all_identity.bvh",
    PINGLYMOTION_TOOLS "/../tests/data/generated/edge_extreme_rotations.bvh", PINGLYMOTION_TOOLS "/../tests/data/generated/edge_wrap_180.bvh",
    PINGLYMOTION_TOOLS "/../tests/data/generated/edge_large_translation.bvh", PINGLYMOTION_TOOLS "/../tests/data/generated/edge_max_frame_time.bvh",
    PINGLYMOTION_TOOLS "/../tests/data/generated/edge_loop_one_frame.bvh",
  };
  for (const QString& file : files)
  {
    BVH bvh;
    Animation animation(&bvh, file);
    FakeHost host(&animation);
    ControlApi api(&host);
    const QJsonObject answer = api.execute(QJsonObject{{"command", "check_animation"}});
    QVERIFY2(answer["ok"].toBool(), qPrintable(file + ": " + answer["error"].toString()));
    QVERIFY2(!answer["summary"].toString().isEmpty(), qPrintable(file));
    const QByteArray text = QJsonDocument(answer).toJson(QJsonDocument::Compact);
    QVERIFY2(!text.contains("null") && !text.contains("nan") && !text.contains(":inf"), qPrintable(file));
    QCOMPARE(answer["findings"].toArray().size() + answer["passed"].toArray().size() >= 12, true);

    if (file.endsWith("cmu_02_01_walk.bvh")) QCOMPARE(answer["errors"].toInt(), 0);
    if (file.endsWith("edge_one_frame.bvh")) QCOMPARE(checksOf(answer).first(), QString("nothing_moves"));
    if (file.endsWith("edge_large_translation.bvh")) QVERIFY(checksOf(answer).contains("hip_offset"));
  }
}

// export_anim: the jump example through the command, read back with the .anim reader
static QByteArray readAll(const QString& path)
{
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// WP-02 task C6: finger_priority and joint_priority, as the export dialog's Finger priority
void ControlTest::exportAnimGivesFingersTheirOwnPriority()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  FakeHost host(m_animation);
  ControlApi api(&host);
  api.setWorkFolder(dir.path());
  auto call = [&api](const QString& json) { return api.execute(QJsonDocument::fromJson(json.toUtf8()).object()); };
  QVERIFY(call(R"({"command":"set_pose","frame":10,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());
  QVERIFY(call(R"({"command":"set_hand","hand":"both","preset":"Tight Grip","frame":10})")["ok"].toBool());

  QJsonObject answer = call(R"({"command":"export_anim","path":"grip.anim","priority":3,"finger_priority":5,"joint_priority":{"lShldr":4,"mHandThumb1Right":2}})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["priority"].toInt(), 3);
  QCOMPARE(answer["finger_priority"].toInt(), 5);
  QCOMPARE(answer["joint_priority"].toObject(), (QJsonObject{{"mShoulderLeft", 4}, {"mHandThumb1Right", 2}}));
  const AnimImport::Result read = AnimImport::parse(readAll(dir.filePath("grip.anim")));
  QVERIFY2(read.ok(), qPrintable(read.error));
  QHash<QString, int> priority;
  for (const AnimImport::Joint& joint : read.motion->joints) priority[joint.name] = joint.priority;
  QCOMPARE(read.motion->basePriority, 3);
  QCOMPARE(priority.value("mPelvis"), 3);
  QCOMPARE(priority.value("mShoulderLeft"), 4);
  QCOMPARE(priority.value("mHandIndex2Left"), 5);
  QCOMPARE(priority.value("mHandPinky3Right"), 5);
  QCOMPARE(priority.value("mHandThumb1Right"), 2);

  // without finger_priority the fingers get the priority
  answer = call(R"({"command":"export_anim","path":"plain.anim","priority":4})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["finger_priority"].toInt(), 4);
  QVERIFY(!answer.contains("joint_priority"));

  // mistakes are refused and write nothing
  QCOMPARE(call(R"({"command":"export_anim","path":"a.anim","finger_priority":7})")["error"].toString(),
           QString("\"finger_priority\" must be a whole number from 0 to 6 (the priority of the 30 finger joints)."));
  QVERIFY(!call(R"({"command":"export_anim","path":"a.anim","finger_priority":2.5})")["ok"].toBool());
  QVERIFY(!call(R"({"command":"export_anim","path":"a.anim","joint_priority":[1]})")["ok"].toBool());
  QVERIFY(call(R"({"command":"export_anim","path":"a.anim","joint_priority":{"nosuchjoint":3}})")["error"].toString().startsWith("\"joint_priority\": "));
  QCOMPARE(call(R"({"command":"export_anim","path":"a.anim","joint_priority":{"lShldr":"high"}})")["error"].toString(),
           QString("\"joint_priority\": the priority of lShldr must be a whole number from 0 to 6."));
  QVERIFY(!QFileInfo::exists(dir.filePath("a.anim")));
}

// WP-11: layer true writes only the joints that move, with priority 5 unless one is given
void ControlTest::exportAnimAsALayer()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  FakeHost host(m_animation);
  ControlApi api(&host);
  api.setWorkFolder(dir.path());
  auto call = [&api](const QString& json) { return api.execute(QJsonDocument::fromJson(json.toUtf8()).object()); };
  QCOMPARE(call(R"({"command":"export_anim","path":"a.anim","layer":"yes"})")["error"].toString(),
           QString("\"layer\" must be true or false."));
  QVERIFY(call(R"({"command":"set_pose","frame":10,"joints":{"abdomen":[0,0,12],"head":[0,20,0]}})")["ok"].toBool());

  QJsonObject answer = call(R"({"command":"export_anim","path":"sway.anim","layer":true})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["layer"].toBool(), true);
  QCOMPARE(answer["priority"].toInt(), 5);
  QCOMPARE(answer["joints_written"].toInt(), 2);
  const AnimImport::Result read = AnimImport::parse(readAll(dir.filePath("sway.anim")));
  QVERIFY2(read.ok(), qPrintable(read.error));
  QStringList names;
  for (const AnimImport::Joint& joint : read.motion->joints) names << joint.name;
  QCOMPARE(names, (QStringList{"mTorso", "mHead"}));                       // no mPelvis
  QCOMPARE(read.motion->basePriority, 5);

  // a priority that is given wins; without layer the pelvis is written as before
  answer = call(R"({"command":"export_anim","path":"sway6.anim","layer":true,"priority":6})");
  QCOMPARE(answer["priority"].toInt(), 6);
  answer = call(R"({"command":"export_anim","path":"whole.anim"})");
  QCOMPARE(answer["layer"].toBool(), false);
  QCOMPARE(answer["priority"].toInt(), 2);
  QCOMPARE(answer["joints_written"].toInt(), 3);
}

// WP-11: dance_preview asks the host to put a dance under the animation, inside the work folder only
void ControlTest::dancePreviewCommand()
{
  class DanceHost : public FakeHost
  {
    public:
      using FakeHost::FakeHost;
      ControlResult setDancePreview(const QString& path) override
      {
        if (path.endsWith("broken.bvh")) return {"The file is broken."};
        dance = path.isEmpty() ? QString() : QFileInfo(path).fileName();
        asked << path;
        return {};
      }
      QString dancePreview() override { return dance; }
      QString dance;
      QStringList asked;
  };
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  for (const char* name : {"salsa.bvh", "salsa.anim", "broken.bvh", "salsa.txt"})
  {
    QFile file(dir.filePath(name));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("x");
  }
  DanceHost host(m_animation);
  ControlApi api(&host);
  api.setWorkFolder(dir.path());
  auto call = [&api](const QString& json) { return api.execute(QJsonDocument::fromJson(json.toUtf8()).object()); };

  QCOMPARE(call(R"({"command":"dance_preview"})")["error"].toString(), QString("Give either \"path\" (the dance) or \"off\": true."));
  QCOMPARE(call(R"({"command":"dance_preview","path":"salsa.bvh","off":true})")["error"].toString(),
           QString("Give either \"path\" (the dance) or \"off\": true."));
  QCOMPARE(call(R"({"command":"dance_preview","off":false})")["error"].toString(), QString("\"off\" must be true."));
  QCOMPARE(call(R"({"command":"dance_preview","path":"salsa.txt"})")["error"].toString(),
           QString("Only .dingle, .bvh, .avm and .anim files can be a dance."));
  QVERIFY(!call(R"({"command":"dance_preview","path":"../salsa.bvh"})")["ok"].toBool());
  QVERIFY(!call(R"({"command":"dance_preview","path":"missing.bvh"})")["ok"].toBool());
  QCOMPARE(call(R"({"command":"dance_preview","path":"broken.bvh"})")["error"].toString(), QString("The file is broken."));
  QVERIFY(host.asked.isEmpty());

  QJsonObject answer = call(R"({"command":"dance_preview","path":"salsa.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["dance"].toString(), QString("salsa.bvh"));
  QCOMPARE(answer["layer_joints"].toArray(), QJsonArray());
  QCOMPARE(answer["hip_position"].toBool(), false);
  QCOMPARE(host.asked.last(), QDir(dir.path()).filePath("salsa.bvh"));

  QVERIFY(call(R"({"command":"set_pose","frame":5,"joints":{"hip":[0,0,9]}})")["ok"].toBool());
  answer = call(R"({"command":"dance_preview","path":"salsa.anim"})");
  QCOMPARE(answer["dance"].toString(), QString("salsa.anim"));
  QCOMPARE(answer["layer_joints"].toArray(), QJsonArray{"hip"});

  answer = call(R"({"command":"dance_preview","off":true})");
  QVERIFY(answer["ok"].toBool());
  QVERIFY(answer["dance"].isNull());
  QCOMPARE(host.asked.last(), QString());

  // the plain host has no 3D view
  FakeHost plain(m_animation);
  ControlApi plainApi(&plain);
  plainApi.setWorkFolder(dir.path());
  QCOMPARE(plainApi.execute(QJsonObject{{"command", "dance_preview"}, {"off", true}})["error"].toString(),
           QString("The dance preview needs the PinglyMotion window."));
}

void ControlTest::exportAnimWritesTheJump()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  BVH bvh;
  Animation animation(&bvh, PINGLYMOTION_TOOLS "/../examples/jump.dingle");
  const int frames = animation.getNumberOfFrames();
  QVERIFY(frames > 10);
  animation.setLoopInPoint(2);              // frame 3 as the program shows it
  animation.setLoopOutPoint(frames - 2);    // the frame before the last
  FakeHost host(&animation);
  ControlApi api(&host);
  api.setWorkFolder(dir.path());

  const QJsonObject answer = api.execute(QJsonObject{{"command", "export_anim"}, {"path", "jump.anim"}, {"priority", 4},
                                                     {"loop", true}, {"ease_in", 0.5}, {"ease_out", 0.25}, {"hand_pose", "fist"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QString file = dir.filePath("jump.anim");
  QCOMPARE(answer["file"].toString(), QStringLiteral("jump.anim"));  // the file name only, no folder
  const QByteArray bytes = readAll(file);
  QCOMPARE(answer["bytes"].toInt(), int(bytes.size()));
  QCOMPARE(answer["priority"].toInt(), 4);
  QCOMPARE(answer["hand_pose"].toString(), QString("Fist"));
  QCOMPARE(answer["loop_in"].toInt(), 3);
  QCOMPARE(answer["loop_out"].toInt(), frames - 1);
  QVERIFY(answer["joints_written"].toInt() > 0);
  QVERIFY(answer["warnings"].isArray());

  const AnimImport::Result read = AnimImport::parse(bytes);
  QVERIFY2(read.ok(), qPrintable(read.error));
  const AnimImport::Motion& motion = *read.motion;
  const double frameTime = animation.frameTime();
  // frame 1 is the reference pose and is not played
  const double seconds = (frames - 2) * frameTime;
  QVERIFY2(qAbs(motion.duration - seconds) <= frameTime + 1e-4, qPrintable(QString("%1 vs %2").arg(motion.duration).arg(seconds)));
  QCOMPARE(qRound(answer["seconds"].toDouble() * 100), qRound(seconds * 100));
  QCOMPARE(motion.basePriority, 4);
  QVERIFY(motion.loop);
  QVERIFY(qAbs(motion.loopIn - 1 * frameTime) < 1e-3);
  QVERIFY(qAbs(motion.loopOut - (frames - 3) * frameTime) < 1e-3);
  QVERIFY(qAbs(motion.easeIn - 0.5) < 1e-4);
  QVERIFY(qAbs(motion.easeOut - 0.25) < 1e-4);
  QCOMPARE(motion.handPose, AnimExportUi::handPoseNames().indexOf("Fist"));
  QCOMPARE(motion.handPose, 3);
  QCOMPARE(int(motion.joints.size()), answer["joints_written"].toInt());
}

// the same options through the command and through the exporter (as the menu calls it) give the same bytes
void ControlTest::exportAnimMatchesTheExporter()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  BVH bvh;
  Animation animation(&bvh, PINGLYMOTION_TOOLS "/../examples/jump.dingle");
  FakeHost host(&animation);
  ControlApi api(&host);
  api.setWorkFolder(dir.path());

  const QJsonObject answer = api.execute(QJsonObject{{"command", "export_anim"}, {"path", "same.anim"}, {"priority", 3},
                                                     {"loop", true}, {"hand_pose", "Pointing, right hand only"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  AnimExportUi::Settings settings;
  settings.priority = 3;
  settings.loop = true;
  settings.handPose = 8;
  BVH other;
  const AnimFile::Animation model = other.snapshot(&animation, AnimFile::Format::Bvh);
  const AnimExport::Result direct = AnimExport::write(model, AnimExportUi::toOptions(settings, model.frameTime,
                                                                                   animation.getLoopInPoint(), animation.getLoopOutPoint()));
  QVERIFY(direct.ok());
  QCOMPARE(readAll(dir.filePath("same.anim")), direct.bytes);

  // the defaults are the dialog's defaults
  QVERIFY(api.execute(QJsonObject{{"command", "export_anim"}, {"path", "plain.anim"}})["ok"].toBool());
  const AnimExport::Result plain = AnimExport::write(model, AnimExportUi::toOptions(AnimExportUi::Settings(), model.frameTime,
                                                                                  animation.getLoopInPoint(), animation.getLoopOutPoint()));
  QCOMPARE(readAll(dir.filePath("plain.anim")), plain.bytes);
}

// wrong paths and options fail, and nothing is written
void ControlTest::exportAnimRefusesBadPathsAndOptions()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  QVERIFY(QDir(root.path()).mkdir("work"));
  const QString work = root.filePath("work");
  BVH bvh;
  Animation animation(&bvh, PINGLYMOTION_TOOLS "/../examples/jump.dingle");
  FakeHost host(&animation);
  ControlApi api(&host);
  api.setWorkFolder(work);
  auto exportTo = [&](const QJsonObject& extra) {
    QJsonObject request = extra;
    request["command"] = "export_anim";
    return api.execute(request);
  };

  QVERIFY(!exportTo(QJsonObject{})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "jump.bvh"}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "jump"}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "../outside.anim"}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", root.filePath("outside.anim")}})["ok"].toBool());
  QVERIFY(!QFileInfo::exists(root.filePath("outside.anim")));

  // an existing file is never replaced
  {
    QFile existing(QDir(work).filePath("taken.anim"));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    existing.write("keep");
  }
  const QJsonObject taken = exportTo(QJsonObject{{"path", "taken.anim"}});
  QVERIFY(!taken["ok"].toBool());
  QVERIFY(taken["error"].toString().contains("already exists"));
  QCOMPARE(readAll(QDir(work).filePath("taken.anim")), QByteArray("keep"));

  // an unknown hand pose lists the 14 names
  const QJsonObject hand = exportTo(QJsonObject{{"path", "hand.anim"}, {"hand_pose", "Wave"}});
  QVERIFY(!hand["ok"].toBool());
  QCOMPARE(AnimExportUi::handPoseNames().size(), 14);
  for (const QString& name : AnimExportUi::handPoseNames())
    QVERIFY2(hand["error"].toString().contains(name), qPrintable(name));

  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"priority", 7}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"priority", -1}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"priority", 2.5}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"priority", "2"}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"ease_in", -1}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"ease_out", 61}})["ok"].toBool());
  QVERIFY(!exportTo(QJsonObject{{"path", "p.anim"}, {"loop", "yes"}})["ok"].toBool());

  QCOMPARE(QDir(work).entryList(QDir::Files), QStringList{"taken.anim"});
}

// check_animation runs first: an animation longer than 60 s is refused with its reason
void ControlTest::exportAnimRefusesCheckErrors()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());

  // nothing moves yet
  QJsonObject answer = run(R"({"command":"export_anim","path":"still.anim"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["check"].toObject()["errors"].toInt() > 0);

  QVERIFY(run(R"({"command":"set_pose","frame":5,"joints":{"lShldr":[0,0,40]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_fps","fps":10})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_frame_count","frames":700})")["ok"].toBool());
  answer = run(R"({"command":"export_anim","path":"long.anim"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY2(answer["error"].toString().contains("60"), qPrintable(answer["error"].toString()));
  QVERIFY(checksOf(answer["check"].toObject()).contains("length"));
  QVERIFY(QDir(dir.path()).entryList(QDir::Files).isEmpty());

  // short enough again: it is written
  QVERIFY(run(R"({"command":"set_frame_count","frames":30})")["ok"].toBool());
  answer = run(R"({"command":"export_anim","path":"short.anim"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(QFileInfo::exists(dir.filePath("short.anim")));
}

// issue #43: the status bar learns who is connected and what it did
void ControlTest::serverReportsClientAndCommand()
{
  QSignalSpy contact(m_server, &ControlServer::contact);
  QSignalSpy refused(m_server, &ControlServer::refused);

  QCOMPARE(statusOf(post(R"({"command":"state"})", "X-PinglyMotion-Client: Claude Code\r\n")), 200);
  QCOMPARE(contact.count(), 1);
  QCOMPARE(contact.at(0).at(0).toString(), QString("Claude Code"));
  QCOMPARE(contact.at(0).at(1).toString(), QString("state"));
  QCOMPARE(contact.at(0).at(2).toBool(), true);

  // a failing command is reported as failed; no name is fine
  QCOMPARE(statusOf(post(R"({"command":"no_such_command"})")), 200);
  QCOMPARE(contact.count(), 2);
  QCOMPARE(contact.at(1).at(0).toString(), QString());
  QCOMPARE(contact.at(1).at(2).toBool(), false);

  // heartbeat: right key needed, no command
  const QByteArray beat = "POST /api/heartbeat HTTP/1.1\r\nHost: 127.0.0.1:" + QByteArray::number(m_server->port()) + "\r\n"
                          "X-PinglyMotion-Client: test\r\nContent-Length: 0\r\n";
  QCOMPARE(statusOf(exchange(beat + "Authorization: Bearer " + m_server->token().toLatin1() + "\r\n\r\n")), 200);
  QCOMPARE(contact.count(), 3);
  QCOMPARE(contact.at(2).at(0).toString(), QString("test"));
  QVERIFY(contact.at(2).at(1).toString().isEmpty());
  QCOMPARE(refused.count(), 0);
  QCOMPARE(statusOf(exchange(beat + "\r\n")), 401);
  QCOMPARE(statusOf(post(R"({"command":"state"})", "Authorization: Bearer wrong\r\n", false)), 401);
  QCOMPARE(refused.count(), 2);
  QCOMPARE(contact.count(), 3);

  // names are cut to printable text
  QCOMPARE(ControlServer::clientName("  Claude\x01 \xc3\xa6pp\t "), QString("Claude pp"));
  QCOMPARE(ControlServer::clientName(QByteArray(100, 'a')).size(), 40);
}

void ControlTest::indicatorShowsTheState()
{
  typedef ControlIndicator CI;
  QCOMPARE(CI::stateFor(false, 100, -1), CI::Off);
  QCOMPARE(CI::stateFor(true, -1, -1), CI::Waiting);
  QCOMPARE(CI::stateFor(true, 1000, -1), CI::Connected);
  QCOMPARE(CI::stateFor(true, CI::CONTACT_TIMEOUT_MS + 1, -1), CI::Waiting);
  QCOMPARE(CI::stateFor(true, 5000, 1000), CI::Problem);      // refused after the last good request
  QCOMPARE(CI::stateFor(true, 1000, 5000), CI::Connected);    // a good request came after it
  QCOMPARE(CI::stateFor(true, -1, CI::CONTACT_TIMEOUT_MS + 1), CI::Waiting);

  QCOMPARE(CI::textFor(CI::Off, {}), QString("AI Assistant off"));
  QCOMPARE(CI::textFor(CI::Connected, {"Claude Code"}), QString("AI Assistant: Claude Code"));
  QCOMPARE(CI::textFor(CI::Connected, {}), QString("AI Assistant: A program"));
  QCOMPARE(AiAssistant::ago(125000), QString("2 min ago"));
  // the widget follows the server's signals
  CI indicator;
  QCOMPARE(indicator.state(), CI::Off);
  indicator.setRunning(true);
  QCOMPARE(indicator.state(), CI::Waiting);
  indicator.onContact("claude-code", "set_pose", true);
  QCOMPARE(indicator.state(), CI::Connected);
  QCOMPARE(indicator.text(), QString("AI Assistant: Claude Code"));
  QVERIFY(indicator.button()->toolTip().contains("set_pose"));
  indicator.onRefused();
  QCOMPARE(indicator.state(), CI::Problem);
  indicator.onContact(QString(), QString(), true);   // a program without a name
  QCOMPARE(indicator.state(), CI::Connected);
  QCOMPARE(indicator.text(), QString("AI Assistant: 2 AI connected"));
  QVERIFY(indicator.button()->toolTip().contains("set_pose"));
  indicator.setRunning(false);
  QCOMPARE(indicator.state(), CI::Off);
  QCOMPARE(indicator.text(), QString("AI Assistant off"));
}

// ------------------------------------------------------------ reference library (issue 19)

static QStringList hitIds(const QJsonObject& answer)
{
  QStringList ids;
  for (const QJsonValue& hit : answer["hits"].toArray()) ids << hit.toObject()["id"].toString();
  return ids;
}

// a small library in a temporary folder: index.json plus the listed files
static QByteArray writeClip(const QString& folder, const QString& relative, const QByteArray& content)
{
  QDir().mkpath(QFileInfo(folder + "/" + relative).absolutePath());
  QFile file(folder + "/" + relative);
  if (!file.open(QIODevice::WriteOnly)) return QByteArray();
  file.write(content);
  return QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex();
}

static void writeJson(const QString& path, const QJsonObject& object)
{
  QFile file(path);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write(QJsonDocument(object).toJson());
}

static QJsonObject libraryEntry(const QString& id, const QString& file, const QByteArray& sha, qint64 bytes, const QString& skeleton = "sl-classic")
{
  return QJsonObject{{"id", id}, {"name", "Clip " + id}, {"description", "A test clip."}, {"tags", QJsonArray{"sit"}},
                     {"source", "test"}, {"licence", "CC0 1.0"}, {"credit", "Test credit."}, {"skeleton", skeleton},
                     {"duration_s", 2.0}, {"file", file}, {"bytes", double(bytes)}, {"sha256", QString::fromLatin1(sha)}};
}

// an own library set with PINGLYMOTION_LIBRARY_FOLDER (thousands of clips) has a cards.json over
// 20 MB: text to motion still gives each hit its use line and card (they were dropped silently)
void ControlTest::findReferenceReadsABigOwnLibrary()
{
  QTemporaryDir nothing, own;
  QVERIFY(own.isValid());
  const QString library = QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library");
  QVERIFY(QFile::copy(library + "/index.json", own.filePath("index.json")));
  QFile bundled(library + "/cards.json");
  QVERIFY(bundled.open(QIODevice::ReadOnly));
  QJsonObject root = QJsonDocument::fromJson(bundled.readAll()).object();
  QJsonObject cards = root.value("cards").toObject();
  QVERIFY(cards.contains("cmu-07-04"));
  // cards of clips that are not in this index make the file as big as those of about 6000 clips
  const QJsonObject card = cards.value("cmu-07-04").toObject();
  const QString filler(3000, QLatin1Char('x'));
  for (int i = 0; i < 7000; i++)
  {
    QJsonObject other = card;
    other["use"] = filler;
    cards[QString("other-%1").arg(i)] = other;
  }
  root["cards"] = cards;
  QFile out(own.filePath("cards.json"));
  QVERIFY(out.open(QIODevice::WriteOnly));
  out.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
  out.close();
  QVERIFY2(out.size() > 21 * 1024 * 1024, qPrintable(QString::number(out.size())));

  m_api->setLibraryFolder(own.path());
  m_api->setReferenceFolder(nothing.path());
  QJsonObject answer = run(R"({"command":"find_reference","text":"slow walk","card":true,"limit":25})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  bool found = false;
  for (const QJsonValue& value : answer["hits"].toArray())
  {
    const QJsonObject hit = value.toObject();
    if (hit["id"].toString() != "cmu-07-04") continue;
    found = true;
    QVERIFY(!hit["use"].toString().isEmpty());
    QVERIFY(hit["card"].toString().startsWith("Steps:\n- "));
  }
  QVERIFY(found);

  // and by sentence, the way text to motion asks
  answer = run(R"({"command":"find_reference","sentence":"walks slowly","card":true})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  bool withUse = false;
  for (const QJsonValue& phrase : answer["phrases"].toArray())
    for (const QJsonValue& value : phrase.toObject()["hits"].toArray())
      if (!value.toObject()["use"].toString().isEmpty()) withUse = true;
  QVERIFY(withUse);

  // the cards are kept between searches (audit 8 Dec, L4), but a changed card file is read again
  const auto useOf = [this](const QJsonObject& reply) {
    for (const QJsonValue& value : reply["hits"].toArray())
      if (value.toObject()["id"].toString() == "cmu-07-04") return value.toObject()["use"].toString();
    return QString();
  };
  answer = run(R"({"command":"find_reference","text":"slow walk","limit":25})");
  const QString before = useOf(answer);
  QVERIFY(!before.isEmpty());
  QCOMPARE(useOf(run(R"({"command":"find_reference","text":"slow walk","limit":25})")), before);
  QJsonObject changed = cards.value("cmu-07-04").toObject();
  changed["use"] = QStringLiteral("Changed use line for the cache test.");
  cards["cmu-07-04"] = changed;
  root["cards"] = cards;
  QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
  out.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
  out.close();
  QCOMPARE(useOf(run(R"({"command":"find_reference","text":"slow walk","limit":25})")), QStringLiteral("Changed use line for the cache test."));
  m_api->setLibraryFolder(library);
}

void ControlTest::findReferenceSearchesTheLibrary()
{
  QTemporaryDir nothing;
  m_api->setLibraryFolder(QString(PINGLYMOTION_TOOLS) + "/../library");
  m_api->setReferenceFolder(nothing.path());

  QJsonObject answer = run(R"({"command":"find_reference","text":"sit"})");
  const QJsonObject firstAnswer = answer;
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(hitIds(answer), (QStringList{"cmu-13-04", "cmu-14-30", "cmu-13-01", "cmu-14-29", "cmu-15-10", "cmu-82-05",
                                        "cmu-22-03", "cmu-141-17", "cmu-143-18", "cmu-79-18"}));
  QCOMPARE(answer["matches"].toInt(), 22);
  QCOMPARE(answer["note"].toString(), QString("12 more match; narrow the search or raise limit."));
  QCOMPARE(answer["library_clips"].toInt(), 631);
  QCOMPARE(answer["downloaded_clips"].toInt(), 0);
  const QJsonObject first = answer["hits"].toArray().at(0).toObject();
  QCOMPARE(first["downloaded"].toBool(), false);
  QCOMPARE(first["loadable"].toBool(), true);
  QVERIFY(!first["licence"].toString().isEmpty());
  QVERIFY(first["tags"].toArray().contains("sit"));
  QVERIFY(first["duration_s"].toDouble() > 0);
  // the text card (WP-02 E1): every hit has the one-line use; the whole card only when asked for
  QVERIFY(first["use"].toString().startsWith("A whole action that returns to where it began (standing at start and end)"));
  QVERIFY(!first.contains("card"));
  answer = run(R"({"command":"find_reference","text":"sit","limit":1,"card":true})");
  const QString card = answer["hits"].toArray().at(0).toObject()["card"].toString();
  QVERIFY(card.startsWith("Steps:\n- "));
  QVERIFY(card.contains("\nKey poses:\n- Start (frame 2): "));
  QVERIFY(card.contains("\nUse: A whole action that returns to where it began"));
  QVERIFY(card.contains("\nLimits: No finger motion"));

  // the same search again gives the same answer
  const QJsonObject again = run(R"({"command":"find_reference","text":"sit"})");
  QCOMPARE(QJsonDocument(again).toJson(), QJsonDocument(firstAnswer).toJson());

  // all words must match the start of a word; case does not matter
  QCOMPARE(hitIds(run(R"({"command":"find_reference","text":"Slow WALK","limit":25})")),
           (QStringList{"cmu-07-04", "cmu-37-01", "cmu-17-03", "cmu-20-08", "cmu-77-14", "cmu-77-15",
                        "cmu-77-29", "cmu-77-30", "cmu-77-32", "cmu-77-33", "cmu-77-34", "cmu-139-11",
                        "cmu-139-29", "cmu-139-31", "cmu-139-32", "cmu-139-33", "cmu-139-34", "cmu-21-08",
                        "cmu-120-22", "cmu-142-05", "cmu-142-07", "cmu-142-12", "cmu-91-10", "cmu-91-14",
                        "cmu-91-18"}));
  QCOMPARE(hitIds(run(R"({"command":"find_reference","tags":["dance"]})")),
           (QStringList{"cmu-05-03", "cmu-05-06", "cmu-05-12", "cmu-60-01", "cmu-55-02", "cmu-18-15",
                        "cmu-05-02", "cmu-49-09", "cmu-19-15", "cmu-20-01"}));
  QCOMPARE(hitIds(run(R"({"command":"find_reference","text":"sit","tags":["talk"]})")), (QStringList{"m2m-sitting-talking"}));

  // limit and the note about the rest
  answer = run(R"({"command":"find_reference","text":"sit","limit":3})");
  QCOMPARE(hitIds(answer), (QStringList{"cmu-13-04", "cmu-14-30", "cmu-13-01"}));
  QCOMPARE(answer["matches"].toInt(), 22);
  QCOMPARE(answer["note"].toString(), QString("19 more match; narrow the search or raise limit."));

  // no search: the first ten, at most; the allowed tags come with it
  answer = run(R"({"command":"find_reference"})");
  QCOMPARE(answer["hits"].toArray().size(), 10);
  QCOMPARE(answer["matches"].toInt(), 631);
  QVERIFY(answer["tags"].toArray().contains("sit"));

  // length
  answer = run(R"({"command":"find_reference","max_seconds":0.9})");
  QCOMPARE(hitIds(answer), (QStringList{"cmu-140-05", "m2m-head-nod", "m2m-angry", "m2m-run-female", "m2m-sprint", "m2m-tired-kneeling",
                                        "m2m-climbup-1m-rm", "m2m-fighting-left-jab", "m2m-fighting-right-jab", "m2m-flying-forward"}));
  QCOMPARE(answer["matches"].toInt(), 40);
  answer = run(R"({"command":"find_reference","text":"walk","min_seconds":3.7,"max_seconds":3.8})");
  QCOMPARE(hitIds(answer), (QStringList{"cmu-07-04"}));

  // no hits: an ok answer with an empty list and the allowed tags
  answer = run(R"({"command":"find_reference","text":"xyzzy"})");
  QVERIFY(answer["ok"].toBool());
  QVERIFY(answer["hits"].toArray().isEmpty());
  QCOMPARE(answer["matches"].toInt(), 0);
  QVERIFY(answer["tags"].toArray().contains("walk"));

  // searching changes nothing
  QVERIFY(m_host->opened.isEmpty());
  QCOMPARE(m_animation->getNumberOfFrames(), 30);
}

void ControlTest::findReferenceRefusesBadOptions()
{
  QTemporaryDir nothing;
  m_api->setLibraryFolder(QString(PINGLYMOTION_TOOLS) + "/../library");
  m_api->setReferenceFolder(nothing.path());
  for (const char* request : {R"({"command":"find_reference","text":5})", R"({"command":"find_reference","tags":"sit"})",
                              R"({"command":"find_reference","tags":[1]})", R"({"command":"find_reference","limit":0})",
                              R"({"command":"find_reference","limit":26})", R"({"command":"find_reference","limit":2.5})",
                              R"({"command":"find_reference","min_seconds":"a"})", R"({"command":"find_reference","min_seconds":5,"max_seconds":2})",
                              R"({"command":"find_reference","path":"/etc/passwd"})"})
    QVERIFY2(!run(request)["ok"].toBool(), request);
  QJsonObject answer = run(R"({"command":"find_reference","tags":["flying"]})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().startsWith("Unknown tag \"flying\". Tags: angry, animal, backwards"));
  answer = run(R"({"command":"find_reference","path":"x"})");
  QCOMPARE(answer["error"].toString(), QString("Unknown option \"path\". Options: text, tags, min_seconds, max_seconds, limit, card, sentence."));
  QVERIFY(!run(R"({"command":"find_reference","card":"yes"})")["ok"].toBool());

  m_api->setLibraryFolder(nothing.path() + "/missing");
  answer = run(R"({"command":"find_reference"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().startsWith("The reference library was not found."));
}

void ControlTest::loadReferenceOpensALibraryClip()
{
  QTemporaryDir nothing;
  const QString library = QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library");
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(nothing.path());
  m_animation->setDirty(false);

  QJsonObject answer = run(R"({"command":"load_reference","id":"cmu-07-04"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_host->opened, QFileInfo(library + "/cmu/cmu_07_04.bvh").canonicalFilePath());
  const QJsonObject reference = answer["reference"].toObject();
  QCOMPARE(reference["id"].toString(), QString("cmu-07-04"));
  QCOMPARE(reference["name"].toString(), QString("Slow walk"));
  QVERIFY(reference["credit"].toString().contains("mocap.cs.cmu.edu"));
  QVERIFY(reference["licence"].toString().startsWith("CMU:"));
  QVERIFY(answer.contains("frames"));   // the state comes with it
  QVERIFY(answer["card"].toString().startsWith("Steps:\n- "));   // and the text card of the clip

  // a Mesh2Motion clip too
  m_host->opened.clear();
  answer = run(R"({"command":"load_reference","id":"m2m-head-nod"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(QFileInfo(m_host->opened).fileName(), QString("m2m_head-nod.bvh"));
  QVERIFY(m_host->opened.startsWith(QFileInfo(library).canonicalFilePath() + "/mesh2motion/"));
  QCOMPARE(answer["reference"].toObject()["licence"].toString(), QString("CC0 1.0"));

  // unknown or missing id: error, nothing opened
  m_host->opened.clear();
  answer = run(R"({"command":"load_reference","id":"no-such-clip"})");
  QCOMPARE(answer["error"].toString(), QString("No reference clip with the id \"no-such-clip\". Use find_reference to see the ids."));
  QVERIFY(!run(R"({"command":"load_reference"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"load_reference","id":7})")["ok"].toBool());
  // a path in place of an id is an unknown id, a path option is refused
  QVERIFY(!run(R"({"command":"load_reference","id":"/etc/passwd"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"load_reference","id":"cmu-07-04","path":"/etc/passwd"})")["ok"].toBool());
  QVERIFY(m_host->opened.isEmpty());

  // unsaved changes are kept
  m_animation->setDirty(true);
  answer = run(R"({"command":"load_reference","id":"cmu-07-04"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY(answer["error"].toString().startsWith("There are unsaved changes."));
  QVERIFY(m_host->opened.isEmpty());
}

// living hands (src/handmotion.h): a library clip opens with finger motion unless hands is "still";
// the clip still counts as unchanged, and a clip with its own finger motion keeps it
void ControlTest::loadReferenceGivesLivingHands()
{
  QTemporaryDir nothing;
  const QString library = QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library");
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(nothing.path());
  m_animation->setDirty(false);
  QVERIFY(!HandMotion::hasFingerMotion(m_animation));

  QJsonObject answer = run(R"({"command":"load_reference","id":"cmu-07-04","hands":"still"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["hands"].toObject(), (QJsonObject{{"fingers", "still"}}));
  QVERIFY(!HandMotion::hasFingerMotion(m_animation));

  answer = run(R"({"command":"load_reference","id":"cmu-07-04"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonObject hands = answer["hands"].toObject();
  QCOMPARE(hands["fingers"].toString(), QString("living"));
  QCOMPARE(hands["mood"].toString(), QString("relaxed"));   // walk, slow, calm
  QCOMPARE(hands["key_frames"].toInt(), int(HandMotion::keyFrames(m_animation->getNumberOfFrames(), m_animation->fps()).size()));
  QVERIFY(HandMotion::hasFingerMotion(m_animation));
  QVERIFY(!m_animation->dirty());   // nothing to save yet
  QVERIFY(answer["card"].toString().contains("give both hands living finger motion"));

  // the fingers now move: a clip with finger motion keeps its own
  answer = run(R"({"command":"load_reference","id":"m2m-head-nod","hands":"living"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["hands"].toObject(), (QJsonObject{{"fingers", "from the file"}}));

  // a wrong value: refused, nothing opened
  m_host->opened.clear();
  answer = run(R"({"command":"load_reference","id":"cmu-07-04","hands":"wiggly"})");
  QCOMPARE(answer["error"].toString(), QString("\"hands\" must be \"living\" (the default: the fingers move) or \"still\" (the fingers stay at rest)."));
  QVERIFY(!run(R"({"command":"load_reference","id":"cmu-07-04","hands":true})")["ok"].toBool());
  QVERIFY(m_host->opened.isEmpty());
}

// UX phase 1b: the start choices of the empty state (Standing, Sitting, Dance example) open
// these library clips by the same route as load_reference; each file has the 19 joints
void ControlTest::emptyStateStartChoicesOpenTheRightClip()
{
  QTemporaryDir nothing;
  const QString library = QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library");
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(nothing.path());

  struct Expected { const EmptySpec::Choice* choice; const char* id; const char* file; const char* name; int frames; };
  const Expected expected[] = {
    {&EmptySpec::standing, "m2m-idle-a", "m2m_idle-a.bvh", "Stand, idle", 94},
    {&EmptySpec::sitting, "m2m-sitting-idle", "m2m_sitting-idle.bvh", "Sit, idle", 63},
    {&EmptySpec::dance, "m2m-dance-simple", "m2m_dance-simple.bvh", "Dance, simple", 38},
  };
  QCOMPARE(int(sizeof(EmptySpec::choices) / sizeof(EmptySpec::choices[0])), 3);
  for (int i = 0; i < 3; i++)
  {
    const Expected& e = expected[i];
    QCOMPARE(EmptySpec::choices[i], e.choice);
    QCOMPARE(QString::fromLatin1(e.choice->clip), QString::fromLatin1(e.id));
    m_animation->setDirty(false);
    m_host->opened.clear();
    const QJsonObject answer = run((QString(R"({"command":"load_reference","id":")") + e.choice->clip + "\"}").toUtf8().constData());
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
    QCOMPARE(QFileInfo(m_host->opened).fileName(), QString::fromLatin1(e.file));
    QCOMPARE(answer["reference"].toObject()["name"].toString(), QString::fromLatin1(e.name));
    QVERIFY(answer["reference"].toObject()["credit"].toString().contains("Mesh2Motion"));

    // the bytes that were opened are a clip with the 19 joints of the classic Second Life
    // skeleton (one ROOT and 18 JOINT lines), and the program's reader takes them
    int joints = 0;
    for (const QByteArray& line : m_host->openedData.split('\n'))
    {
      const QByteArray trimmed = line.trimmed();
      if (trimmed.startsWith("ROOT ") || trimmed.startsWith("JOINT ")) joints++;
    }
    QCOMPARE(joints, 19);
    BVH bvh;
    Animation opened(&bvh, m_host->opened, &m_host->openedData);
    FakeHost host(&opened);
    ControlApi api(&host);
    QCOMPARE(api.execute(QJsonObject{{"command", "state"}})["frames"].toInt(), e.frames);
  }
}

// the host of the empty state: no animation until one is started or opened
class EmptyHost : public FakeHost
{
  public:
    explicit EmptyHost(Animation* later) : FakeHost(later), m_later(later) {}
    Animation* animation() override { return m_started ? m_later : nullptr; }
    bool unsavedChanges() override { return false; }
    ControlResult newAnimation() override { m_started = true; newCalled = true; return {}; }
    ControlResult openFileData(const QString& path, const QByteArray& data) override
    {
      m_started = true;
      return FakeHost::openFileData(path, data);
    }
    bool newCalled = false;

  private:
    Animation* m_later;
    bool m_started = false;
};

// while the empty state shows (UX phase 1b) no animation is open: the commands that work on one
// say so, the ones that start one or look in the library do not
void ControlTest::commandsThatStartAnAnimationWorkWithNoneOpen()
{
  QTemporaryDir nothing;
  EmptyHost host(m_animation);
  ControlApi api(&host);
  api.setLibraryFolder(QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library"));
  api.setReferenceFolder(nothing.path());
  for (const char* command : {"state", "joints", "get_pose", "keys", "play", "set_frame", "screenshot", "check_animation"})
  {
    const QJsonObject answer = api.execute(QJsonObject{{"command", command}});
    QVERIFY2(!answer["ok"].toBool(), command);
    QCOMPARE(answer["error"].toString(), QString("No animation is open."));
  }
  QVERIFY(api.execute(QJsonObject{{"command", "find_reference"}, {"text", "sit"}})["ok"].toBool());
  QVERIFY(host.animation() == nullptr);
  // the clip of the Standing choice opens and the answer is the state of the new animation
  const QJsonObject answer = api.execute(QJsonObject{{"command", "load_reference"}, {"id", "m2m-idle-a"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(QFileInfo(host.opened).fileName(), QString("m2m_idle-a.bvh"));
  QVERIFY(host.animation() != nullptr);

  EmptyHost second(m_animation);
  ControlApi again(&second);
  QVERIFY(again.execute(QJsonObject{{"command", "new_animation"}})["ok"].toBool());
  QVERIFY(second.newCalled);
}

void ControlTest::loadReferenceRefusesChangedAndOutsideFiles()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString library = root.filePath("library");
  QTemporaryDir nothing;
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(nothing.path());
  m_animation->setDirty(false);

  const QByteArray content = "HIERARCHY\n";
  const QByteArray sha = writeClip(library, "a/good.bvh", content);
  QJsonObject answer;
  writeClip(library, "a/changed.bvh", "other content");
  const QByteArray outsideSha = writeClip(root.path(), "outside.bvh", content);
  writeClip(library, "a/note.txt", content);
  QVERIFY(QFile::link(root.filePath("outside.bvh"), library + "/a/link.bvh"));
  QJsonArray clips{
    libraryEntry("t-good", "a/good.bvh", sha, content.size()),
    libraryEntry("t-changed", "a/changed.bvh", sha, content.size()),
    libraryEntry("t-size", "a/good.bvh", sha, content.size() + 1),
    libraryEntry("t-nosha", "a/good.bvh", QByteArray(), content.size()),
    libraryEntry("t-parent", "../outside.bvh", outsideSha, content.size()),
    libraryEntry("t-absolute", root.filePath("outside.bvh"), outsideSha, content.size()),
    libraryEntry("t-link", "a/link.bvh", outsideSha, content.size()),
    libraryEntry("t-backslash", "a\\good.bvh", sha, content.size()),
    libraryEntry("t-dot", "a/./good.bvh", sha, content.size()),
    libraryEntry("t-text", "a/note.txt", sha, content.size()),
    libraryEntry("t-gone", "a/gone.bvh", sha, content.size()),
    libraryEntry("t-other-skeleton", "a/good.bvh", sha, content.size(), "mesh2motion-humanoid"),
  };
  writeJson(library + "/index.json", QJsonObject{{"schema_version", 1}, {"tag_vocabulary", QJsonArray{"sit"}}, {"clips", clips}});

  // a text card is shown only when it was made from this very file (its from_sha256 is the clip's sha256)
  writeJson(library + "/cards.json", QJsonObject{{"schema_version", 1}, {"cards", QJsonObject{
    {"t-good", QJsonObject{{"from_sha256", QString::fromLatin1(sha)}, {"steps", QJsonArray{"Walks."}}, {"poses", QJsonArray{"Start: up."}},
                           {"use", "Use it."}, {"limits", "None."}}},
    {"t-changed", QJsonObject{{"from_sha256", "0000"}, {"steps", QJsonArray{"Old."}}, {"poses", QJsonArray{"Old."}}, {"use", "Old."}, {"limits", "Old."}}}}}});
  answer = run(R"({"command":"find_reference","text":"good","card":true})");
  QCOMPARE(answer["hits"].toArray().at(0).toObject()["use"].toString(), QString("Use it."));
  QCOMPARE(answer["hits"].toArray().at(0).toObject()["card"].toString(), QString("Steps:\n- Walks.\nKey poses:\n- Start: up.\nUse: Use it.\nLimits: None."));
  answer = run(R"({"command":"find_reference","text":"changed","card":true})");
  QCOMPARE(answer["hits"].toArray().size(), 1);
  QVERIFY(!answer["hits"].toArray().at(0).toObject().contains("use"));
  QVERIFY(!answer["hits"].toArray().at(0).toObject().contains("card"));
  answer = run(R"({"command":"load_reference","id":"t-good"})");
  QCOMPARE(answer["card"].toString(), QString("Steps:\n- Walks.\nKey poses:\n- Start: up.\nUse: Use it.\nLimits: None."));

  answer = run(R"({"command":"load_reference","id":"t-good"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_host->opened, QFileInfo(library + "/a/good.bvh").canonicalFilePath());
  // the program gets exactly the bytes that were checked against the index, not the path to read again
  QCOMPARE(m_host->openedData, content);
  QCOMPARE(answer["reference"].toObject()["credit"].toString(), QString("Test credit."));

  for (const char* id : {"t-changed", "t-size", "t-nosha", "t-parent", "t-absolute", "t-link", "t-backslash", "t-dot", "t-text", "t-gone", "t-other-skeleton"})
  {
    m_host->opened.clear();
    answer = run((QString(R"({"command":"load_reference","id":")") + id + "\"}").toUtf8().constData());
    QVERIFY2(!answer["ok"].toBool(), id);
    QVERIFY2(m_host->opened.isEmpty(), id);
  }
  answer = run(R"({"command":"load_reference","id":"t-changed"})");
  QCOMPARE(answer["error"].toString(), QString("The clip's file does not match the library index (changed or damaged), so it was not opened."));
  answer = run(R"({"command":"load_reference","id":"t-parent"})");
  QCOMPARE(answer["error"].toString(), QString("The index entry has no usable file path."));
#ifndef Q_OS_WIN
  // On Windows QFile::link makes a .lnk shortcut, not a symbolic link, so link.bvh is a small file of
  // its own there and is refused as changed instead (the loop above checks that it is refused at all).
  answer = run(R"({"command":"load_reference","id":"t-link"})");
  QCOMPARE(answer["error"].toString(), QString("The clip's file is outside the library folder."));
#endif
  answer = run(R"({"command":"load_reference","id":"t-gone"})");
  QCOMPARE(answer["error"].toString(), QString("The clip's file is missing from the library folder."));
}

// WP-02 task A3: a Windows checkout with core.autocrlf gives the clips CRLF line ends, so their size and
// SHA-256 no longer match the index and every clip was refused. A clip whose bytes match the index once
// CRLF is turned back into LF is opened, with the LF bytes; anything else is still refused.
void ControlTest::loadReferenceAcceptsWindowsLineEnds()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString library = root.filePath("library");
  QTemporaryDir nothing;
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(nothing.path());
  m_animation->setDirty(false);

  const QByteArray lf = "HIERARCHY\nROOT hip\n";
  const QByteArray sha = QCryptographicHash::hash(lf, QCryptographicHash::Sha256).toHex();
  QByteArray crlf = lf;
  crlf.replace("\n", "\r\n");
  writeClip(library, "a/windows.bvh", crlf);
  writeClip(library, "a/windows-changed.bvh", "HIERARCHY\r\nROOT hips\r\n");
  writeClip(library, "a/lone-cr.bvh", "HIERARCHY\rROOT hip\n");
  QJsonArray clips{
    libraryEntry("t-windows", "a/windows.bvh", sha, lf.size()),
    libraryEntry("t-windows-changed", "a/windows-changed.bvh", sha, lf.size()),
    libraryEntry("t-lone-cr", "a/lone-cr.bvh", sha, lf.size()),
    libraryEntry("t-windows-size", "a/windows.bvh", sha, lf.size() + 1),
  };
  writeJson(library + "/index.json", QJsonObject{{"schema_version", 1}, {"tag_vocabulary", QJsonArray{"sit"}}, {"clips", clips}});

  QJsonObject answer = run(R"({"command":"load_reference","id":"t-windows"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // the program gets the LF bytes that matched the index, not the CRLF file
  QCOMPARE(m_host->openedData, lf);

  for (const char* id : {"t-windows-changed", "t-lone-cr", "t-windows-size"})
  {
    m_host->opened.clear();
    answer = run((QString(R"({"command":"load_reference","id":")") + id + "\"}").toUtf8().constData());
    QVERIFY2(!answer["ok"].toBool(), id);
    QCOMPARE(answer["error"].toString(), QString("The clip's file does not match the library index (changed or damaged), so it was not opened."));
    QVERIFY2(m_host->opened.isEmpty(), id);
  }

  // the three walk clips of the walk test of 26 November, from a copy of the real library with
  // Windows line ends (what a Windows checkout with core.autocrlf gives): all open again
  const QString real = QDir::cleanPath(QString(PINGLYMOTION_TOOLS) + "/../library");
  const QString windows = root.filePath("windows-library");
  QFile index(real + "/index.json");
  QVERIFY(index.open(QIODevice::ReadOnly));
  const QByteArray indexText = index.readAll();
  writeClip(windows, "index.json", QByteArray(indexText).replace("\n", "\r\n"));
  for (const char* file : {"mesh2motion/m2m_walk-relaxed.bvh", "mesh2motion/m2m_walk-formal.bvh", "cmu/cmu_07_04.bvh"})
  {
    QFile clip(real + "/" + file);
    QVERIFY2(clip.open(QIODevice::ReadOnly), file);
    const QByteArray original = clip.readAll();
    QVERIFY2(!original.contains('\r'), file);
    writeClip(windows, file, QByteArray(original).replace("\n", "\r\n"));
  }
  m_api->setLibraryFolder(windows);
  for (const char* id : {"m2m-walk-relaxed", "m2m-walk-formal", "cmu-07-04"})
  {
    answer = run((QString(R"({"command":"load_reference","id":")") + id + "\"}").toUtf8().constData());
    QVERIFY2(answer["ok"].toBool(), qPrintable(QString(id) + ": " + answer["error"].toString()));
    QVERIFY2(!m_host->openedData.contains('\r'), id);
  }
}

// BVH::checkFile and animRead with bytes parse those bytes, never the file of that name
// (load_reference opens a clip from the bytes it checked, issue 248)
void ControlTest::readerParsesTheGivenBytes()
{
  QFile female(Constants::femaleBvhPath());
  QVERIFY(female.open(QIODevice::ReadOnly));
  const QByteArray good = female.readAll();
  QVERIFY(!good.isEmpty());

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath("clip.bvh");
  QFile broken(path);
  QVERIFY(broken.open(QIODevice::WriteOnly));
  broken.write("not an animation\n");
  broken.close();

  QString error;
  error = BVH::checkFile(path).error;
  QVERIFY(!error.isEmpty());
  QVERIFY(!error.isEmpty());
  error.clear();
  error = BVH::checkFile(path, &good).error;
  QVERIFY2(error.isEmpty(), qPrintable(error));
  // a missing file opens from its bytes too
  error = BVH::checkFile(dir.filePath("missing.bvh"), &good).error;
  QVERIFY2(error.isEmpty(), qPrintable(error));
  // and good bytes on disk do not rescue broken given bytes
  const QByteArray bad = "not an animation\n";
  error = BVH::checkFile(Constants::femaleBvhPath(), &bad).error;
  QVERIFY(!error.isEmpty());
}

void ControlTest::downloadedClipsAreMarked()
{
  QTemporaryDir root;
  QVERIFY(root.isValid());
  const QString library = root.filePath("library");
  const QString download = root.filePath("download");
  m_api->setLibraryFolder(library);
  m_api->setReferenceFolder(download);
  m_animation->setDirty(false);

  const QByteArray content = "HIERARCHY\n";
  const QByteArray sha = writeClip(library, "a/sit.bvh", content);
  writeJson(library + "/index.json", QJsonObject{{"schema_version", 1}, {"tag_vocabulary", QJsonArray{"sit", "walk"}},
            {"clips", QJsonArray{libraryEntry("t-sit", "a/sit.bvh", sha, content.size())}}});

  // what tools/fetch_reference.py writes: path, size, length_s (null), downloaded: true
  const QByteArray rawSha = writeClip(download, "cmu/data/001/01_01.bvh", content);
  const QByteArray convertedSha = writeClip(download, "converted/sit_down.bvh", content);
  const QByteArray escapeSha = writeClip(root.path(), "secret.bvh", content);
  const auto downloaded = [](const QString& id, const QString& path, const QByteArray& sha, const QString& skeleton)
  {
    return QJsonObject{{"id", id}, {"name", id.section('/', -1)}, {"description", ""}, {"tags", QJsonArray()}, {"tags_reviewed", false},
                       {"source", "Test"}, {"licence", "Test licence"}, {"credit", "Downloaded credit."}, {"format", "bvh"},
                       {"skeleton", skeleton}, {"length_s", QJsonValue::Null}, {"fps", QJsonValue::Null}, {"path", path},
                       {"url", "https://example.invalid/x"}, {"sha256", QString::fromLatin1(sha)}, {"size", 10}, {"downloaded", true}};
  };
  writeJson(download + "/downloaded_index.json", QJsonObject{{"version", 1}, {"entries", QJsonArray{
    downloaded("zzz/sit_down", "converted/sit_down.bvh", convertedSha, "sl-classic"),
    downloaded("cmu/01_01", "cmu/data/001/01_01.bvh", rawSha, "cmu-bvh"),
    downloaded("cmu/escape", "../secret.bvh", escapeSha, "sl-classic"),
  }}});

  // bundled clips first, then the downloaded ones by id; each is marked
  QJsonObject answer = run(R"({"command":"find_reference"})");
  QCOMPARE(hitIds(answer), (QStringList{"t-sit", "cmu/01_01", "cmu/escape", "zzz/sit_down"}));
  QCOMPARE(answer["library_clips"].toInt(), 1);
  QCOMPARE(answer["downloaded_clips"].toInt(), 3);
  const QJsonArray hits = answer["hits"].toArray();
  QCOMPARE(hits.at(0).toObject()["downloaded"].toBool(), false);
  QCOMPARE(hits.at(1).toObject()["downloaded"].toBool(), true);
  QCOMPARE(hits.at(1).toObject()["loadable"].toBool(), false);
  QCOMPARE(hits.at(1).toObject()["not_loadable_because"].toString(),
           QString("Downloaded as the original cmu-bvh skeleton; not yet converted to the Second Life skeleton, so PinglyMotion cannot open it as it is."));
  QVERIFY(hits.at(1).toObject()["duration_s"].isNull());
  QCOMPARE(hits.at(3).toObject()["loadable"].toBool(), true);
  QCOMPARE(hitIds(run(R"({"command":"find_reference","text":"sit down"})")), (QStringList{"zzz/sit_down"}));
  // a length limit leaves out clips whose length is not known
  QCOMPARE(hitIds(run(R"({"command":"find_reference","max_seconds":60})")), (QStringList{"t-sit"}));

  // loading
  answer = run(R"({"command":"load_reference","id":"zzz/sit_down"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_host->opened, QFileInfo(download + "/converted/sit_down.bvh").canonicalFilePath());
  QCOMPARE(answer["reference"].toObject()["credit"].toString(), QString("Downloaded credit."));
  m_host->opened.clear();
  QVERIFY(run(R"({"command":"load_reference","id":"cmu/01_01"})")["error"].toString().startsWith("Cannot open cmu/01_01: Downloaded as the original"));
  QVERIFY(!run(R"({"command":"load_reference","id":"cmu/escape"})")["ok"].toBool());
  QVERIFY(m_host->opened.isEmpty());

  // no download folder: only the library
  QTemporaryDir empty;
  m_api->setReferenceFolder(empty.path());
  QCOMPARE(hitIds(run(R"({"command":"find_reference"})")), (QStringList{"t-sit"}));
}

// Script Lab, step 1 (issue 287): the acceptance check of the issue
void ControlTest::rlvAcceptanceCheck()
{
  QJsonObject answer = run(R"({"command":"rlv_command","object":"collar","text":"@detach=n,sendim=n"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["restrictions"].toInt(), 2);

  answer = run(R"({"command":"rlv_state"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["restrictions"].toArray().size(), 2);
  QCOMPARE(answer["objects"].toObject()["collar"].toArray(), (QJsonArray{"detach", "sendim"}));
  QCOMPARE(answer["blocked"].toArray(), (QJsonArray{"detach", "sendim"}));
  QCOMPARE(answer["rlv_version"].toString(), QString("3.4.3"));
  bool sawSendIm = false;
  for (const QJsonValue& value : answer["actions"].toArray())
  {
    const QJsonObject action = value.toObject();
    if (action["id"].toString() == "sendim")
    {
      sawSendIm = true;
      QCOMPARE(action["allowed"].toBool(), false);
      QVERIFY(!action["label"].toString().isEmpty());
    }
    if (action["id"].toString() == "fly") QCOMPARE(action["allowed"].toBool(), true);
  }
  QVERIFY(sawSendIm);

  answer = run(R"({"command":"rlv_command","object":"collar","text":"@clear"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["restrictions"].toInt(), 0);
  QCOMPARE(run(R"({"command":"rlv_state"})")["restrictions"].toArray().size(), 0);

  answer = run(R"({"command":"rlv_command","object":"collar","text":"@version=2222,getstatus=3333"})");
  const QJsonArray replies = answer["replies"].toArray();
  QCOMPARE(replies.size(), 2);
  QCOMPARE(replies[0].toObject()["channel"].toInt(), 2222);
  QVERIFY(replies[0].toObject()["text"].toString().startsWith("RestrainedLife viewer v3.4.3"));
  QCOMPARE(replies[1].toObject()["channel"].toInt(), 3333);
  QCOMPARE(replies[1].toObject()["text"].toString(), QString());
}

void ControlTest::rlvAnswersEveryCommand()
{
  QJsonObject answer = run(R"({"command":"rlv_command","object":"hud","text":"@fly=n,fly=n,dance=n,unsit=force,tplm=y,sendim:12=n"})");
  QVERIFY(answer["ok"].toBool());
  const QJsonArray results = answer["results"].toArray();
  QCOMPARE(results.size(), 6);
  const QStringList expected = {"success", "duplicate", "failed", "retained", "unset", "success"};
  for (int i = 0; i < expected.size(); i++)
    QCOMPARE(results[i].toObject()["result"].toString(), expected[i]);
  QVERIFY(results[2].toObject()["reason"].toString().contains("unknown behaviour"));
  QCOMPARE(results[5].toObject()["option"].toString(), QString("12"));
  QCOMPARE(results[5].toObject()["type"].toString(), QString("add"));

  run(R"({"command":"rlv_command","object":"collar","text":"@fly=n"})");
  answer = run(R"({"command":"rlv_state"})");
  QCOMPARE(answer["counts"].toObject()["fly"].toInt(), 2);

  answer = run(R"({"command":"rlv_reset"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["removed"].toInt(), 3);
  QCOMPARE(run(R"({"command":"rlv_state"})")["objects"].toObject().size(), 0);
}

void ControlTest::rlvInputIsValidated()
{
  const char* bad[] =
  {
    R"({"command":"rlv_command"})",
    R"({"command":"rlv_command","object":"collar"})",
    R"({"command":"rlv_command","text":"@fly=n"})",
    R"({"command":"rlv_command","object":7,"text":"@fly=n"})",
    R"({"command":"rlv_command","object":"collar","text":["@fly=n"]})",
    R"({"command":"rlv_command","object":"","text":"@fly=n"})",
    R"({"command":"rlv_command","object":"../x","text":"@fly=n"})",
    R"({"command":"rlv_command","object":"collar","text":"fly=n"})",
    R"({"command":"rlv_command","object":"collar","text":"@"})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY(!answer["error"].toString().isEmpty());
  }
  const QString longText = "@" + QString(2000, 'a');
  QJsonObject request{{"command", "rlv_command"}, {"object", "collar"}, {"text", longText}};
  QVERIFY(!m_api->execute(request)["ok"].toBool());
  QVERIFY(m_api->rlv().restrictions().isEmpty());
}

void ControlTest::rlvWorksWithoutAnAnimation()
{
  FakeHost host(nullptr);
  ControlApi api(&host);
  QJsonObject answer = api.execute(QJsonObject{{"command", "rlv_command"}, {"object", "collar"}, {"text", "@detach=n"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(api.execute(QJsonObject{{"command", "rlv_state"}})["ok"].toBool());
  QVERIFY(api.execute(QJsonObject{{"command", "rlv_reset"}})["ok"].toBool());
  QVERIFY(!api.execute(QJsonObject{{"command", "state"}})["ok"].toBool());
}

void ControlTest::rlvaModeSwitch()
{
  // RLVa is the default; the RLV-only behaviours are unknown there
  QJsonObject answer = run(R"({"command":"rlv_state"})");
  QCOMPARE(answer["mode"].toString(), QString("rlva"));
  QVERIFY(answer["behaviours"].toArray().contains(QJsonValue("showselfhead")));
  QVERIFY(!answer["behaviours"].toArray().contains(QJsonValue("camdrawmax")));
  answer = run(R"({"command":"rlv_command","object":"collar","text":"@camdrawmax:20=n"})");
  QCOMPARE(answer["results"].toArray()[0].toObject()["reason"].toString(), QString("unknown behaviour \"camdrawmax\""));

  // plain RLV: the RLVa-only behaviours are unknown there
  answer = run(R"({"command":"rlv_reset","mode":"rlv"})");
  QCOMPARE(answer["mode"].toString(), QString("rlv"));
  answer = run(R"({"command":"rlv_state"})");
  QVERIFY(!answer["behaviours"].toArray().contains(QJsonValue("showselfhead")));
  QVERIFY(answer["rlva_only"].toArray().contains(QJsonValue("showselfhead")));
  answer = run(R"({"command":"rlv_command","object":"collar","text":"@showselfhead=n"})");
  QCOMPARE(answer["results"].toArray()[0].toObject()["result"].toString(), QString("failed"));
  QVERIFY(answer["results"].toArray()[0].toObject()["reason"].toString().contains("unknown behaviour"));

  // switch through rlv_reset: starts clean, answers the new mode
  run(R"({"command":"rlv_command","object":"collar","text":"@fly=n"})");
  answer = run(R"({"command":"rlv_reset","mode":"rlva"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["removed"].toInt(), 1);
  QCOMPARE(answer["mode"].toString(), QString("rlva"));
  answer = run(R"({"command":"rlv_command","object":"collar","text":"@showselfhead=n,setcam_fov:1.2=force,getcommand:showselfhead=77"})");
  const QJsonArray results = answer["results"].toArray();
  QCOMPARE(results[0].toObject()["result"].toString(), QString("success"));
  QCOMPARE(results[1].toObject()["result"].toString(), QString("retained"));
  QVERIFY(results[1].toObject()["reason"].toString().contains("recorded only"));
  QCOMPARE(answer["replies"].toArray()[0].toObject()["text"].toString(), QString("showselfhead"));
  answer = run(R"({"command":"rlv_state"})");
  QCOMPARE(answer["mode"].toString(), QString("rlva"));
  QVERIFY(answer["behaviours"].toArray().contains(QJsonValue("showselfhead")));
  QCOMPARE(answer["recorded"].toObject()["setcam_fov"].toString(), QString("1.2"));
  QVERIFY(answer["blocked"].toArray().contains(QJsonValue("showselfhead")));

  // a reset without mode keeps the mode; back to rlv removes everything RLVa-only
  answer = run(R"({"command":"rlv_reset"})");
  QCOMPARE(answer["mode"].toString(), QString("rlva"));
  run(R"({"command":"rlv_command","object":"collar","text":"@showselfhead=n"})");
  answer = run(R"({"command":"rlv_reset","mode":"RLV"})");
  QCOMPARE(answer["mode"].toString(), QString("rlv"));
  QCOMPARE(answer["removed"].toInt(), 1);
  QCOMPARE(run(R"({"command":"rlv_state"})")["restrictions"].toArray().size(), 0);
}

void ControlTest::rlvaModeInputIsValidated()
{
  run(R"({"command":"rlv_reset","mode":"rlva"})");
  run(R"({"command":"rlv_command","object":"collar","text":"@showselfhead=n"})");
  const char* bad[] =
  {
    R"({"command":"rlv_reset","mode":"firestorm"})",
    R"({"command":"rlv_reset","mode":""})",
    R"({"command":"rlv_reset","mode":7})",
    R"({"command":"rlv_reset","mode":null})",
    R"({"command":"rlv_reset","mode":["rlv"]})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY(!answer["error"].toString().isEmpty());
  }
  // a refused mode changes nothing: still RLVa, restriction still held
  QCOMPARE(m_api->rlv().mode(), Rlv::Mode::Rlva);
  QVERIFY(m_api->rlv().has("showselfhead"));
}

// WP-03: lab_watch only reads folders the user allows: the PinglyMotion folder (the work folder)
// and the folders added in the AI Assistant window. Any other folder gets the owner-approved
// answer, also through a link or "..", and no control command can change the list.
void ControlTest::aiReadFolders()
{
  QTemporaryDir work, other;
  QVERIFY(work.isValid() && other.isValid());
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  m_api->setWorkFolder(work.path());
  m_api->setAiReadFolders({});
  QVERIFY(QDir(work.path()).mkpath("scripts/hud"));
  QVERIFY(QDir(other.path()).mkpath("mine"));
  const QString refused = "This folder is not on your list. Add it in the AI Assistant window, under \"Folders an AI may read scripts from\", and try again.";
  QCOMPARE(ControlApi::notAllowedMessage(), refused);
  auto watch = [this](const QString& path) { return m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", path}}); };

  // first run: only the PinglyMotion folder, and its subfolders
  QJsonObject answer = watch(work.path());
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = watch(work.filePath("scripts/hud"));
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // scripts somewhere else: the clear answer, and nothing is watched there
  answer = watch(other.path());
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY2(answer["error"].toString().startsWith(refused), qPrintable(answer["error"].toString()));
  QCOMPARE(m_api->lab().folder(), QFileInfo(work.filePath("scripts/hud")).canonicalFilePath());
  // F8 of the Script Lab test report: the answer also shows the path compared, how, and how many folders are on the
  // list (never the folders themselves: no command reads the list)
  QCOMPARE(answer["error"].toString(), refused + " Compared: \"" + shown(QDir::cleanPath(other.path())) + "\" with the 1 folder on the list " +
           "(the PinglyMotion folder and the ones the user added; \\ read as /, \"..\" resolved, links followed, " +
#ifdef Q_OS_WIN
           "letter case ignored" +
#else
           "letter case counts" +
#endif
           QString("). A folder added in the AI Assistant window counts at once; while that window is open, commands such as lab_watch get the answer that a dialog is open."));
  QVERIFY(!answer["error"].toString().contains(QDir::cleanPath(work.path())));
  QVERIFY2(watch(other.filePath("mine"))["error"].toString().startsWith(refused), qPrintable(watch(other.filePath("mine"))["error"].toString()));
  // ".." out of the folder, and a folder whose name only starts the same
  QVERIFY2(watch(work.path() + "/scripts/../../" + QFileInfo(other.path()).fileName())["error"].toString().startsWith(refused), qPrintable(watch(work.path() + "/scripts/../../" + QFileInfo(other.path()).fileName())["error"].toString()));
  QVERIFY(QDir().mkpath(work.path() + "-more"));
  QVERIFY2(watch(work.path() + "-more")["error"].toString().startsWith(refused), qPrintable(watch(work.path() + "-more")["error"].toString()));
  QDir(work.path() + "-more").removeRecursively();
#ifndef Q_OS_WIN
  // a link inside the allowed folder that leads out of it
  QVERIFY(QFile::link(other.path(), work.filePath("out")));
  QVERIFY2(watch(work.filePath("out"))["error"].toString().startsWith(refused), qPrintable(watch(work.filePath("out"))["error"].toString()));
#endif

  // the AI cannot change the list: no command for it, unknown options and commands are refused
  for (const QJsonValue& command : ControlApi::commandList())
  {
    const QString name = command.toObject().value("name").toString();
    QVERIFY2(!name.contains("folder") && !name.contains("allow") && !name.contains("setting"), qPrintable(name));
  }
  for (const char* key : {"allow", "folders", "read_folders", "add_folder"})
    QVERIFY(!m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", other.path()}, {key, QJsonArray{other.path()}}})["ok"].toBool());
  for (const char* name : {"add_folder", "allow_folder", "set_read_folders", "settings", "set_setting"})
    QVERIFY(!m_api->execute(QJsonObject{{"command", name}, {"path", other.path()}, {"folders", QJsonArray{other.path()}}})["ok"].toBool());
  QCOMPARE(m_api->aiReadFolders(), QStringList());
  QVERIFY2(watch(other.path())["error"].toString().startsWith(refused), qPrintable(watch(other.path())["error"].toString()));

  // the user added the folder in the window: now it can be read, with its subfolders
  m_api->setAiReadFolders({other.path()});
  answer = watch(other.filePath("mine"));
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // and taken off again
  m_api->setAiReadFolders({});
  QVERIFY2(watch(other.path())["error"].toString().startsWith(refused), qPrintable(watch(other.path())["error"].toString()));
  // relative and network paths keep their own answers
  QCOMPARE(watch("relative/folder")["error"].toString(), QString("lab_watch: Give the whole path of the folder, not a relative one."));
  QCOMPARE(watch("//host/share")["error"].toString(), QString("lab_watch: Network folders cannot be watched. Use a folder on this computer."));
}

// WP-07: save_script writes a new .lsl file into the watched folder when the user allows that
// folder; the watch then runs it. Every refusal writes nothing.
void ControlTest::saveScript()
{
  QTemporaryDir work, other;
  QVERIFY(work.isValid() && other.isValid());
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  m_api->setWorkFolder(work.path());
  m_api->setAiReadFolders({});
  auto save = [this](const QString& path, const QString& text, const QJsonObject& extra = QJsonObject())
  {
    QJsonObject request{{"command", "save_script"}, {"path", path}, {"text", text}};
    for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
    return m_api->execute(request);
  };
  auto read = [](const QString& file)
  {
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<missing>");
  };
  const QString script = "default { state_entry() { llOwnerSay(\"locked\"); } }";

  // no folder watched: nothing is written
  QCOMPARE(save("collar.lsl", script)["error"].toString(),
           QString("save_script: no folder is watched, so nothing was written. Start with lab_watch and the folder's path."));
  QVERIFY(!QFileInfo::exists(work.filePath("collar.lsl")));

  // the input is checked
  QCOMPARE(m_api->execute(QJsonObject{{"command", "save_script"}, {"text", script}})["error"].toString(),
           QString("save_script needs \"path\": the script's file name, or a path under the watched folder, ending in .lsl."));
  QCOMPARE(m_api->execute(QJsonObject{{"command", "save_script"}, {"path", "a.lsl"}})["error"].toString(),
           QString("save_script needs \"text\": the whole script."));
  QCOMPARE(save("a.lsl", script, {{"fast", true}})["error"].toString(),
           QString("save_script: unknown option \"fast\". Options: path, text, replace."));
  QCOMPARE(save("a.lsl", script, {{"replace", 1}})["error"].toString(), QString("save_script: \"replace\" must be true or false."));

  // a folder the panel watches (the user's choice) but the user did not allow for an AI
  QVERIFY(m_api->lab().watch(other.path()).ok());
  QCOMPARE(save("collar.lsl", script)["error"].toString(), ControlApi::notAllowedMessage());
  QVERIFY(!QFileInfo::exists(other.filePath("collar.lsl")));

  // the PinglyMotion folder is allowed: the file is written as sent, and the watch runs it
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", work.path()}, {"seconds", 1}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = save("collar.lsl", script);
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["file"].toString(), QString("collar.lsl"));
  QCOMPARE(answer["folder"].toString(), shown(QFileInfo(work.path()).canonicalFilePath()));
  QCOMPARE(answer["bytes"].toInt(), script.toUtf8().size());
  QCOMPARE(answer["replaced"].toBool(), false);
  QCOMPARE(answer["runs"].toInt(), 0);
  QCOMPARE(read(work.filePath("collar.lsl")), script.toUtf8());
  m_api->lab().rescan();   // looked at now, not when the system's notice comes
  QTRY_COMPARE_WITH_TIMEOUT(run(R"({"command":"lab_result"})")["runs"].toInt(), 1, 10000);
  QJsonObject result = m_api->execute(QJsonObject{{"command", "lab_result"}, {"file", "collar.lsl"}})["result"].toObject();
  QCOMPARE(result["valid"].toBool(), true);
  QJsonArray said;
  for (const QJsonValue& v : result["result"].toObject()["log"].toArray())
    if (v.toObject()["type"] == "owner_say") said.append(v.toObject()["text"]);
  QCOMPARE(said, QJsonArray({"locked"}));

  // an existing file is not replaced without replace, and replace only works for its own files
  QCOMPARE(save("collar.lsl", "x")["error"].toString(),
           QString("save_script: a file with this name already exists: collar.lsl. Nothing was written. Choose another name, or give \"replace\": true for a script you saved in this session."));
  QCOMPARE(read(work.filePath("collar.lsl")), script.toUtf8());
  {
    QFile mine(work.filePath("mine.lsl"));
    QVERIFY(mine.open(QIODevice::WriteOnly));
    mine.write("// the user's own");
  }
  QCOMPARE(save("mine.lsl", "x", {{"replace", true}})["error"].toString(),
           QString("save_script: mine.lsl was not saved by save_script since the program started, so it is not replaced. Choose another name."));
  QCOMPARE(read(work.filePath("mine.lsl")), QByteArray("// the user's own"));
  // Windows line breaks are kept
  const QString windows = "default\r\n{\r\n  state_entry() { llOwnerSay(\"again\"); }\r\n}\r\n";
  answer = save("collar.lsl", windows, {{"replace", true}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["replaced"].toBool(), true);
  QCOMPARE(read(work.filePath("collar.lsl")), windows.toUtf8());

  // a subfolder is made (with linkset true it is one prim)
  answer = save("Cuff/cuff.lsl", script);
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(read(work.filePath("Cuff/cuff.lsl")), script.toUtf8());

  // refused paths: nothing is written
  const QString dots = "save_script: \"..\" and \".\" are not allowed in the path. Give a path under the watched folder.";
  const QString characters = "save_script: The path may not hold \\ : * ? \" < > | or control characters. Use / between folders.";
  const struct { QString path; QString error; } refused[] = {
    {"", "save_script: Give the script's file name, ending in .lsl."},
    {"/x.lsl", "save_script: Give a path under the watched folder, not a whole path."},
    {"C:/x.lsl", characters},
    {"..\\x.lsl", characters},
    {"a\nb.lsl", characters},
    {"../x.lsl", dots},
    {"Cuff/../../x.lsl", dots},
    {"./x.lsl", dots},
    {".git/x.lsl", "save_script: Names that start with a dot are hidden and are not watched. Choose another name."},
    {"a//x.lsl", "save_script: The path has an empty folder name (two / in a row, or / at the end)."},
    {"Cuff/", "save_script: The path has an empty folder name (two / in a row, or / at the end)."},
    {"x.lsl.", "save_script: A name may not end in a space or a dot."},
    {"CON.lsl", "save_script: \"CON.lsl\" is a name Windows keeps for itself. Choose another name."},
    {"a/b/c/d/e/x.lsl", "save_script: The path has more than 4 folder levels; deeper scripts are not watched."},
    {"notes.txt", "save_script: Only .lsl files can be saved. The name must end in .lsl."},
    {"script", "save_script: Only .lsl files can be saved. The name must end in .lsl."},
    {QString(256, 'a') + ".lsl", "save_script: The path is longer than 255 characters. Use a shorter name."},
    {"Cuff/cuff.lsl/x.lsl", "save_script: \"cuff.lsl\" is a file, not a folder. Nothing was written."},
  };
  for (const auto& entry : refused)
  {
    answer = save(entry.path, script);
    QCOMPARE(answer["ok"].toBool(), false);
    QCOMPARE(answer["error"].toString(), entry.error);
  }
  QVERIFY(!QFileInfo::exists(other.filePath("x.lsl")));
  QVERIFY(!QFileInfo::exists(work.filePath("x.lsl")));
  QVERIFY(!QFileInfo::exists(work.filePath("notes.txt")));
  // the upper case ending is fine
  QVERIFY(save("Upper.LSL", script)["ok"].toBool());

  // too large a file
  answer = save("big.lsl", QString(LabWatcher::MAX_FILE_BYTES + 1, 'x'));
  QCOMPARE(answer["error"].toString(), QString("save_script: the script is 262145 bytes; at most 262144 bytes can be saved. Nothing was written."));
  QVERIFY(!QFileInfo::exists(work.filePath("big.lsl")));

#ifndef Q_OS_WIN
  // links out of the folder: a linked folder and a linked file
  const QString linkRefused = "save_script: the path goes through a link. Scripts are only saved in real folders inside the watched folder. Nothing was written.";
  QVERIFY(QFile::link(other.path(), work.filePath("out")));
  QCOMPARE(save("out/x.lsl", script)["error"].toString(), linkRefused);
  QVERIFY(!QFileInfo::exists(other.filePath("x.lsl")));
  QVERIFY(QFile::link(other.filePath("target.lsl"), work.filePath("link.lsl")));
  QCOMPARE(save("link.lsl", script)["error"].toString(), linkRefused);
  QCOMPARE(save("link.lsl", script, {{"replace", true}})["error"].toString(), linkRefused);
  QVERIFY(!QFileInfo::exists(other.filePath("target.lsl")));
#endif

  // a folder the user added is allowed too; taken off again, it is refused
  m_api->setAiReadFolders({other.path()});
  QVERIFY(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", other.path()}})["ok"].toBool());
  QVERIFY(save("hud.lsl", script)["ok"].toBool());
  QCOMPARE(read(other.filePath("hud.lsl")), script.toUtf8());
  m_api->setAiReadFolders({});
  QCOMPARE(save("hud2.lsl", script)["error"].toString(), ControlApi::notAllowedMessage());
  QVERIFY(!QFileInfo::exists(other.filePath("hud2.lsl")));

  // at most 100 new files since the program started (4 so far)
  m_api->setAiReadFolders({other.path()});
  QVERIFY(QDir(other.path()).mkpath("many"));
  for (int i = 0; i < 96; ++i)
    QVERIFY(save(QString("many/s%1.lsl").arg(i), "default{}")["ok"].toBool());
  QCOMPARE(save("many/one-more.lsl", "default{}")["error"].toString(),
           QString("save_script: 100 new scripts were saved since the program started; that is the limit. Replace one with \"replace\": true, or ask the user to restart PinglyMotion."));
  QVERIFY(!QFileInfo::exists(other.filePath("many/one-more.lsl")));
  QVERIFY(save("hud.lsl", "default{}", {{"replace", true}})["ok"].toBool());
}

// Script Lab Live (issue 292): lab_watch, lab_result and lab_unwatch on a temporary folder;
// the folder is only read and the animation never changes
// every file and folder under a path as "relative path|size|SHA-1|modified|permissions", sorted
static QStringList folderSnapshot(const QString& root)
{
  QStringList lines;
  QDirIterator it(root, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
  while (it.hasNext())
  {
    it.next();
    const QFileInfo info = it.fileInfo();
    QByteArray hash;
    if (info.isFile())
    {
      QFile file(info.filePath());
      if (file.open(QIODevice::ReadOnly)) hash = QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha1).toHex();
    }
    lines << QDir(root).relativeFilePath(info.filePath()) + "|" + QString::number(info.size()) + "|" + QString::fromLatin1(hash) + "|"
             + QString::number(info.lastModified().toMSecsSinceEpoch()) + "|" + QString::number(int(info.permissions()));
  }
  lines.sort();
  return lines;
}

// the Script Lab watch only reads: after watching, rescanning, running and reading the result,
// the folder holds the same files, byte for byte, with the same times (no file made, changed or removed)
// F3 of the Script Lab test report: lsl_run reads "file" from the folders lab_watch may read, so a world of
// several objects is built from the files on disk instead of pasted text
void ControlTest::lslRunFiles()
{
  QTemporaryDir work, other;
  QVERIFY(work.isValid() && other.isValid());
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  m_api->setWorkFolder(work.path());
  m_api->setAiReadFolders({});
  auto write = [](const QString& path, const QByteArray& text)
  {
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
  };
  write(work.filePath("hud/Hud.lsl"), "default { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); llRegionSay(5, \"ping\"); }\n"
                                      "  listen(integer c, string n, key id, string m) { llOwnerSay(\"hud heard \" + m); } }\n");
  write(work.filePath("server/Server.lsl"), "default { state_entry() { llListen(5, \"\", NULL_KEY, \"\"); }\n"
                                            "  listen(integer c, string n, key id, string m) { llOwnerSay(\"server heard \" + m); llRegionSayTo(id, 5, \"pong\"); } }\n");
  write(other.filePath("Other.lsl"), "default { state_entry() { llOwnerSay(\"other\"); } }\n");
  auto runWith = [this](const QJsonObject& extra)
  {
    QJsonObject request{{"command", "lsl_run"}, {"seconds", 2}};
    for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
    return m_api->execute(request);
  };
  auto said = [](const QJsonObject& answer)
  {
    QStringList out;
    for (const QJsonValue& v : answer["log"].toArray())
      if (v.toObject()["type"].toString() == "owner_say") out << v.toObject()["object"].toString() + ": " + v.toObject()["text"].toString();
    return out;
  };

  // whole paths; the object's name defaults to the file name; the server starts first so it hears the ping
  QJsonObject answer = runWith(QJsonObject{{"objects", QJsonArray{QJsonObject{{"file", work.filePath("server/Server.lsl")}},
                                                                  QJsonObject{{"name", "HUD"}, {"file", work.filePath("hud/Hud.lsl")}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(said(answer), QStringList({"Server: server heard ping", "HUD: hud heard pong"}));
  // relative to the watched folder, also in scripts[]
  QVERIFY2(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", work.path()}})["ok"].toBool(), "lab_watch");
  answer = runWith(QJsonObject{{"objects", QJsonArray{QJsonObject{{"name", "Server"}, {"scripts", QJsonArray{QJsonObject{{"file", "server/Server.lsl"}, {"link", 1}}}}},
                                                     QJsonObject{{"name", "HUD"}, {"file", "hud/Hud.lsl"}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(said(answer), QStringList({"Server: server heard ping", "HUD: hud heard pong"}));
  // the top level takes file too
  answer = runWith(QJsonObject{{"file", "server/Server.lsl"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  // refused: a folder not on the list, ".." out of it, not .lsl, both file and source, a missing file
  const QString refused = ControlApi::notAllowedMessage();
  answer = runWith(QJsonObject{{"objects", QJsonArray{QJsonObject{{"file", other.filePath("Other.lsl")}}}}});
  QCOMPARE(answer["ok"].toBool(), false);
  QVERIFY2(answer["error"].toString().startsWith("lsl_run: objects 1: " + shown(other.filePath("Other.lsl")) + ": " + refused), qPrintable(answer["error"].toString()));
  QVERIFY(runWith(QJsonObject{{"file", "../" + QFileInfo(other.path()).fileName() + "/Other.lsl"}})["error"].toString().contains(refused));
  QCOMPARE(runWith(QJsonObject{{"file", "server/Server.txt"}})["error"].toString(), QString("lsl_run: server/Server.txt: only .lsl files can be read."));
  QCOMPARE(runWith(QJsonObject{{"file", "hud/Hud.lsl"}, {"source", "default{}"}})["error"].toString(), QString("lsl_run: give either \"file\" or \"source\", not both."));
  QCOMPARE(runWith(QJsonObject{{"file", "hud/None.lsl"}})["error"].toString(), QString("lsl_run: hud/None.lsl: there is no such file, or it cannot be read."));
  // the user added the other folder: now it can be read
  m_api->setAiReadFolders({other.path()});
  answer = runWith(QJsonObject{{"file", other.filePath("Other.lsl")}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  m_api->setAiReadFolders({});
  // without a watched folder a relative path has nothing to be relative to
  m_api->lab().unwatch();
  QCOMPARE(runWith(QJsonObject{{"file", "hud/Hud.lsl"}})["error"].toString(),
           QString("lsl_run: hud/Hud.lsl: a relative path needs a watched folder (lab_watch). Give the whole path instead."));
}

// F6 of the Script Lab test report: rlv and log_types make the run answers small enough to read
void ControlTest::smallerRunAnswers()
{
  const QString source = "default { state_entry() { llListen(1, \"\", NULL_KEY, \"\"); llOwnerSay(\"hello\"); llSetTimerEvent(1); }\n"
                         "  timer() { llSetTimerEvent(0); llOwnerSay(\"tick\"); } }";
  auto runWith = [this, &source](const QJsonObject& extra)
  {
    QJsonObject request{{"command", "lsl_run"}, {"seconds", 2}, {"source", source}};
    for (auto it = extra.begin(); it != extra.end(); ++it) request[it.key()] = it.value();
    return m_api->execute(request);
  };
  // the default stays the same: the whole rlv block and every log entry
  QJsonObject whole = runWith(QJsonObject());
  QVERIFY2(whole["ok"].toBool(), qPrintable(whole["error"].toString()));
  QVERIFY(whole["rlv"].toObject().contains("state"));
  QVERIFY(!whole.contains("log_left_out"));
  // rlv false, and "used" without any RLV line
  QVERIFY(!runWith(QJsonObject{{"rlv", false}}).contains("rlv"));
  QVERIFY(!runWith(QJsonObject{{"rlv", "used"}}).contains("rlv"));
  QVERIFY(runWith(QJsonObject{{"rlv", true}})["rlv"].toObject().contains("state"));
  // "used" keeps it when a script sent an RLV line
  QJsonObject request{{"command", "lsl_run"}, {"seconds", 1}, {"rlv", "used"}, {"source", "default { state_entry() { llOwnerSay(\"@detach=n\"); } }"}};
  QVERIFY(m_api->execute(request)["rlv"].toObject().contains("state"));
  // log_types: only those entries, and how many were left out
  QJsonObject small = runWith(QJsonObject{{"log_types", QJsonArray{"owner_say"}}, {"rlv", false}});
  QVERIFY2(small["ok"].toBool(), qPrintable(small["error"].toString()));
  QCOMPARE(small["log"].toArray().size(), 2);
  for (const QJsonValue& e : small["log"].toArray()) QCOMPARE(e.toObject()["type"].toString(), QString("owner_say"));
  QCOMPARE(small["log_left_out"].toInt(), whole["log"].toArray().size() - 2);
  QVERIFY(QJsonDocument(small).toJson(QJsonDocument::Compact).size() * 4 < QJsonDocument(whole).toJson(QJsonDocument::Compact).size());
  // lsl_event takes them too
  QJsonObject event = m_api->execute(QJsonObject{{"command", "lsl_event"}, {"type", "chat"}, {"channel", 1}, {"text", "x"}, {"seconds", 1},
                                                  {"rlv", false}, {"log_types", QJsonArray{"listen"}}});
  QVERIFY2(event["ok"].toBool(), qPrintable(event["error"].toString()));
  QVERIFY(!event.contains("rlv"));
  for (const QJsonValue& e : event["log"].toArray()) QCOMPARE(e.toObject()["type"].toString(), QString("listen"));
  // wrong values are refused with a clear answer
  QCOMPARE(runWith(QJsonObject{{"rlv", "some"}})["error"].toString(),
           QString("lsl_run: \"rlv\" must be true (the whole rlv block, the default), false (left out) or \"used\" (only when a script sent an RLV line or something is held)."));
  QVERIFY(runWith(QJsonObject{{"log_types", QJsonArray()}})["error"].toString().startsWith("lsl_run: \"log_types\" must be a list of 1 to 64"));
  QVERIFY(runWith(QJsonObject{{"log_types", QJsonArray{1}}})["error"].toString().startsWith("lsl_run: \"log_types\" must hold"));
  // lab_result takes them: the run answers inside it are filtered
  QJsonObject result = m_api->execute(QJsonObject{{"command", "lab_result"}, {"rlv", false}, {"log_types", QJsonArray{"owner_say"}}});
  QVERIFY2(result["ok"].toBool(), qPrintable(result["error"].toString()));
}

// WP-29: lsl_crawl presses every button of every menu and names what it found (crawler 2.0: many presses in one run)
void ControlTest::lslCrawlPressesEveryButton()
{
  const QString source =
    "integer ch = -71; menu(key id) { llDialog(id, \"Main\", [\"Sub\", \"Quiet\", \" \", \"Close\"], ch); }"
    " default { state_entry() { llListen(ch, \"\", NULL_KEY, \"\"); } touch_start(integer n) { menu(llDetectedKey(0)); }"
    " listen(integer c, string n, key id, string m) { if (m == \"Sub\") llDialog(id, \"Sub 1.5\", [\"Next\", \"Close\"], ch);"
    " else if (m == \"Next\") llDialog(id, \"Sub 2.5\", [\"Next\", \"Close\"], ch); else if (m == \" \") menu(id); } }";
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["level"].toString(), QString("simulated"));
  QVERIFY(answer["complete"].toBool());
  // "Sub 1.5" and "Sub 2.5" are one dialog (numbers are left out), so Next is pressed once
  const QJsonArray dialogs = answer["dialogs"].toArray();
  QCOMPARE(dialogs.size(), 2);
  QCOMPARE(dialogs[1].toObject()["where"].toString(), QString("(open) > Sub"));
  // crawler 2.0: one run opens the menu, one presses the four buttons of Main (the menu opened again after each),
  // one presses the two of Sub; "chain": 1 starts the world again for every press, as before
  QCOMPARE(answer["runs"].toInt(), 1 + 1 + 1);
  const QJsonObject buttons = answer["coverage"].toObject()["buttons"].toObject();
  QCOMPARE(buttons["pressed"].toInt(), 6);
  QCOMPARE(buttons["total"].toInt(), 6);
  QCOMPARE(dialogs[1].toObject()["not_pressed"].toArray().size(), 0);
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}, {"chain", 1}})["runs"].toInt(), 1 + 4 + 2);
  QStringList codes;
  for (const QJsonValue& f : answer["findings"].toArray()) codes << f.toObject()["code"].toString() + " " + f.toObject()["where"].toString();
  QCOMPARE(codes, QStringList({"dialog-no-back (open) > Sub", "button-silent (open) > Quiet"}));
  QVERIFY(answer["passed"].toBool());
  // limits and wrong fields are refused before anything runs
  answer = m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}, {"max_runs", 2}});
  QCOMPARE(answer["complete"].toBool(), false);
  QCOMPARE(answer["runs"].toInt(), 2);
  QVERIFY(!m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}})["ok"].toBool());
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}, {"max_runs", 0}})["error"].toString(),
           QString("lsl_crawl: \"max_runs\" must be a whole number from 1 to 5000."));
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}, {"chain", 0}})["error"].toString(),
           QString("lsl_crawl: \"chain\" must be a whole number from 1 to 100."));
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", source}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}, {"no_close", "all"}})["error"].toString(),
           QString("lsl_crawl: \"no_close\" must be \"summary\", \"each\" or \"off\"."));
  QVERIFY(!m_api->execute(QJsonObject{{"command", "lsl_crawl"}, {"source", "default {"}, {"entry", QJsonArray{QJsonObject{{"type", "touch"}}}}})["ok"].toBool());
}

// F9 of the Script Lab test report: lsl_run and lab_watch check expectations, as pinglyscript's test files do
void ControlTest::expectInRunAndWatch()
{
  const QString source = "default { state_entry() { llOwnerSay(\"Ready\"); llDialog(llGetOwner(), \"Menu\", [\"Lock\", \"Unlock\"], -9); } }";
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 1}, {"source", source},
      {"expect", QJsonArray{QJsonObject{{"said", "ready"}}, QJsonObject{{"dialog_buttons", QJsonArray{"Lock", "Unlock"}}}, QJsonObject{{"said", "Locked"}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["expects_total"].toInt(), 3);
  QCOMPARE(answer["expects_passed"].toInt(), 2);
  const QJsonArray results = answer["expects"].toArray();
  QVERIFY(results[0].toObject()["ok"].toBool());
  QVERIFY(results[1].toObject()["ok"].toBool());
  QCOMPARE(results[2].toObject()["ok"].toBool(), false);
  QCOMPARE(results[2].toObject()["why"].toString(), QString("no chat line containing \"Locked\""));
  // checked before log_types makes the answer smaller
  answer = m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 1}, {"source", source}, {"log_types", QJsonArray{"error"}},
                                       {"expect", QJsonArray{QJsonObject{{"said", "Ready"}}}}});
  QCOMPARE(answer["expects_passed"].toInt(), 1);
  QCOMPARE(answer["log"].toArray().size(), 0);
  // a wrong expectation is refused before the run
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"expect", QJsonArray{QJsonObject{{"sayd", "x"}}}}})["error"].toString(),
           "lsl_run: expect 1: unknown key \"sayd\". Keys: " + lsl::Expect::keys().join(", ") + ".");
  QVERIFY(!m_api->execute(QJsonObject{{"command", "lsl_run"}, {"source", source}, {"expect", "said"}})["ok"].toBool());
  // issue 648: a test input that is refused fails no_errors (here: a text box answer, the script showed a dialog),
  // unless a log expectation of the same list asks for the rejection
  const QJsonArray lostPress{QJsonObject{{"at", 1}, {"type", "textbox"}, {"text", "hi"}}};
  answer = m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 2}, {"source", source}, {"inputs", lostPress},
                                       {"expect", QJsonArray{QJsonObject{{"no_errors", true}}}}});
  QCOMPARE(answer["expects_passed"].toInt(), 0);
  QCOMPARE(answer["expects"].toArray()[0].toObject()["why"].toString(),
           QString("the textbox input at t=1 was rejected: The object has not shown a text box (llTextBox), so there is nothing to answer"));
  answer = m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 2}, {"source", source}, {"inputs", lostPress},
                                       {"expect", QJsonArray{QJsonObject{{"no_errors", true}}, QJsonObject{{"log", QJsonObject{{"type", "input"}, {"error", "text box"}}}}}}});
  QCOMPARE(answer["expects_passed"].toInt(), 2);
  // issue 647: an empty text box answer is an answer; only a missing "text" is refused
  const QString box = "default { state_entry() { llListen(-3, \"\", NULL_KEY, \"\"); llTextBox(llGetOwner(), \"Name\", -3); }"
                      " listen(integer c, string n, key id, string m) { llOwnerSay(\"got [\" + m + \"]\"); } }";
  answer = m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 2}, {"source", box},
                                       {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "textbox"}, {"text", ""}}}},
                                       {"expect", QJsonArray{QJsonObject{{"said", "got []"}, {"exact", true}}, QJsonObject{{"no_errors", true}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["expects_passed"].toInt(), 2);
  QVERIFY(m_api->execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 2}, {"source", box}, {"inputs", QJsonArray{QJsonObject{{"at", 1}, {"type", "textbox"}}}}})
            ["error"].toString().contains("a text box answer needs \"text\""));

  // lab_watch keeps them and checks every lab_watch and lab_result answer
  QTemporaryDir work;
  QVERIFY(work.isValid());
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  m_api->setWorkFolder(work.path());
  {
    QFile f(work.filePath("Menu.lsl"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(source.toUtf8());
  }
  answer = m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", work.path()}, {"seconds", 1},
                                       {"expect", QJsonArray{QJsonObject{{"said", "Ready"}}, QJsonObject{{"no_errors", true}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["expects_passed"].toInt(), 2);
  answer = m_api->execute(QJsonObject{{"command", "lab_result"}});
  QCOMPARE(answer["expects_total"].toInt(), 2);
  QCOMPARE(answer["expects_passed"].toInt(), 2);
  // lab_watch without expect, and lab_unwatch, clear them
  m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", work.path()}});
  QVERIFY(!m_api->execute(QJsonObject{{"command", "lab_result"}}).contains("expects"));
  QVERIFY(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", work.path()}, {"expect", QJsonArray{QJsonObject{{"nope", 1}}}}})["error"].toString()
            .startsWith("lab_watch: expect 1: unknown key \"nope\"."));
}

void ControlTest::labWatchWritesNothing()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  m_api->setAiReadFolders({QDir::tempPath()});
  QVERIFY(QDir(dir.path()).mkpath("notecards/sub"));
  const QList<QPair<QString, QByteArray>> files = {
    {"collar.lsl", "default { state_entry() { llOwnerSay(\"hi\"); } }"},
    {"broken.lsl", "default { state_entry() { llOwnerSay(1); } }"},
    {"notecards/config.txt", "name=test\n"},
    {".hidden.lsl", "default { state_entry() { } }"},
  };
  for (const auto& entry : files)
  {
    QFile file(dir.filePath(entry.first));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(entry.second);
  }
  const QStringList before = folderSnapshot(dir.path());
  QCOMPARE(before.size(), 6);   // 4 files, 2 folders

  QJsonObject answer = m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", dir.path()}, {"seconds", 1}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  m_api->lab().rescan();
  QTRY_VERIFY_WITH_TIMEOUT(run(R"({"command":"lab_result"})")["runs"].toInt() >= 1, 10000);
  m_api->execute(QJsonObject{{"command", "lab_result"}, {"file", "broken.lsl"}});
  m_api->execute(QJsonObject{{"command", "lab_result"}, {"file", "collar.lsl"}});
  m_api->lab().rescan();
  QVERIFY(run(R"({"command":"lab_unwatch"})")["ok"].toBool());

  QCOMPARE(folderSnapshot(dir.path()), before);
}

void ControlTest::scriptLabLiveCommands()
{
  const int frames = m_animation->getNumberOfFrames();
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  // never leave a watch on a folder that is about to be removed, even when a check fails
  const auto stopWatching = qScopeGuard([this] { m_api->lab().unwatch(); });
  // the temporary folders are allowed as if the user had added them in the AI Assistant window (WP-03)
  m_api->setAiReadFolders({QDir::tempPath()});

  QJsonObject answer = run(R"({"command":"lab_result"})");
  QCOMPARE(answer["ok"].toBool(), true);
  QCOMPARE(answer["watching"].toBool(), false);
  QVERIFY(answer["result"].isNull());
  QCOMPARE(answer["note"].toString(), QString("No folder is watched. Start with lab_watch and the folder's path."));

  QCOMPARE(run(R"({"command":"lab_watch"})")["error"].toString(),
           QString("lab_watch needs \"path\": the whole path of the folder with the .lsl scripts."));
  QCOMPARE(run(R"({"command":"lab_watch","path":"relative/folder"})")["error"].toString(),
           QString("lab_watch: Give the whole path of the folder, not a relative one."));
  QCOMPARE(run(R"({"command":"lab_watch","path":"/x","fast":true})")["error"].toString(),
           QString("lab_watch: unknown option \"fast\". Options: path, seconds, inputs, keep_rlv, linkset, script_memory, avatars, transfers, order, seed, permissions, replies, relay, startup, rlv_folders."));
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", dir.path()}, {"permissions", QJsonObject()}})["error"].toString(),
           QString("lab_watch: \"permissions\" must be a list of the owner's answers to llRequestPermissions, each {\"result\", \"delay\"}."));
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", dir.path()}, {"seconds", 5000}})["error"].toString(),
           QString("lab_watch: \"seconds\" must be between 0 and 3600 (simulated seconds)."));
  QCOMPARE(run(R"({"command":"lab_unwatch","now":1})")["error"].toString(), QString("lab_unwatch takes no options."));

  // an empty folder, then a script with an error, then the fixed script
  answer = m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", dir.path()}, {"seconds", 1}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["folder"].toString(), shown(QFileInfo(dir.path()).canonicalFilePath()));
  QCOMPARE(answer["scripts"].toArray().size(), 0);
  QCOMPARE(answer["runs"].toInt(), 0);
  QVERIFY(answer["result"].isNull());
  QCOMPARE(answer["note"].toString(), QString("No .lsl file in the folder yet. Save one there and call lab_result."));

  {
    QFile file(dir.filePath("collar.lsl"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("default { state_entry() { llOwnerSay(1); } }");
  }
  m_api->lab().rescan();   // the change is looked at now, not when the system's notice comes
  QTRY_COMPARE_WITH_TIMEOUT(run(R"({"command":"lab_result"})")["runs"].toInt(), 1, 10000);
  answer = run(R"({"command":"lab_result"})");
  QCOMPARE(answer["watching"].toBool(), true);
  QCOMPARE(answer["scripts"].toArray(), QJsonArray({"collar.lsl"}));
  QJsonObject result = answer["result"].toObject();
  QCOMPARE(result["file"].toString(), QString("collar.lsl"));
  QCOMPARE(result["valid"].toBool(), false);
  QCOMPARE(result["errors"].toArray().size(), 1);
  QCOMPARE(result["errors"].toArray().first().toObject()["line"].toInt(), 1);
  QCOMPARE(result["errors"].toArray().first().toObject()["column"].toInt(), 38);

  QVERIFY(LaterFile::write(dir.filePath("collar.lsl"), "default { state_entry() { llOwnerSay(\"locked\"); } }"));
  m_api->lab().rescan();   // the change is looked at now, not when the system's notice comes
  QTRY_COMPARE_WITH_TIMEOUT(run(R"({"command":"lab_result"})")["runs"].toInt(), 2, 10000);
  result = m_api->execute(QJsonObject{{"command", "lab_result"}, {"file", "collar.lsl"}})["result"].toObject();
  QCOMPARE(result["valid"].toBool(), true);
  QCOMPARE(result["run"].toInt(), 2);
  QJsonArray said;
  for (const QJsonValue& v : result["result"].toObject()["log"].toArray())
    if (v.toObject()["type"] == "owner_say") said.append(v.toObject()["text"]);
  QCOMPARE(said, QJsonArray({"locked"}));
  QCOMPARE(result["result"].toObject()["time"].toDouble(), 1.0);

  QCOMPARE(run(R"({"command":"lab_result","file":"other.lsl"})")["error"].toString(),
           QString("lab_result: \"other.lsl\" is not a watched script. The scripts are listed in \"scripts\" of lab_result without file."));
  QCOMPARE(run(R"({"command":"lab_result","file":3})")["error"].toString(),
           QString("lab_result: \"file\" must be a script path relative to the watched folder."));

  // after lab_unwatch a saved change is not run
  QCOMPARE(run(R"({"command":"lab_unwatch"})")["was_watching"].toBool(), true);
  QCOMPARE(run(R"({"command":"lab_unwatch"})")["was_watching"].toBool(), false);
  QVERIFY(LaterFile::write(dir.filePath("collar.lsl"), "default { state_entry() { llOwnerSay(\"again\"); } }"));
  m_api->lab().rescan();   // not watched any more: nothing runs
  QTest::qWait(1000);   // nor later, when a notice could still come
  answer = run(R"({"command":"lab_result"})");
  QCOMPARE(answer["watching"].toBool(), false);
  QCOMPARE(answer["runs"].toInt(), 2);
  QCOMPARE(answer["linkset"].toBool(), false);
  QVERIFY(!answer.contains("folder_result"));

  // lane 1, job B: "linkset": true watches the folder as one object; a link message reaches the other prim
  QTemporaryDir objectDir;
  QVERIFY(objectDir.isValid());
  QVERIFY(QDir(objectDir.path()).mkpath("Cuff"));
  {
    QFile root(objectDir.filePath("main.lsl"));
    QVERIFY(root.open(QIODevice::WriteOnly));
    root.write("default { state_entry() { llMessageLinked(LINK_ALL_OTHERS, 1, \"lock\", NULL_KEY); } }");
    QFile cuff(objectDir.filePath("Cuff/cuff.lsl"));
    QVERIFY(cuff.open(QIODevice::WriteOnly));
    cuff.write("default { link_message(integer s, integer n, string t, key k) { llOwnerSay(\"cuff \" + t); } }");
  }
  QCOMPARE(m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", objectDir.path()}, {"linkset", 1}})["error"].toString(),
           QString("lab_watch: \"linkset\" must be true (the folder is one object) or false (every script on its own)."));
  answer = m_api->execute(QJsonObject{{"command", "lab_watch"}, {"path", objectDir.path()}, {"seconds", 1}, {"linkset", true}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["linkset"].toBool(), true);
  QCOMPARE(answer["runs"].toInt(), 3);   // runs count since the program started: one run of the whole folder
  QCOMPARE(answer["scripts"].toArray(), QJsonArray({"Cuff/cuff.lsl", "main.lsl"}));
  answer = m_api->execute(QJsonObject{{"command", "lab_result"}, {"file", "Cuff/cuff.lsl"}});
  QCOMPARE(answer["linkset"].toBool(), true);
  result = answer["result"].toObject();
  QCOMPARE(result["prim"].toString(), QString("Cuff"));
  QCOMPARE(result["link"].toInt(), 2);
  QJsonArray cuffSaid;
  for (const QJsonValue& v : result["result"].toObject()["log"].toArray())
    if (v.toObject()["type"] == "owner_say") cuffSaid.append(QJsonArray{v.toObject()["text"], v.toObject()["script"], v.toObject()["prim"], v.toObject()["file"]});
  QCOMPARE(cuffSaid, QJsonArray({QJsonArray{"cuff lock", "cuff", "Cuff", "Cuff/cuff.lsl"}}));
  const QJsonObject folderResult = answer["folder_result"].toObject();
  QCOMPARE(folderResult["ok"].toBool(), true);
  QCOMPARE(folderResult["run"].toInt(), 3);
  QCOMPARE(folderResult["linkset"].toObject()["object"].toString(), QFileInfo(objectDir.path()).fileName());
  QCOMPARE(folderResult["linkset"].toObject()["prims"].toArray().size(), 2);
  // job 23: lab_result answers what the page Improve a setup shows, the same as the page's own functions make it
  {
    const QJsonObject improve = answer["improve"].toObject();
    QCOMPARE(improve["ran"].toBool(), true);
    QVERIFY(!improve.contains("not_run"));
    QCOMPARE(improve["replayed"].toBool(), false);
    QCOMPARE(improve["compared"].toBool(), false);
    QCOMPARE(improve["weight_changes"].toArray(), QJsonArray());
    QCOMPARE(improve["log_full"].toBool(), false);
    const QJsonObject weight = improve["weight"].toObject();
    QCOMPARE(weight, LabWeight::toJson(m_api->lab().weight()));
    QCOMPARE(weight["valid"].toBool(), true);
    QCOMPARE(weight["scripts"].toInt(), 2);
    const LabFolder::Linkset linkset = LabFolder::open(objectDir.path());
    const QJsonObject page = LabImprove::toJson(LabImprove::suggest(linkset, m_api->lab().weight()),
                                                LabImprove::canRun(linkset, m_api->lab().folderResult()));
    QCOMPARE(improve["suggestions"].toArray(), page["suggestions"].toArray());
    QCOMPARE(improve["can_run"].toArray(), page["can_run"].toArray());
    QJsonArray verdicts;
    for (const QJsonValue& v : improve["can_run"].toArray())
      verdicts.append(QJsonArray{v.toObject()["script"], v.toObject()["prim"], v.toObject()["verdict"]});
    QCOMPARE(verdicts, QJsonArray({QJsonArray{"main", QFileInfo(objectDir.path()).fileName(), "runs"}, QJsonArray{"cuff", "Cuff", "runs"}}));
  }

  // job A3: lab_replay replays recipe.rlvtest in a world of its own and says what changed since last time
  QCOMPARE(run(R"({"command":"lab_replay","fast":true})")["error"].toString(), QString("lab_replay takes no options."));
  QCOMPARE(run(R"({"command":"lab_replay"})")["error"].toString(), QString("lab_replay: There is no recipe yet. Record what you do first."));
  answer = run(R"({"command":"lab_result"})");
  QCOMPARE(answer["recording"].toBool(), false);
  QVERIFY(answer["recipe"].isNull());
  QVERIFY(answer["replay"].isNull());
  {
    QFile recipe(objectDir.filePath("recipe.rlvtest"));
    QVERIFY(recipe.open(QIODevice::WriteOnly));
    recipe.write("# made by the test\nsend @fly=n\nwait 1\n");
  }
  answer = run(R"({"command":"lab_replay"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["ran"].toBool(), true);
  QCOMPARE(answer["steps"].toInt(), 2);
  QCOMPARE(answer["done"].toInt(), 2);
  QCOMPARE(answer["first"].toBool(), true);
  QCOMPARE(answer["facts"].toArray(), QJsonArray({"Fly is blocked.", "Cuff is saying \"cuff lock\"."}));
  QCOMPARE(answer["steps_text"].toArray(), QJsonArray({"send @fly=n", "wait 1"}));
  QVERIFY(QFile::exists(objectDir.filePath("recipe.rlvresult")));
  // the replay's RLV state is its own: rlv_state does not hold the recipe's line
  QVERIFY(!m_api->rlv().has("fly"));
  answer = run(R"({"command":"lab_replay"})");
  QCOMPARE(answer["first"].toBool(), false);
  QCOMPARE(answer["changes"].toArray(), QJsonArray());
  QCOMPARE(answer["passed"].toBool(), true);   // package A: no expect line, nothing failed
  QCOMPARE(answer["expects"].toInt(), 0);
  QCOMPARE(answer["failures"].toArray(), QJsonArray());
  // package A: expect lines give passed and failures (line, step, text)
  {
    QFile recipe(objectDir.filePath("recipe.rlvtest"));
    QVERIFY(recipe.open(QIODevice::WriteOnly | QIODevice::Truncate));
    recipe.write("expect not blocked:fly\nsend @fly=n\nexpect blocked:fly\nsay 5 hello\nexpect said:Cuff cuff lock\n");
  }
  answer = run(R"({"command":"lab_replay"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["passed"].toBool(), true);
  QCOMPARE(answer["expects"].toInt(), 3);
  QCOMPARE(answer["failures"].toArray(), QJsonArray());
  QCOMPARE(answer["steps"].toInt(), 2);
  {
    QFile recipe(objectDir.filePath("recipe.rlvtest"));
    QVERIFY(recipe.open(QIODevice::WriteOnly | QIODevice::Truncate));
    recipe.write("send @fly=n\nexpect not blocked:fly\nexpect said:Cuff other text\nexpect lock:main\n");
  }
  answer = run(R"({"command":"lab_replay"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["passed"].toBool(), false);
  QCOMPARE(answer["expects"].toInt(), 3);
  QCOMPARE(answer["failures"].toArray(),
           QJsonArray({QJsonObject{{"line", 2}, {"step", 1}, {"text", "Line 2: expected blocked:fly not to be true, but Fly is blocked."}},
                       QJsonObject{{"line", 3}, {"step", 1}, {"text", "Line 3: expected said:Cuff with \"other text\", but Cuff is saying \"cuff lock\"."}},
                       QJsonObject{{"line", 4}, {"step", 1}, {"text", "Line 4: expected lock:main, but it is not true here."}}}));
  {
    QFile recipe(objectDir.filePath("recipe.rlvtest"));
    QVERIFY(recipe.open(QIODevice::WriteOnly | QIODevice::Truncate));
    recipe.write("send @fly=n\nexpect blocked:nonsense\n");
  }
  QVERIFY(run(R"({"command":"lab_replay"})")["error"].toString().startsWith("lab_replay: The recipe has a mistake. Line 2: \"blocked:nonsense\" is not an action"));
  answer = run(R"({"command":"lab_result"})");
  QCOMPARE(answer["recipe"].toString(), QString("recipe.rlvtest"));
  QCOMPARE(answer["replay"].toObject()["facts"].toArray().size(), 2);
  QCOMPARE(run(R"({"command":"lab_unwatch"})")["was_watching"].toBool(), true);
  QCOMPARE(run(R"({"command":"lab_replay"})")["error"].toString(),
           QString("lab_replay: no folder is watched as one object. Start with lab_watch, the folder's path and \"linkset\": true."));
  QCOMPARE(m_animation->getNumberOfFrames(), frames);
}

// Script Lab (issue 289): lsl_check and lsl_run go through the control commands and never touch the animation
void ControlTest::scriptLabLslCommands()
{
  const int frames = m_animation->getNumberOfFrames();
  QJsonObject answer = run(R"({"command":"lsl_check","source":"default { state_entry() { llOwnerSay(1); } }"})");
  QVERIFY(answer["ok"].toBool());
  QCOMPARE(answer["valid"].toBool(), false);
  QCOMPARE(answer["errors"].toArray().first().toObject()["column"].toInt(), 38);
  answer = run(R"({"command":"lsl_run","source":"default { state_entry() { llOwnerSay(\"hi\"); } }","seconds":1})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  bool said = false;
  for (const QJsonValue& v : answer["log"].toArray())
    if (v.toObject()["type"] == "owner_say" && v.toObject()["text"] == "hi") said = true;
  QVERIFY(said);
  QVERIFY(!run(R"({"command":"lsl_run"})")["ok"].toBool());
  QCOMPARE(m_animation->getNumberOfFrames(), frames);
}

// Script Lab step 4 (issue 290): a script's llOwnerSay("@detach=n") shows in rlv_state, and keep_rlv is checked
void ControlTest::scriptLabLslRlv()
{
  FakeHost host(nullptr);
  ControlApi api(&host);
  QJsonObject answer = api.execute(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { llOwnerSay(\"@detach=n\"); } }"}, {"seconds", 1}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["rlv"].toObject()["state"].toObject()["blocked"].toArray(), QJsonArray({"detach"}));
  answer = api.execute(QJsonObject{{"command", "rlv_state"}});
  QCOMPARE(answer["blocked"].toArray(), QJsonArray({"detach"}));
  QVERIFY(!api.execute(QJsonObject{{"command", "lsl_run"}, {"source", "default {}"}, {"keep_rlv", "yes"}})["ok"].toBool());
  // the next run starts from an empty state unless keep_rlv is true
  api.execute(QJsonObject{{"command", "lsl_run"}, {"source", "default { state_entry() { } }"}, {"seconds", 1}});
  QCOMPARE(api.execute(QJsonObject{{"command", "rlv_state"}})["blocked"].toArray().size(), 0);

  // Script Lab step 5 (issue 291): several objects, then lsl_event touches one; its RLV line shows in rlv_state
  answer = api.execute(QJsonObject{{"command", "lsl_run"}, {"seconds", 1},
                                   {"objects", QJsonArray{QJsonObject{{"name", "hud"}, {"source", "default { touch_start(integer n) { llSay(5, \"lock\"); } }"}},
                                                          QJsonObject{{"name", "cuffs"}, {"attached", 5}, {"source", "default { state_entry() { llListen(5, \"\", NULL_KEY, \"lock\"); } listen(integer c, string n, key id, string m) { llOwnerSay(\"@detach=n\"); } }"}}}}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  answer = api.execute(QJsonObject{{"command", "lsl_event"}, {"type", "touch"}, {"object", "hud"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["time"].toDouble(), 2.0);
  QCOMPARE(api.execute(QJsonObject{{"command", "rlv_state"}})["objects"].toObject().keys(), QStringList({"c0ffee00-0000-4000-8000-000000000003"}));
}

void ControlTest::gridSizeUsesWideMath()
{
  // an ordinary sheet: 3 cells of 400x300 in 2 columns is 2 rows
  QCOMPARE(ScreenshotSheet::gridSize(QSize(400, 300), 2, 3), QSize(800, 600));
  // 50000 * 50000 does not fit 32 bits: refused, not wrapped to a small or negative size
  QCOMPARE(ScreenshotSheet::gridSize(QSize(50000, 10), 50000, 1), QSize());
  QCOMPARE(ScreenshotSheet::gridSize(QSize(100000, 100000), 100000, 100000), QSize());
  // the biggest width that still fits
  QCOMPARE(ScreenshotSheet::gridSize(QSize(1, 1), INT_MAX, 1), QSize(INT_MAX, 1));
  // not valid requests
  QCOMPARE(ScreenshotSheet::gridSize(QSize(0, 5), 2, 3), QSize());
  QCOMPARE(ScreenshotSheet::gridSize(QSize(5, 5), 0, 3), QSize());
  QCOMPARE(ScreenshotSheet::gridSize(QSize(5, 5), 2, 0), QSize());
  QVERIFY(ScreenshotSheet::grid(QVector<QImage>(), 2).isNull());
}

void ControlTest::projectKeepsBigPicturesExact()
{
  // identity matrices: x = -1 is the left edge, x = +1 the right edge, y = +1 the top
  const QList<QPair<QString, QVector3D>> world = {{"hip", QVector3D(1, 1, 0)}, {"abdomen", QVector3D(-1, -1, 0)}};
  const QVector<ScreenshotSheet::Mark> marks = ScreenshotSheet::project(world, QMatrix4x4(), QSize(2000000000, 2000000000));
  QCOMPARE(marks.size(), 2);
  QCOMPARE(marks[0].at, QPointF(2000000000.0, 0.0));
  QCOMPARE(marks[1].at, QPointF(0.0, 2000000000.0));
}

// ------------------------------------------------------------ a dialog is open

// A dialog runs a nested event loop: a command that changes the document gets 503 then, the
// document stays as it was, and the same command works once the dialog is closed
void ControlTest::serverRefusesChangesWhileADialogIsOpen()
{
  QSignalSpy contact(m_server, &ControlServer::contact);
  bool sawDialog = false;
  QByteArray pose, open, fresh, state;
  QDialog dialog;
  dialog.setWindowTitle("Settings test");
  QTimer::singleShot(0, &dialog, [&]()
  {
    sawDialog = ControlServer::dialogOpen();
    pose = post(R"({"command":"set_pose","frame":3,"joints":{"lShin":[30,0,0]}})", "X-PinglyMotion-Client: Test AI\r\n");
    open = post(R"({"command":"open_file","path":"walk.dingle"})");
    fresh = post(R"({"command":"new_animation"})");
    state = post(R"({"command":"state"})");
    dialog.reject();
  });
  dialog.exec();
  QVERIFY(sawDialog);

  // the answer: 503, Retry-After 2, and a JSON error that says what to do
  QCOMPARE(statusOf(pose), 503);
  QVERIFY(pose.startsWith("HTTP/1.1 503 Service Unavailable\r\n"));
  QVERIFY(pose.left(pose.indexOf("\r\n\r\n")).contains("\r\nRetry-After: 2\r\n"));
  const QJsonObject busy = bodyOf(pose);
  QCOMPARE(busy["ok"].toBool(true), false);
  QCOMPARE(busy["busy"].toString(), QString("dialog"));
  QCOMPARE(busy["retry_after"].toInt(), 2);
  QVERIFY(busy["error"].toString().startsWith("A dialog is open in PinglyMotion. Close it and try again."));
  // F8: the answer names the open window
  QCOMPARE(busy["open_dialog"].toString(), QString("Settings test"));
  QVERIFY2(busy["error"].toString().endsWith(" The open window is \"Settings test\"."), qPrintable(busy["error"].toString()));
  QCOMPARE(statusOf(open), 503);
  QCOMPARE(statusOf(fresh), 503);

  // nothing changed: no key, no file opened
  BVHNode* shin = findNodeOrNull(m_animation, "lShin");
  QVERIFY(shin);
  QVERIFY(!shin->isKeyframe(2));
  QCOMPARE(m_host->opened, QString());
  QCOMPARE(m_host->animation(), m_animation);

  // reading works while the dialog is open
  QCOMPARE(statusOf(state), 200);
  QCOMPARE(bodyOf(state)["frames"].toInt(), 30);

  // the status bar sees the refused command as a failed one
  QVERIFY(contact.count() >= 1);
  QCOMPARE(contact.first().at(0).toString(), QString("Test AI"));
  QCOMPARE(contact.first().at(1).toString(), QString("set_pose"));
  QCOMPARE(contact.first().at(2).toBool(), false);

  // the dialog is closed: the same command works
  QVERIFY(!ControlServer::dialogOpen());
  const QByteArray again = post(R"({"command":"set_pose","frame":3,"joints":{"lShin":[30,0,0]}})");
  QCOMPARE(statusOf(again), 200);
  QVERIFY(bodyOf(again)["ok"].toBool());
  QVERIFY(!again.contains("Retry-After"));
  QVERIFY(shin->isKeyframe(2));
}

// a native file picker is not a Qt window: the DialogGuard around it (src/dialogguard.h) counts
void ControlTest::serverRefusesChangesWhileAFilePickerIsOpen()
{
  QCOMPARE(m_animation->getNumberOfFrames(), 30);
  {
    const DialogGuard open;
    const QByteArray refused = post(R"({"command":"set_frame_count","frames":40})");
    QCOMPARE(statusOf(refused), 503);
    QCOMPARE(bodyOf(refused)["busy"].toString(), QString("dialog"));
    QCOMPARE(m_animation->getNumberOfFrames(), 30);
    QCOMPARE(statusOf(post(R"({"command":"save_file","path":"guarded.dingle"})")), 503);
    QCOMPARE(statusOf(post(R"({"command":"export_anim","path":"guarded.anim"})")), 503);
    QCOMPARE(statusOf(post(R"({"command":"keys"})")), 200);
  }
  const QByteArray done = post(R"({"command":"set_frame_count","frames":40})");
  QCOMPARE(statusOf(done), 200);
  QVERIFY(bodyOf(done)["ok"].toBool());
  QCOMPARE(m_animation->getNumberOfFrames(), 40);
}

// ------------------------------------------------------------ joint_positions (WP-02, task A1)

// every joint on every frame by default; the same points describe_pose gives, the knees
// where a standing figure has them, and the current frame never moves
void ControlTest::jointPositionsOfTheStartPose()
{
  QVERIFY(run(R"({"command":"set_frame","frame":5})")["ok"].toBool());
  const QJsonObject answer = run(R"({"command":"joint_positions"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_animation->getFrame(), 4);
  QCOMPARE(answer["from"].toInt(), 1);
  QCOMPARE(answer["to"].toInt(), 30);
  QCOMPARE(answer["frames"].toInt(), 30);
  QVERIFY(answer["axes"].toString().contains("x is the figure's left"));

  const QJsonArray order = answer["joints"].toArray();
  const QJsonObject positions = answer["positions"].toObject();
  // the whole Second Life skeleton, End Sites left out, parents first
  QVERIFY2(order.size() > 100, qPrintable(QString::number(order.size())));
  QCOMPARE(order.first().toString(), QString("hip"));
  QCOMPARE(positions.size(), order.size());
  for (const char* name : {"hip", "lShin", "rShin", "lFoot", "rFoot", "head", "mToeLeft", "mHandIndex1Left"})
  {
    QVERIFY2(order.contains(name), qPrintable(name));
    QCOMPARE(positions[name].toArray().size(), 30);
  }

  // the same numbers as describe_pose for the points it gives
  const QJsonObject pose = run(R"({"command":"describe_pose","frame":5})");
  QVERIFY(pose["ok"].toBool());
  for (const char* name : {"hip", "head", "lHand", "rHand", "lFoot", "rFoot"})
  {
    const QJsonObject described = pose["positions"].toObject()[name].toObject();
    const QJsonArray here = positions[name].toArray()[4].toArray();
    QVERIFY2(qAbs(here[0].toDouble() - described["x"].toDouble()) < 0.02 &&
             qAbs(here[1].toDouble() - described["y"].toDouble()) < 0.02 &&
             qAbs(here[2].toDouble() - described["z"].toDouble()) < 0.02, qPrintable(name));
  }

  // standing straight: the left knee on the figure's left (+x), the right knee on its right,
  // both between the ankle and the hip, and nothing moves from frame to frame
  const QJsonArray lKnee = positions["lShin"].toArray()[0].toArray();
  const QJsonArray rKnee = positions["rShin"].toArray()[0].toArray();
  const QJsonArray lAnkle = positions["lFoot"].toArray()[0].toArray();
  const QJsonArray hip = positions["hip"].toArray()[0].toArray();
  QVERIFY(lKnee[0].toDouble() > 1.0);
  QVERIFY(rKnee[0].toDouble() < -1.0);
  // the Second Life skeleton is not exactly symmetric (3.19 against 3.15)
  QVERIFY(qAbs(lKnee[0].toDouble() + rKnee[0].toDouble()) < 0.1);
  QVERIFY(lKnee[1].toDouble() > lAnkle[1].toDouble() + 10.0);
  QVERIFY(lKnee[1].toDouble() < hip[1].toDouble() - 10.0);
  QCOMPARE(positions["lShin"].toArray()[29].toArray(), lKnee);
}

// a thigh swung between two linear keys: the knee moves on every frame in between, not only on
// the keys, and moves half way at the middle frame; the ankle hangs below it
void ControlTest::jointPositionsFollowTheEasingBetweenKeys()
{
  for (const char* request : {R"({"command":"set_pose","frame":2,"easing":"linear","joints":{"lThigh":[0,0,0]}})",
                              R"({"command":"set_pose","frame":12,"easing":"linear","joints":{"lThigh":[-40,0,0]}})"})
  {
    const QJsonObject answer = run(request);
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  }
  const QJsonObject answer = run(R"({"command":"joint_positions","joints":["rShin","lShin"],"from":2,"to":12})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frames"].toInt(), 11);
  // skeleton order, whatever order the request used; only the joints asked for
  QCOMPARE(answer["joints"].toArray(), (QJsonArray{"lShin", "rShin"}));
  QCOMPARE(answer["positions"].toObject().size(), 2);

  const QJsonArray knee = answer["positions"].toObject()["lShin"].toArray();
  const QJsonArray still = answer["positions"].toObject()["rShin"].toArray();
  QCOMPARE(knee.size(), 11);
  auto z = [](const QJsonArray& track, int i) { return track[i].toArray()[2].toDouble(); };
  const double travel = z(knee, 10) - z(knee, 0);
  QVERIFY2(qAbs(travel) > 5.0, qPrintable(QString::number(travel)));
  for (int i = 1; i < 11; i++)
  {
    // every in-between frame moves the same way, a little further each frame
    QVERIFY2((z(knee, i) - z(knee, i - 1)) * travel > 0, qPrintable(QString::number(i)));
    QCOMPARE(still[i].toArray(), still[0].toArray());
  }
  // linear: 20 degrees at frame 7, so the knee is on the circle half way round, not half way along the line
  const double angle = qDegreesToRadians(20.0);
  const double thigh = qSqrt(qPow(z(knee, 10) - z(knee, 0), 2) + qPow(knee[10].toArray()[1].toDouble() - knee[0].toArray()[1].toDouble(), 2)) /
                       (2.0 * qSin(qDegreesToRadians(20.0)));
  QVERIFY2(qAbs(qAbs(z(knee, 5) - z(knee, 0)) - thigh * qSin(angle)) < 0.3, qPrintable(QString::number(z(knee, 5))));
}

// pairs: the distance on every frame, with the smallest and largest and their frames;
// positions: false leaves the positions out
void ControlTest::jointPositionsMeasurePairs()
{
  // the knees come together at frame 10 and go back apart by frame 20
  for (const char* request : {R"({"command":"set_pose","frame":2,"easing":"linear","joints":{"lThigh":[0,0,0],"rThigh":[0,0,0]}})",
                              R"({"command":"set_pose","frame":10,"easing":"linear","joints":{"lThigh":[0,0,6],"rThigh":[0,0,-6]}})",
                              R"({"command":"set_pose","frame":20,"easing":"linear","joints":{"lThigh":[0,0,0],"rThigh":[0,0,0]}})"})
  {
    const QJsonObject answer = run(request);
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  }
  const QJsonObject answer = run(R"({"command":"joint_positions","positions":false,"pairs":[["lShin","rShin"],["lFoot","rFoot"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(!answer.contains("positions"));
  QVERIFY(!answer.contains("joints"));
  const QJsonArray pairs = answer["pairs"].toArray();
  QCOMPARE(pairs.size(), 2);
  const QJsonObject knees = pairs[0].toObject();
  QCOMPARE(knees["a"].toString(), QString("lShin"));
  QCOMPARE(knees["b"].toString(), QString("rShin"));
  QCOMPARE(knees["distance"].toArray().size(), 30);
  const QJsonObject closest = knees["min"].toObject();
  const QJsonObject widest = knees["max"].toObject();
  // one way or the other: the knees are closest or widest exactly at the key, frame 10
  const bool together = closest["frame"].toInt() == 10;
  QVERIFY2(together || widest["frame"].toInt() == 10, qPrintable(QJsonDocument(knees).toJson()));
  QVERIFY(closest["inches"].toDouble() < widest["inches"].toDouble());
  QCOMPARE(closest["metres"].toDouble(), std::round(closest["inches"].toDouble() * AnimExport::INCHES_TO_METERS * 1000.0) / 1000.0);
  // frame 1 (the reference) holds the start distance, and so does every frame from 20 on: the first one wins a tie
  const QJsonObject other = together ? widest : closest;
  QCOMPARE(other["frame"].toInt(), 1);
  QCOMPARE(knees["distance"].toArray()[0].toDouble(), knees["distance"].toArray()[29].toDouble());
  // the figure's own measure: the knees in the start pose are as far apart as describe_body's hip width or less
  QVERIFY(knees["distance"].toArray()[0].toDouble() > 2.0);
}

void ControlTest::jointPositionsRefuseBadRequests()
{
  const struct { const char* request; const char* error; } cases[] = {
    {R"({"command":"joint_positions","joints":["lShin","noSuchJoint"]})", "Unknown joint \"noSuchJoint\""},
    {R"({"command":"joint_positions","joints":[]})", "\"joints\" must be a list"},
    {R"({"command":"joint_positions","joints":"lShin"})", "\"joints\" must be a list"},
    {R"({"command":"joint_positions","joints":[3]})", "\"joints\" must be a list of joint names"},
    {R"({"command":"joint_positions","from":0})", "\"from\" must be a whole number from 1 to 30"},
    {R"({"command":"joint_positions","to":31})", "\"to\" must be a whole number from 1 to 30"},
    {R"({"command":"joint_positions","from":2.5})", "\"from\" must be a whole number"},
    {R"({"command":"joint_positions","from":"2"})", "\"from\" must be a whole number"},
    {R"({"command":"joint_positions","from":20,"to":10})", "must not be after"},
    {R"({"command":"joint_positions","pairs":[["lShin"]]})", "\"pairs\" must be a list of joint pairs"},
    {R"({"command":"joint_positions","pairs":["lShin","rShin"]})", "\"pairs\" must be a list of joint pairs"},
    {R"({"command":"joint_positions","pairs":[["lShin","lShin"]]})", "two different joints"},
    {R"({"command":"joint_positions","pairs":[["lShin","knee"]]})", "Unknown joint \"knee\""},
    {R"({"command":"joint_positions","positions":false})", "give \"pairs\""},
    {R"({"command":"joint_positions","positions":"no"})", "\"positions\" must be true or false"},
  };
  for (const auto& c : cases)
  {
    const QJsonObject answer = run(c.request);
    QVERIFY2(!answer["ok"].toBool(), c.request);
    QVERIFY2(answer["error"].toString().contains(c.error), qPrintable(QString(c.request) + " -> " + answer["error"].toString()));
  }

  // 33 pairs is one too many
  QJsonArray many;
  for (int i = 0; i < 33; i++) many.append(QJsonArray{"lShin", "rShin"});
  QJsonObject answer = m_api->execute(QJsonObject{{"command", "joint_positions"}, {"pairs", many}});
  QVERIFY(answer["error"].toString().contains("At most 32 pairs"));

  // a long clip: the whole skeleton does not fit, a few joints or only the pairs do
  QVERIFY(run(R"({"command":"set_frame_count","frames":1000})")["ok"].toBool());
  answer = run(R"({"command":"joint_positions"})");
  QVERIFY(!answer["ok"].toBool());
  QVERIFY2(answer["error"].toString().contains("at most 20000 fit in one answer"), qPrintable(answer["error"].toString()));
  answer = run(R"({"command":"joint_positions","joints":["lShin","rShin","lFoot","rFoot","hip"]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["positions"].toObject()["hip"].toArray().size(), 1000);
  answer = run(R"({"command":"joint_positions","positions":false,"pairs":[["lShin","rShin"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["pairs"].toArray()[0].toObject()["distance"].toArray().size(), 1000);
}

// ------------------------------------------------------------ compare (WP-02, task A2)

// a small walk-like animation: the thighs swing on keys 2, 9, 17, 24 and 31 (31 frames)
static void makeSwing(ControlTest*, ControlApi* api)
{
  api->execute(QJsonObject{{"command", "set_frame_count"}, {"frames", 31}});
  const struct { int frame; double left; } keys[] = {{2, 20}, {9, 0}, {17, -20}, {24, 0}, {31, 20}};
  for (const auto& key : keys)
  {
    const QJsonObject answer = api->execute(QJsonObject{{"command", "set_pose"}, {"frame", key.frame},
      {"joints", QJsonObject{{"lThigh", QJsonArray{-key.left, 0, 0}}, {"rThigh", QJsonArray{key.left, 0, 0}}}}});
    QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  }
}

// the open animation against the saved original: only the edited joint turned, the joints below it
// moved, only the frames around the edit differ (between the keys before and after it), the hip and
// the other leg are unchanged, and the new key is named
void ControlTest::compareFindsTheChangedJointsAndFrames()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  makeSwing(this, m_api);
  QJsonObject answer = run(R"({"command":"save_file","path":"original.dingle"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));

  // the same animation: no difference at all
  answer = run(R"({"command":"compare","base":"original.dingle"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY2(answer["same"].toBool(), qPrintable(QJsonDocument(answer).toJson()));
  QCOMPARE(answer["frames"].toInt(), 31);
  QCOMPARE(answer["changed_frames"].toArray(), QJsonArray());
  QCOMPARE(answer["unchanged_frames"].toInt(), 31);
  QVERIFY(answer["summary"].toString().startsWith("No difference on frames 1 to 31"));

  // swing the left leg out (Z) on a new key at frame 6, between the keys at 2 and 9
  QVERIFY(run(R"({"command":"set_pose","frame":6,"joints":{"lThigh":[-9,0,8]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_frame","frame":20})")["ok"].toBool());
  answer = run(R"({"command":"compare","base":"original.dingle"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(m_animation->getFrame(), 19);
  QVERIFY(!answer["same"].toBool());
  QCOMPARE(answer["base"].toString(), QString("original.dingle"));
  QVERIFY(answer["variant"].toString().startsWith("the open animation"));

  const QJsonArray turned = answer["turned"].toArray();
  QCOMPARE(turned.size(), 1);
  const QJsonObject thigh = turned[0].toObject();
  QCOMPARE(thigh["joint"].toString(), QString("lThigh"));
  QCOMPARE(thigh["frame"].toInt(), 6);
  QVERIFY(thigh["degrees"].toDouble() > 6.0);
  // the change fades in after key 2 and out before key 9
  QCOMPARE(thigh["frames"].toArray(), (QJsonArray{3, 8}));
  QCOMPARE(answer["changed_frames"].toArray(), (QJsonArray{QJsonArray{3, 8}}));
  QCOMPARE(answer["unchanged_frames"].toInt(), 25);

  // the knee and everything below it moved; the knee sideways (x) most at frame 6
  QStringList moved;
  for (const QJsonValue& v : answer["moved"].toArray()) moved << v.toObject()["joint"].toString();
  for (const char* name : {"lShin", "lFoot", "mToeLeft"}) QVERIFY2(moved.contains(name), name);
  for (const char* name : {"hip", "rThigh", "rShin", "rFoot", "lThigh", "head"}) QVERIFY2(!moved.contains(name), name);
  QJsonObject knee;
  for (const QJsonValue& v : answer["moved"].toArray()) if (v.toObject()["joint"] == "lShin") knee = v.toObject();
  QCOMPARE(knee["frame"].toInt(), 6);
  const QJsonArray d = knee["difference"].toArray();
  QVERIFY2(qAbs(d[0].toDouble()) > qAbs(d[2].toDouble()), qPrintable(QJsonDocument(knee).toJson()));
  QCOMPARE(knee["frames"].toArray(), (QJsonArray{3, 8}));

  // nothing on the frames outside the change, the hip position the same
  const QJsonArray byFrame = answer["by_frame"].toArray();
  QCOMPARE(byFrame.size(), 31);
  for (int frame = 1; frame <= 31; frame++)
    QVERIFY2((byFrame[frame - 1].toDouble() > 0.0) == (frame >= 3 && frame <= 8), qPrintable(QString::number(frame)));
  QCOMPARE(answer["hip_position"].toObject()["changed"].toBool(), false);

  // the new key, and nothing else, differs in the keys
  const QJsonArray keys = answer["keys"].toArray();
  QCOMPARE(keys.size(), 1);
  QCOMPARE(keys[0].toObject()["joint"].toString(), QString("lThigh"));
  QCOMPARE(keys[0].toObject()["only_variant"].toArray(), QJsonArray{6});
  QVERIFY2(answer["summary"].toString().contains("1 joint(s) turned") && answer["summary"].toString().contains("frames 3-8"),
           qPrintable(answer["summary"].toString()));

  // joints and from/to narrow it down
  answer = run(R"({"command":"compare","base":"original.dingle","joints":["rShin","lShin"],"from":10,"to":31})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(answer["same"].toBool());
  QCOMPARE(answer["by_frame"].toArray().size(), 22);

  // moving the body shows in hip_position and moves every joint
  QVERIFY(run(R"({"command":"set_position","frame":20,"x":0,"y":41.5,"z":0})")["ok"].toBool());
  answer = run(R"({"command":"compare","base":"original.dingle"})");
  const QJsonObject hip = answer["hip_position"].toObject();
  QVERIFY2(hip["changed"].toBool(), qPrintable(QJsonDocument(answer).toJson()));
  QCOMPARE(hip["frame"].toInt(), 20);
  QVERIFY(answer["moved_more"].toInt() > 0);
  QCOMPARE(answer["moved"].toArray().size(), AnimCompare::MAX_LISTED);
}

// changing only the easing of a key changes no key pose, but the frames before it: compare sees
// the in-between frames and names the easing
void ControlTest::compareSeesASoftTransitionChange()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  makeSwing(this, m_api);
  QVERIFY(run(R"({"command":"save_file","path":"original.dingle"})")["ok"].toBool());
  // the same angle at frame 17, now with an even (linear) movement into it
  QVERIFY(run(R"({"command":"set_pose","frame":17,"easing":"linear","joints":{"lThigh":[20,0,0]}})")["ok"].toBool());
  const QJsonObject answer = run(R"({"command":"compare","base":"original.dingle"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(!answer["same"].toBool());
  const QJsonArray keys = answer["keys"].toArray();
  QCOMPARE(keys.size(), 1);
  const QJsonObject key = keys[0].toObject();
  QCOMPARE(key["joint"].toString(), QString("lThigh"));
  QCOMPARE(key["easing"].toArray(), (QJsonArray{QJsonObject{{"frame", 17}, {"base", "ease-in-out"}, {"variant", "linear"}}}));
  // the keys themselves are the same, the frames between key 9 and key 17 are not
  const QJsonArray byFrame = answer["by_frame"].toArray();
  QCOMPARE(byFrame[8].toDouble(), 0.0);
  QCOMPARE(byFrame[16].toDouble(), 0.0);
  const QJsonArray changed = answer["changed_frames"].toArray();
  QVERIFY2(!changed.isEmpty(), qPrintable(QJsonDocument(answer).toJson()));
  for (const QJsonValue& range : changed)
    QVERIFY2(range.toArray()[0].toInt() >= 10 && range.toArray()[1].toInt() <= 16, qPrintable(QJsonDocument(changed).toJson()));
}

// two saved files, the open animation untouched; pairs give the knee distance in both versions;
// different lengths are said and only the common frames compared
void ControlTest::compareTwoFilesWithPairs()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  makeSwing(this, m_api);
  QVERIFY(run(R"({"command":"save_file","path":"a.dingle"})")["ok"].toBool());
  // only the swing leg out a little around the passing at frame 6 (variant C of the walk test)
  QVERIFY(run(R"({"command":"set_pose","frame":6,"joints":{"lThigh":[-9,0,6]}})")["ok"].toBool());
  QVERIFY(run(R"({"command":"save_file","path":"c.dingle"})")["ok"].toBool());
  QVERIFY(run(R"({"command":"set_frame_count","frames":40})")["ok"].toBool());
  QVERIFY(run(R"({"command":"save_file","path":"long.bvh"})")["ok"].toBool());

  QJsonObject answer = run(R"({"command":"compare","base":"a.dingle","variant":"c.dingle","pairs":[["lShin","rShin"],["lFoot","rFoot"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["variant"].toString(), QString("c.dingle"));
  QCOMPARE(answer["frame_count"].toObject()["variant"].toInt(), 31);
  const QJsonObject knees = answer["pairs"].toArray()[0].toObject();
  QCOMPARE(knees["a"].toString(), QString("lShin"));
  QCOMPARE(knees["base"].toArray().size(), 31);
  QCOMPARE(knees["variant"].toArray().size(), 31);
  const QJsonObject change = knees["largest_change"].toObject();
  QCOMPARE(change["frame"].toInt(), 6);
  QVERIFY(qAbs(change["inches"].toDouble()) > 0.5);
  QCOMPARE(change["inches"].toDouble(), std::round((change["variant"].toDouble() - change["base"].toDouble()) * 100.0) / 100.0);
  // outside the change the two versions measure the same
  QCOMPARE(knees["base"].toArray()[20].toDouble(), knees["variant"].toArray()[20].toDouble());
  QVERIFY(knees["base_min"].toObject()["inches"].toDouble() > 0.0);

  // a version of another length: the notes say so and the common frames are compared
  answer = run(R"({"command":"compare","base":"a.dingle","variant":"long.bvh"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frames"].toInt(), 31);
  QVERIFY2(answer["notes"].toArray().first().toString().contains("different lengths"), qPrintable(QJsonDocument(answer).toJson()));
}

void ControlTest::compareRefusesBadRequests()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  m_api->setWorkFolder(dir.path());
  QVERIFY(run(R"({"command":"save_file","path":"ok.dingle"})")["ok"].toBool());
  {
    QFile broken(dir.filePath("broken.bvh"));
    QVERIFY(broken.open(QIODevice::WriteOnly));
    broken.write("HIERARCHY\nROOT hip\n{\n");
  }
  const struct { const char* request; const char* error; } cases[] = {
    {R"({"command":"compare"})", "Missing \"base\""},
    {R"({"command":"compare","base":3})", "Missing \"base\""},
    {R"({"command":"compare","base":"ok.txt"})", "\"base\" must be a .dingle, .bvh or .avm file"},
    {R"({"command":"compare","base":"../outside.dingle"})", "Files can only be opened and saved in the PinglyMotion folder"},
    {R"({"command":"compare","base":"missing.dingle"})", "No such file in the PinglyMotion folder"},
    {R"({"command":"compare","base":"broken.bvh"})", "broken.bvh: "},
    {R"({"command":"compare","base":"ok.dingle","variant":""})", "\"variant\" must be a file name"},
    {R"({"command":"compare","base":"ok.dingle","variant":"nope.bvh"})", "No such file"},
    {R"({"command":"compare","base":"ok.dingle","to":31})", "\"to\" must be a whole number from 1 to 30"},
    {R"({"command":"compare","base":"ok.dingle","joints":["knee"]})", "Unknown joint \"knee\""},
    {R"({"command":"compare","base":"ok.dingle","pairs":[["lShin"]]})", "\"pairs\" must be a list of joint pairs"},
  };
  for (const auto& c : cases)
  {
    const QJsonObject answer = run(c.request);
    QVERIFY2(!answer["ok"].toBool(), c.request);
    QVERIFY2(answer["error"].toString().contains(c.error), qPrintable(QString(c.request) + " -> " + answer["error"].toString()));
  }

  // with nothing open: a variant file still works, without one it says what to do
  EmptyHost empty(m_animation);
  ControlApi api(&empty);
  api.setWorkFolder(dir.path());
  QJsonObject answer = api.execute(QJsonObject{{"command", "compare"}, {"base", "ok.dingle"}, {"variant", "ok.dingle"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY(answer["same"].toBool());
  answer = api.execute(QJsonObject{{"command", "compare"}, {"base", "ok.dingle"}});
  QVERIFY(answer["error"].toString().startsWith("No animation is open"));
}

// the table in controlserver.cpp and docs/CONTROL.md: only commands that read run during a dialog
void ControlTest::onlyReadingCommandsRunWhileADialogIsOpen()
{
  const QStringList allowed = {"state", "joints", "keys", "describe_motion", "describe_body", "joint_positions", "compare", "motion_script",
                               "check_animation", "find_reference", "rlv_state", "lab_result", "lsl_check", "lsl_lint"};
  QStringList known;
  for (const QJsonValue& entry : ControlApi::commandList()) known << entry.toObject().value("name").toString();
  QVERIFY(known.size() >= 30);
  for (const QString& name : allowed) QVERIFY2(known.contains(name), qPrintable(name));
  for (const QString& name : known)
    QVERIFY2(ControlServer::allowedWhileDialogOpen(name) == allowed.contains(name), qPrintable(name));
  // unknown and missing names are refused too
  QVERIFY(!ControlServer::allowedWhileDialogOpen(QString()));
  QVERIFY(!ControlServer::allowedWhileDialogOpen("no_such_command"));
  QVERIFY(!ControlServer::allowedWhileDialogOpen("STATE"));

  // the 503 error names the same commands
  {
    const DialogGuard open;
    const QString error = bodyOf(post(R"({"command":"play"})"))["error"].toString();
    for (const QString& name : allowed) QVERIFY2(error.contains(name), qPrintable(name));
  }

  // docs/CONTROL.md lists the same allowed commands
  QFile doc(QStringLiteral(PINGLYMOTION_TOOLS "/../docs/CONTROL.md"));
  QVERIFY(doc.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(doc.readAll());
  const int section = text.indexOf("### While a dialog is open");
  QVERIFY(section > 0);
  const QString part = text.mid(section, text.indexOf("\n## ", section) - section);
  for (const QString& name : allowed) QVERIFY2(part.contains("`" + name + "`"), qPrintable(name));
  QVERIFY(part.contains("`503`"));
  QVERIFY(part.contains("Retry-After"));
}

// WP-02 task C2: set_hand makes the hand from words: a preset, then a bend per finger, a
// spread and a thumb word; a key on all 15 joints of each hand, the right hand the mirror
// of the left; the answer reads the hand back as describe_pose does (task C3)
void ControlTest::setHandShapesBothHands()
{
  QJsonObject answer = run(R"({"command":"set_hand","hand":"both","preset":"Tight Grip","bend":{"index":0},"frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frame"].toInt(), 2);
  const QJsonObject left = answer["hands"].toObject()["lHand"].toObject();
  const QJsonObject right = answer["hands"].toObject()["rHand"].toObject();
  QCOMPARE(left["applied"].toObject().size(), 15);
  QCOMPARE(left["nearest_preset"].toString(), QString("Pointing"));
  QCOMPARE(left["bend"].toObject()["index"].toInt(), 0);
  QCOMPARE(left["bend"].toObject()["middle"].toInt(), 100);
  QCOMPARE(left["contacts"].toArray(), (QJsonArray{"middle tip on the palm", "ring tip on the palm", "pinky tip on the palm"}));
  for (const QString& key : {QStringLiteral("bend"), QStringLiteral("contacts"), QStringLiteral("nearest_preset"), QStringLiteral("spread")})
    QCOMPARE(right[key], left[key]);
  // the right hand's joints are the left's mirrored: Y and Z turned round
  const QJsonArray l = left["applied"].toObject()["mHandMiddle2Left"].toArray();
  const QJsonArray r = right["applied"].toObject()["mHandMiddle2Right"].toArray();
  QCOMPARE(r[0].toDouble(), l[0].toDouble());
  QCOMPARE(r[2].toDouble(), -l[2].toDouble());
  // every finger joint of both hands got a key on frame 2
  QJsonObject keys = run(R"({"command":"get_pose","frame":2})");
  QVERIFY(keys["joints"].toObject().contains("mHandMiddle2Left"));
  QVERIFY(m_animation->getNode(0) != nullptr);

  // describe_pose reads the same hand numbers
  QJsonObject pose = run(R"({"command":"describe_pose","frame":2})");
  const QJsonObject described = pose["hands"].toObject()["lHand"].toObject();
  QCOMPARE(described["nearest_preset"].toString(), QString("Pointing"));
  QCOMPARE(described["bend"], left["bend"]);
  QVERIFY(described.contains("fingertips") && described.contains("palm"));

  // one hand, a spread and the thumb out: only the left hand changes
  answer = run(R"({"command":"set_hand","hand":"left","bend":0,"spread":15,"thumb":"out","frame":3})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["hands"].toObject().keys(), QStringList{"lHand"});
  QCOMPARE(answer["hands"].toObject()["lHand"].toObject()["spread"].toDouble(), 15.0);
  QCOMPARE(answer["hands"].toObject()["lHand"].toObject()["spread_word"].toString(), QString("spread"));
  pose = run(R"({"command":"describe_pose","frame":3})");
  QCOMPARE(pose["hands"].toObject()["rHand"].toObject()["nearest_preset"].toString(), QString("Pointing"));
}

// WP-02 task C2: a mistake is refused with a reason and changes nothing; frame 1 is protected
void ControlTest::setHandRefusesBadRequests()
{
  const QJsonObject before = run(R"({"command":"get_pose","frame":2,"all":true})");
  const char* bad[] = {
    R"({"command":"set_hand","frame":2,"bend":50})",
    R"({"command":"set_hand","hand":"middle","frame":2,"bend":50})",
    R"({"command":"set_hand","hand":"left","frame":2})",
    R"({"command":"set_hand","hand":"left","frame":2,"preset":"Jazz Hands"})",
    R"({"command":"set_hand","hand":"left","frame":2,"bend":101})",
    R"({"command":"set_hand","hand":"left","frame":2,"bend":"half"})",
    R"({"command":"set_hand","hand":"left","frame":2,"bend":{"toe":50}})",
    R"({"command":"set_hand","hand":"left","frame":2,"bend":{}})",
    R"({"command":"set_hand","hand":"left","frame":2,"spread":40})",
    R"({"command":"set_hand","hand":"left","frame":2,"spread":"wide"})",
    R"({"command":"set_hand","hand":"left","frame":2,"thumb":"sideways"})",
    R"({"command":"set_hand","hand":"left","frame":999,"bend":50})",
    R"({"command":"set_hand","hand":"left","frame":1,"bend":50})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY2(!answer["error"].toString().isEmpty(), request);
  }
  QCOMPARE(run(R"({"command":"get_pose","frame":2,"all":true})"), before);
}

// WP-27 part 1: set_face puts ready-made expressions on the face joints, one per part of the
// face, with a strength; a key on every joint of the parts it sets; the answer reads the face back
void ControlTest::setFaceMakesKeys()
{
  QJsonObject answer = run(R"({"command":"set_face","expression":["smile","look_left"],"strength":60,"frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["frame"].toInt(), 2);
  QCOMPARE(answer["expressions"].toArray(), (QJsonArray{"smile", "look_left"}));
  QCOMPARE(answer["strength"].toInt(), 60);
  // 14 mouth joints and 4 eye joints
  QCOMPARE(answer["joints_keyed"].toInt(), 18);
  QVERIFY(!answer.contains("missing_joints"));
  const QJsonObject face = answer["face"].toObject();
  QCOMPARE(face["mouth"].toObject()["expression"].toString(), QString("smile"));
  QCOMPARE(face["mouth"].toObject()["strength"].toInt(), 60);
  QVERIFY(face["mouth"].toObject()["set_now"].toBool());
  QCOMPARE(face["look"].toObject()["expression"].toString(), QString("look_left"));
  QCOMPARE(face["eyes"].toObject()["expression"].toString(), QString("neutral"));
  QVERIFY(!face["eyes"].toObject()["set_now"].toBool());
  // the right lip corner is the left one mirrored: Y and Z turned round
  const QJsonArray l = answer["applied"].toObject()["mFaceLipCornerLeft"].toArray();
  const QJsonArray r = answer["applied"].toObject()["mFaceLipCornerRight"].toArray();
  QVERIFY(l[2].toDouble() > 5.0);
  QCOMPARE(r[2].toDouble(), -l[2].toDouble());
  QCOMPARE(r[1].toDouble(), -l[1].toDouble());
  // keys on frame 2
  QJsonObject keys = run(R"({"command":"keys","joint":"mFaceLipCornerLeft"})");
  QVERIFY2(QJsonDocument(keys).toJson().contains("2"), qPrintable(QJsonDocument(keys).toJson()));
  QJsonObject pose = run(R"({"command":"get_pose","frame":2})");
  QVERIFY(pose["joints"].toObject().contains("mFaceLipCornerLeft"));
  QVERIFY(pose["joints"].toObject().contains("mEyeLeft"));

  // closing the eyes on the same frame keeps the smile; a mood sets mouth, eyes and brows
  answer = run(R"({"command":"set_face","expression":"Eyes closed","frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["face"].toObject()["mouth"].toObject()["expression"].toString(), QString("smile"));
  QCOMPARE(answer["face"].toObject()["eyes"].toObject()["expression"].toString(), QString("eyes_closed"));
  QCOMPARE(answer["face"].toObject()["eyes"].toObject()["strength"].toInt(), 100);
  answer = run(R"({"command":"set_face","expression":"surprised","frame":3})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["joints_keyed"].toInt(), 14 + 4 + 9);
  QCOMPARE(answer["face"].toObject()["brows"].toObject()["expression"].toString(), QString("brows_raised"));

  // reset: the whole face neutral again
  answer = run(R"({"command":"set_face","reset":true,"frame":2})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["joints_keyed"].toInt(), 14 + 4 + 9 + 4);
  for (const QString& part : {QStringLiteral("mouth"), QStringLiteral("eyes"), QStringLiteral("brows"), QStringLiteral("look")})
    QCOMPARE(answer["face"].toObject()[part].toObject()["expression"].toString(), QString("neutral"));
}

// WP-27 part 1: a mistake is refused with a reason and changes nothing; frame 1 is protected
void ControlTest::setFaceRefusesBadRequests()
{
  const QJsonObject before = run(R"({"command":"get_pose","frame":2,"all":true})");
  const char* bad[] = {
    R"({"command":"set_face","frame":2})",
    R"({"command":"set_face","expression":"jazz face","frame":2})",
    R"({"command":"set_face","expression":["smile","frown"],"frame":2})",
    R"({"command":"set_face","expression":["happy","eyes_closed"],"frame":2})",
    R"({"command":"set_face","expression":[],"frame":2})",
    R"({"command":"set_face","expression":["smile",3],"frame":2})",
    R"({"command":"set_face","expression":7,"frame":2})",
    R"({"command":"set_face","expression":"smile","strength":101,"frame":2})",
    R"({"command":"set_face","expression":"smile","strength":-1,"frame":2})",
    R"({"command":"set_face","expression":"smile","strength":"half","frame":2})",
    R"({"command":"set_face","expression":"smile","reset":true,"frame":2})",
    R"({"command":"set_face","reset":false,"frame":2})",
    R"({"command":"set_face","expression":"smile","frame":999})",
    R"({"command":"set_face","expression":"smile","frame":1})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY2(!answer["error"].toString().isEmpty(), request);
  }
  QVERIFY(run(R"({"command":"set_face","expression":"jazz face","frame":2})")["error"].toString().contains("look_left"));
  QCOMPARE(run(R"({"command":"get_pose","frame":2,"all":true})"), before);
}

// WP-27 part 3: one blink, blinks every few seconds, and the eyes kept on the camera
void ControlTest::setFaceBlinksAndLooks()
{
  QVERIFY(run(R"({"command":"set_frame_count","frames":300})")["ok"].toBool());
  m_animation->setFPS(30);
  QJsonObject answer = run(R"({"command":"set_face","blink":true,"frame":10})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["blinks"].toArray(), QJsonArray{10});
  QCOMPARE(answer["frames"].toArray(), (QJsonArray{10, 17}));
  QCOMPARE(answer["blink_frames"].toInt(), 8);
  QJsonObject closed = run(R"({"command":"set_face","expression":"eyes_open","frame":2})");
  QVERIFY(closed["ok"].toBool());
  // frame 12 (the third of the blink) has the lids closed
  answer = run(R"({"command":"describe_pose","frame":12})");
  QCOMPARE(answer["face"].toObject()["eyes"].toObject()["expression"].toString(), QString("eyes_closed"));

  answer = run(R"({"command":"set_face","blink":"repeat","from":30,"to":300,"every":3})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray blinks = answer["blinks"].toArray();
  QVERIFY(blinks.size() >= 2);
  QCOMPARE(answer["every"].toDouble(), 3.0);
  for (const QJsonValue& b : blinks) QVERIFY(b.toInt() >= 30 && b.toInt() + 7 <= 300);
  QJsonObject pose = run(qPrintable(QString(R"({"command":"describe_pose","frame":%1})").arg(blinks[0].toInt() + 2)));
  QCOMPARE(pose["face"].toObject()["eyes"].toObject()["expression"].toString(), QString("eyes_closed"));

  answer = run(R"({"command":"set_face","look_at":"camera"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // frame 1 is protected, so from frame 2; a key every 8 frames and on the last
  QCOMPARE(answer["frames"].toArray(), (QJsonArray{2, 300}));
  QCOMPARE(answer["frames_keyed"].toInt(), 39);
  QVERIFY(!answer.contains("out_of_reach"));
  // the head does not turn, so the eyes look almost straight ahead, each turned in a little
  // towards the point (the left eye is on the figure's left, so it turns right: a negative Y)
  const QJsonObject eyesNow = run(R"({"command":"get_pose","frame":50,"all":true})")["joints"].toObject();
  const double leftY = eyesNow["mEyeLeft"].toArray()[1].toDouble();
  QVERIFY2(leftY < 0.0 && leftY > -4.0, qPrintable(QString::number(leftY)));
  QCOMPARE(eyesNow["mEyeRight"].toArray()[1].toDouble(), -leftY);
  // a point far to the figure's left: the eyes stop at their limit and say so
  answer = run(R"({"command":"set_face","look_at":[2000,60,10],"from":100,"to":120})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["out_of_reach"].toInt(), 4);
  answer = run(R"({"command":"get_pose","frame":110,"all":true})");
  QVERIFY(answer["joints"].toObject()["mEyeLeft"].toArray()[1].toDouble() > 29.0);
}

void ControlTest::setFaceOverTimeRefusesBadRequests()
{
  QVERIFY(run(R"({"command":"set_frame_count","frames":40})")["ok"].toBool());
  m_animation->setFPS(30);
  const QJsonObject before = run(R"({"command":"get_pose","frame":5,"all":true})");
  const char* bad[] = {
    R"({"command":"set_face","blink":true,"frame":1})",
    R"({"command":"set_face","blink":true,"frame":36})",
    R"({"command":"set_face","blink":false,"frame":5})",
    R"({"command":"set_face","blink":"twice","frame":5})",
    R"({"command":"set_face","blink":true,"from":2,"to":30})",
    R"({"command":"set_face","blink":"repeat","frame":5})",
    R"({"command":"set_face","blink":"repeat","every":0.5})",
    R"({"command":"set_face","blink":"repeat","every":"often"})",
    R"({"command":"set_face","blink":"repeat","from":10,"to":14})",
    R"({"command":"set_face","blink":"repeat","from":1})",
    R"({"command":"set_face","blink":"repeat","from":20,"to":10})",
    R"({"command":"set_face","blink":"repeat","to":41})",
    R"({"command":"set_face","blink":true,"expression":"smile","frame":5})",
    R"({"command":"set_face","blink":true,"look_at":"camera"})",
    R"({"command":"set_face","look_at":"moon"})",
    R"({"command":"set_face","look_at":[1,2]})",
    R"({"command":"set_face","look_at":[1,2,"x"]})",
    R"({"command":"set_face","look_at":[1,2,1e9]})",
    R"({"command":"set_face","look_at":"camera","frame":5})",
    R"({"command":"set_face","look_at":"camera","strength":50})",
  };
  for (const char* request : bad)
  {
    const QJsonObject answer = run(request);
    QVERIFY2(!answer["ok"].toBool(), request);
    QVERIFY2(!answer["error"].toString().isEmpty(), request);
  }
  QCOMPARE(run(R"({"command":"get_pose","frame":5,"all":true})"), before);
}

// WP-27 part 3: describe_pose names what each part of the face shows, and the mood
void ControlTest::describePoseReadsTheFace()
{
  // a neutral face says so in a word
  QJsonObject answer = run(R"({"command":"describe_pose","frame":2})");
  QCOMPARE(answer["face"].toObject()["summary"].toString(), QString("neutral face"));
  // nothing about the face in describe_motion while it stays neutral
  QVERIFY(!run(R"({"command":"describe_motion"})").contains("face"));
  QVERIFY(run(R"({"command":"set_face","expression":"happy","strength":50,"frame":4})")["ok"].toBool());
  answer = run(R"({"command":"describe_pose","frame":4})");
  QVERIFY2(answer.contains("face"), qPrintable(QJsonDocument(answer).toJson()));
  const QJsonObject face = answer["face"].toObject();
  QCOMPARE(face["mood"].toObject()["expression"].toString(), QString("happy"));
  QCOMPARE(face["mood"].toObject()["strength"].toInt(), 50);
  QCOMPARE(face["mouth"].toObject()["expression"].toString(), QString("smile"));
  QCOMPARE(face["look"].toObject()["expression"].toString(), QString("neutral"));
  QCOMPARE(face["summary"].toString(), QString("happy face 50 percent"));
  // describe_motion lists where the face changes
  answer = run(R"({"command":"describe_motion"})");
  QVERIFY2(answer.contains("face"), qPrintable(QJsonDocument(answer).toJson()));
  const QJsonArray changes = answer["face"].toArray();
  QVERIFY(!changes.isEmpty());
  bool happy = false;
  for (const QJsonValue& c : changes)
    if (c.toObject()["summary"].toString().contains("happy")) happy = true;
  QVERIFY(happy);
}

QTEST_MAIN(ControlTest)
#include "tst_control.moc"

