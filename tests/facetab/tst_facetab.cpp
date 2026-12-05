/*
 * PinglyMotion - test of the Face tab (WP-27 parts 2 and 3)
 *
 * Exact answers only (src/facetab.*, src/facepose.*, docs/mockup/index.html):
 *
 *  - every text of the panel, and that the mockup says the same; the mockup's
 *    28 expressions are the program's, in its order and groups;
 *  - greyed controls with their reasons: no animation, playing, the locked
 *    first frame (the loop buttons stay), too close to the end for a blink,
 *    a loop too short for blinks, nothing to reset;
 *  - the tiles: one Tab stop, the arrow keys move (also from one group to
 *    the next), Enter and Space pick, a click picks; the joints asked for;
 *  - Strength changes the expression picked last while its part shows it,
 *    and not after the face was changed some other way;
 *  - what the face shows, one line per part, and the ticked tiles;
 *  - Reset face and the three buttons for the face over time;
 *  - the changes made through Animation::setRotation (the window's path) on a
 *    real animation, saved as .dingle and opened again;
 *  - the panel in both themes at 100, 150 and 200 percent text, and at every
 *    width the Joints panel can have, with nothing clipped.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include <QtTest>
#include <QApplication>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QSlider>
#include <QTemporaryDir>
#include <QVBoxLayout>

#include <memory>

#include "animation.h"
#include "bvh.h"
#include "bvhnode.h"
#include "facepose.h"
#include "facetab.h"
#include "handpose.h"
#include "handstab.h"
#include "jointinfo.h"
#include "constants.h"
#include "theme.h"
#include "uirender.h"

using FacePose::Part;

namespace
{
  QString readFile(const QString& path)
  {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(file.readAll());
  }

  QString mockup() { return readFile(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/docs/mockup/index.html")); }

  void key(QWidget* widget, int k)
  {
    QTest::keyClick(widget, static_cast<Qt::Key>(k));
  }

  int index(const char* key) { return FacePose::indexOf(QLatin1String(key)); }

  QHash<QString, QVector3D> faceOf(const FacePose::Writes& writes, QHash<QString, QVector3D> face = {})
  {
    for (const FacePose::Write& w : writes) face[w.joint] = w.angles;
    return face;
  }

  // the window's part, without the window: apply the writes to the state's face as the window
  // applies them to the animation, and give the panel the new state
  struct Harness
  {
    FacePanel* panel;
    FacePanel::State state;
    FacePose::Writes lastWrites;
    QString lastMessage;
    QList<FacePanel::OverTime> overTime;
    int changes = 0;

    explicit Harness(FacePanel* p) : panel(p)
    {
      state.open = true;
      state.frames = 120;
      state.first = 1;
      state.last = 119;
      state.frame = 10;
      QObject::connect(panel, &FacePanel::changeRequested, panel, [this](const FacePose::Writes& writes, const QString& message) {
        lastWrites = writes;
        lastMessage = message;
        ++changes;
        state.face = faceOf(writes, state.face);
        panel->setState(state);
      });
      QObject::connect(panel, &FacePanel::overTimeRequested, panel, [this](FacePanel::OverTime what) { overTime << what; });
      panel->setState(state);
    }

    ~Harness()
    {
      QObject::disconnect(panel, nullptr, panel, nullptr);
    }

    void set(const FacePanel::State& s)
    {
      state = s;
      panel->setState(state);
    }
  };
}

class FaceTabTest : public QObject
{
  Q_OBJECT

  private slots:
    void textsAreTheMockups();
    void mockupHasTheProgramsExpressions();
    void namesAndGroups();
    void noAnimationGreysEverythingWithAReason();
    void playingGreysWithItsReason();
    void lockedFirstFrameKeepsTheLoopButtons();
    void blinkButtonsSayWhenTheyCannot();
    void pickWithTheKeyboard();
    void arrowsMoveAcrossTheGroups();
    void clickPicks();
    void neutralTilesPutAPartBack();
    void strengthChangesThePickedExpression();
    void strengthLeavesAFaceChangedElsewhere();
    void nowLinesAndTickedTiles();
    void resetFace();
    void overTimeButtons();
    void tabOrder();
    void applySaveAndOpenAgain();
    void bothThemesAndTextSizes();
    void everyWidthOfTheJointsPanel();
};

void FaceTabTest::textsAreTheMockups()
{
  const QString page = mockup();
  QVERIFY(!page.isEmpty());
  for (const char* text : {FaceSpec::title, FaceSpec::bothSides, FaceSpec::moodName, FaceSpec::hint, FaceSpec::openFirst, FaceSpec::openWhy,
                           FaceSpec::tilesHeading, FaceSpec::tileTip, FaceSpec::tileKey, FaceSpec::strengthHeading, FaceSpec::strengthName,
                           FaceSpec::strengthTip, FaceSpec::scaleNeutral, FaceSpec::scaleFull, FaceSpec::timeHeading, FaceSpec::blinkHere,
                           FaceSpec::blinkHereTip, FaceSpec::blinkHereWhy, FaceSpec::blinkRepeat, FaceSpec::lookCamera, FaceSpec::lookCameraTip,
                           FaceSpec::resetFace, FaceSpec::resetTip, FaceSpec::resetWhy, FaceSpec::own})
    QVERIFY2(page.contains(QLatin1String(text)), text);
  for (const char* text : FaceSpec::partNames) QVERIFY2(page.contains(QStringLiteral("\"%1\"").arg(QLatin1String(text))), text);
  for (const char* text : FaceSpec::neutralWords) QVERIFY2(page.contains(QStringLiteral("\"%1\"").arg(QLatin1String(text))), text);
  // the texts with numbers: the words around them
  QVERIFY(page.contains(QStringLiteral(" percent`")));
  QVERIFY(page.contains(QStringLiteral(": the loop.")));
  QVERIFY(page.contains(QStringLiteral("Blinks about every 4 seconds in the loop, a little irregular so the face looks alive.")));
  QVERIFY(page.contains(QStringLiteral("Face back to neutral.")));
  QVERIFY(page.contains(QStringLiteral("The eyes look at the camera from frame ")));
  QVERIFY(page.contains(QStringLiteral(" blinks from frame ")));
  QVERIFY(page.contains(QStringLiteral("Blink at frames ")));
}

void FaceTabTest::mockupHasTheProgramsExpressions()
{
  const QString page = mockup();
  const QRegularExpressionMatch block = QRegularExpression(QStringLiteral("const FACE_EXPR = \\[(.*?)\\];"),
                                                           QRegularExpression::DotMatchesEverythingOption).match(page);
  QVERIFY(block.hasMatch());
  QStringList keys, names, groups;
  QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("\\[\"(\\w+)\", \"([^\"]+)\", \"(\\w+)\"\\]")).globalMatch(block.captured(1));
  while (it.hasNext())
  {
    const QRegularExpressionMatch m = it.next();
    keys << m.captured(1);
    names << m.captured(2);
    groups << m.captured(3);
  }
  QCOMPARE(keys, FacePose::keys());
  QCOMPARE(keys.size(), FaceSpec::expressionCount);
  const QStringList groupKeys = {"mouth", "eyes", "brows", "look", "mood"};
  for (int i = 0; i < keys.size(); ++i)
  {
    QCOMPARE(names[i], FacePose::expressions().at(i).name);
    QCOMPARE(names[i], QString::fromLatin1(FaceSpec::expressionNames[i]));
    QCOMPARE(groups[i], groupKeys[FaceSpec::groupOf(i)]);
  }
}

void FaceTabTest::namesAndGroups()
{
  QCOMPARE(FaceSpec::expressionName(index("big_smile")), QStringLiteral("Big smile"));
  QCOMPARE(FaceSpec::groupOf(index("smile")), 0);
  QCOMPARE(FaceSpec::groupOf(index("wink_left")), 1);
  QCOMPARE(FaceSpec::groupOf(index("sad_brows")), 2);
  QCOMPARE(FaceSpec::groupOf(index("look_up")), 3);
  QCOMPARE(FaceSpec::groupOf(index("surprised")), 4);
  QCOMPARE(FaceSpec::groupName(4), QStringLiteral("Whole face"));
  QVERIFY(FaceSpec::isNeutral(index("eyes_open")));
  QVERIFY(FaceSpec::isNeutral(index("neutral")));
  QVERIFY(!FaceSpec::isNeutral(index("frown")));
}

void FaceTabTest::noAnimationGreysEverythingWithAReason()
{
  FacePanel panel;
  panel.setState(FacePanel::State());
  const QString why = QStringLiteral("Open an animation first.");
  QVERIFY(!panel.openLine()->parentWidget()->isHidden());
  QCOMPARE(panel.openLine()->text(), QStringLiteral("Open an animation first. Then shape the face here."));
  QVERIFY(panel.nowLine()->isHidden());
  QVERIFY(panel.hintLine()->parentWidget()->isHidden());
  QVERIFY(panel.rangeLine()->isHidden());
  QCOMPARE(panel.caption()->text(), QStringLiteral("Both sides of the face change together."));
  for (QWidget* w : QList<QWidget*>{panel.tiles(), panel.strengthSlider(), panel.blinkHereButton(), panel.blinkRepeatButton(),
                                    panel.lookButton(), panel.resetButton()})
  {
    QVERIFY2(!w->isEnabled(), qPrintable(w->objectName()));
    QCOMPARE(w->statusTip(), why);
    QCOMPARE(w->toolTip(), why);
  }
  QCOMPARE(panel.strengthValue()->text(), QStringLiteral("–"));
  QVERIFY(panel.tiles()->checked().isEmpty());
}

void FaceTabTest::playingGreysWithItsReason()
{
  FacePanel panel;
  FacePanel::State s;
  s.open = true;
  s.frames = 100;
  s.last = 99;
  s.blocked = QStringLiteral("Stop playing first.");
  s.face = faceOf(FacePose::writes(FacePose::expressions().at(index("smile")), 100));
  panel.setState(s);
  for (QWidget* w : QList<QWidget*>{panel.tiles(), panel.strengthSlider(), panel.blinkHereButton(), panel.blinkRepeatButton(),
                                    panel.lookButton(), panel.resetButton()})
  {
    QVERIFY2(!w->isEnabled(), qPrintable(w->objectName()));
    QCOMPARE(w->statusTip(), s.blocked);
  }
  // what the face shows still shows
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: Smile\nEyes: open\nBrows: neutral\nLook: ahead"));
  QCOMPARE(panel.tiles()->checked(), QList<int>{index("smile")});
}

void FaceTabTest::lockedFirstFrameKeepsTheLoopButtons()
{
  FacePanel panel;
  FacePanel::State s;
  s.open = true;
  s.frame = 0;
  s.frames = 200;
  s.first = 1;
  s.last = 199;
  s.frameBlocked = QStringLiteral("The first frame is locked. Turn off Lock the first frame to set a key.");
  s.face = faceOf(FacePose::writes(FacePose::expressions().at(index("smile")), 100));
  panel.setState(s);
  for (QWidget* w : QList<QWidget*>{panel.tiles(), panel.strengthSlider(), panel.blinkHereButton(), panel.resetButton()})
  {
    QVERIFY2(!w->isEnabled(), qPrintable(w->objectName()));
    QCOMPARE(w->statusTip(), s.frameBlocked);
  }
  QVERIFY(panel.blinkRepeatButton()->isEnabled());
  QVERIFY(panel.lookButton()->isEnabled());
  QCOMPARE(panel.rangeLine()->text(), QStringLiteral("Frames 2 to 200: the loop."));
}

void FaceTabTest::blinkButtonsSayWhenTheyCannot()
{
  FacePanel panel;
  FacePanel::State s;
  s.open = true;
  s.fps = 30;
  s.frames = 40;
  s.first = 1;
  s.last = 39;
  // a blink takes 7 frames at 30 per second: from frame 32 (0-based) it ends on the last frame
  s.frame = 32;
  panel.setState(s);
  QVERIFY(panel.blinkHereButton()->isEnabled());
  QCOMPARE(panel.blinkHereButton()->toolTip(), QStringLiteral("One blink that starts at this frame: closed, then open again."));
  s.frame = 33;
  panel.setState(s);
  QVERIFY(!panel.blinkHereButton()->isEnabled());
  QCOMPARE(panel.blinkHereButton()->statusTip(), QStringLiteral("Too close to the end for a blink."));
  // the loop has room for at least one blink
  QVERIFY(panel.blinkRepeatButton()->isEnabled());
  QCOMPARE(panel.blinkRepeatButton()->toolTip(), QStringLiteral("Blinks about every 4 seconds in the loop, a little irregular so the face looks alive."));
  // a loop of six frames does not
  s.first = 20;
  s.last = 25;
  panel.setState(s);
  QVERIFY(!panel.blinkRepeatButton()->isEnabled());
  QCOMPARE(panel.blinkRepeatButton()->statusTip(), QStringLiteral("The loop is too short for blinks spread over time."));
  QVERIFY(panel.lookButton()->isEnabled());
  QCOMPARE(panel.lookButton()->toolTip(), QStringLiteral("The eyes stay on a point straight ahead in the loop, also when the head turns."));
}

void FaceTabTest::pickWithTheKeyboard()
{
  FacePanel panel;
  panel.resize(320, 1000);
  panel.show();
  QVERIFY(QTest::qWaitForWindowExposed(&panel));
  Harness h(&panel);
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: neutral\nEyes: open\nBrows: neutral\nLook: ahead"));
  QCOMPARE(panel.tiles()->toolTip(), QStringLiteral("Changes that part of the face on this frame. A key is set at once. (Enter or Space)\nArrow keys move. Enter or Space picks."));
  QVERIFY(!panel.hintLine()->parentWidget()->isHidden());
  QCOMPARE(panel.hintLine()->text(), QStringLiteral("Pick an expression for each part of the face. Parts add up: a smile and closed eyes can stand on the same frame."));
  panel.tiles()->setFocus();
  QCOMPARE(panel.tiles()->current(), 0);
  // the arrows move, they do not pick
  key(panel.tiles(), Qt::Key_Right);
  QCOMPARE(panel.tiles()->current(), 1);
  QCOMPARE(h.changes, 0);
  // Enter picks Big smile at the slider's strength (100)
  key(panel.tiles(), Qt::Key_Return);
  QCOMPARE(h.changes, 1);
  QCOMPARE(h.lastWrites, FacePose::writes(FacePose::expressions().at(index("big_smile")), 100));
  QCOMPARE(h.lastMessage, QStringLiteral("Big smile, 100 percent."));
  QCOMPARE(panel.lastPick(), index("big_smile"));
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: Big smile\nEyes: open\nBrows: neutral\nLook: ahead"));
  QCOMPARE(panel.tiles()->checked(), QList<int>{index("big_smile")});
  // Space picks too, and the parts add up: closed eyes keep the big smile
  panel.tiles()->setCurrent(index("eyes_closed"));
  panel.strengthSlider()->setValue(80);   // Big smile still shows, so it goes to 80 percent
  QCOMPARE(h.lastMessage, QStringLiteral("Big smile, 80 percent."));
  key(panel.tiles(), Qt::Key_Space);
  QCOMPARE(h.lastMessage, QStringLiteral("Eyes closed, 80 percent."));
  QCOMPARE(h.lastWrites, FacePose::writes(FacePose::expressions().at(index("eyes_closed")), 80));
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: Big smile, 80 percent\nEyes: Eyes closed, 80 percent\nBrows: neutral\nLook: ahead"));
  QCOMPARE(panel.tiles()->checked(), (QList<int>{index("big_smile"), index("eyes_closed")}));
  // Home and End
  key(panel.tiles(), Qt::Key_End);
  QCOMPARE(panel.tiles()->current(), FaceSpec::expressionCount - 1);
  key(panel.tiles(), Qt::Key_Home);
  QCOMPARE(panel.tiles()->current(), 0);
}

void FaceTabTest::arrowsMoveAcrossTheGroups()
{
  FacePanel panel;
  panel.resize(320, 1000);
  panel.show();
  QVERIFY(QTest::qWaitForWindowExposed(&panel));
  Harness h(&panel);
  FaceExpressionTiles* t = panel.tiles();
  QCOMPARE(t->columns(), 3);
  t->setFocus();
  // Mouth: 7 tiles in rows of 3; Down from Smile goes to Open mouth, then Neutral mouth
  key(t, Qt::Key_Down);
  QCOMPARE(t->current(), index("open_mouth"));
  key(t, Qt::Key_Down);
  QCOMPARE(t->current(), index("neutral_mouth"));
  // from the last row of Mouth into the first of Eyes, the same column
  key(t, Qt::Key_Down);
  QCOMPARE(t->current(), index("eyes_closed"));
  key(t, Qt::Key_Up);
  QCOMPARE(t->current(), index("neutral_mouth"));
  // Right runs on into the next group
  key(t, Qt::Key_Right);
  QCOMPARE(t->current(), index("eyes_closed"));
  // the group names stand above their tiles, in order
  for (int g = 0; g < 5; ++g)
  {
    const QRect name = t->groupRect(g);
    for (int i = 0; i < t->count(); ++i)
      if (FaceSpec::groupOf(i) == g) QVERIFY(t->tileRect(i).top() > name.bottom());
      else if (FaceSpec::groupOf(i) > g) QVERIFY(t->tileRect(i).top() > name.bottom());
  }
  QCOMPARE(h.changes, 0);
}

void FaceTabTest::clickPicks()
{
  FacePanel panel;
  panel.resize(320, 1000);
  panel.show();
  QVERIFY(QTest::qWaitForWindowExposed(&panel));
  Harness h(&panel);
  const int happy = index("happy");
  QTest::mouseClick(panel.tiles(), Qt::LeftButton, Qt::NoModifier, panel.tiles()->tileRect(happy).center());
  QCOMPARE(h.changes, 1);
  QCOMPARE(panel.tiles()->current(), happy);
  QCOMPARE(h.lastMessage, QStringLiteral("Happy, 100 percent."));
  // a mood sets mouth, eyes and brows: 14 + 4 + 9 joints
  QCOMPARE(h.lastWrites.size(), 27);
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Whole face: Happy\nLook: ahead"));
  QCOMPARE(panel.tiles()->checked(), QList<int>{happy});
  // with a look as well
  QTest::mouseClick(panel.tiles(), Qt::LeftButton, Qt::NoModifier, panel.tiles()->tileRect(index("look_left")).center());
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Whole face: Happy\nLook: Look left"));
  QCOMPARE(panel.tiles()->checked(), (QList<int>{happy, index("look_left")}));
}

void FaceTabTest::neutralTilesPutAPartBack()
{
  FacePanel panel;
  Harness h(&panel);
  panel.tiles()->setCurrent(index("frown"));
  emit panel.tiles()->picked(index("frown"));
  QCOMPARE(panel.lastPick(), index("frown"));
  emit panel.tiles()->picked(index("neutral_mouth"));
  QCOMPARE(h.lastMessage, QStringLiteral("Neutral mouth."));
  QCOMPARE(h.lastWrites, FacePose::resetWrites({Part::Mouth}));
  // a neutral tile is not "picked last": Strength has nothing to change then
  QCOMPARE(panel.lastPick(), -1);
  const int before = h.changes;
  panel.strengthSlider()->setValue(30);
  QCOMPARE(h.changes, before);
  QCOMPARE(panel.strengthValue()->text(), QStringLiteral("30%"));
  QCOMPARE(panel.strengthSlider()->accessibleDescription(), QStringLiteral("30 percent"));
  // and never ticked
  QVERIFY(panel.tiles()->checked().isEmpty());
}

void FaceTabTest::strengthChangesThePickedExpression()
{
  FacePanel panel;
  Harness h(&panel);
  QCOMPARE(panel.strength(), 100);
  QCOMPARE(panel.strengthSlider()->toolTip(), QStringLiteral("Moving it changes the expression you picked last on this frame. (Arrow keys)"));
  QCOMPARE(panel.strengthSlider()->accessibleName(), QStringLiteral("Strength: from neutral to the full expression"));
  emit panel.tiles()->picked(index("smile"));
  for (int s : {60, 25, 0, 45})
  {
    panel.strengthSlider()->setValue(s);
    QCOMPARE(h.lastWrites, FacePose::writes(FacePose::expressions().at(index("smile")), s));
    QCOMPARE(h.lastMessage, QStringLiteral("Smile, %1 percent.").arg(s));
  }
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: Smile, 45 percent\nEyes: open\nBrows: neutral\nLook: ahead"));
  // the keyboard moves it too
  panel.strengthSlider()->setFocus();
  key(panel.strengthSlider(), Qt::Key_PageUp);
  QCOMPARE(panel.strength(), 55);
  QCOMPARE(h.lastMessage, QStringLiteral("Smile, 55 percent."));
}

void FaceTabTest::strengthLeavesAFaceChangedElsewhere()
{
  FacePanel panel;
  Harness h(&panel);
  emit panel.tiles()->picked(index("smile"));
  // the mouth was changed some other way (a joint turned, another frame)
  FacePanel::State s = h.state;
  s.face = faceOf(FacePose::writes(FacePose::expressions().at(index("pout")), 100));
  h.set(s);
  const int before = h.changes;
  panel.strengthSlider()->setValue(50);
  QCOMPARE(h.changes, before);
  QCOMPARE(panel.lastPick(), -1);
}

void FaceTabTest::nowLinesAndTickedTiles()
{
  using FaceSpec::nowLines;
  QCOMPARE(nowLines({}), (QStringList{"Mouth: neutral", "Eyes: open", "Brows: neutral", "Look: ahead"}));
  auto writes = [](const char* key, int s) { return FacePose::writes(FacePose::expressions().at(index(key)), s); };
  QCOMPARE(nowLines(faceOf(writes("frown", 40))), (QStringList{"Mouth: Frown, 40 percent", "Eyes: open", "Brows: neutral", "Look: ahead"}));
  QCOMPARE(nowLines(faceOf(writes("surprised", 70), faceOf(writes("look_down", 100)))), (QStringList{"Whole face: Surprised, 70 percent", "Look: Look down"}));
  // a mouth that matches nothing is the user's own
  QHash<QString, QVector3D> own;
  own["mFaceJaw"] = QVector3D(3, 7, 0);
  QCOMPARE(nowLines(own), (QStringList{"Mouth: your own", "Eyes: open", "Brows: neutral", "Look: ahead"}));
  FacePanel panel;
  FacePanel::State s;
  s.open = true;
  s.frames = 100;
  s.last = 99;
  s.face = faceOf(writes("wink_left", 100), faceOf(writes("angry_brows", 100), own));
  panel.setState(s);
  QCOMPARE(panel.tiles()->checked(), (QList<int>{index("wink_left"), index("angry_brows")}));
}

void FaceTabTest::resetFace()
{
  FacePanel panel;
  Harness h(&panel);
  QCOMPARE(panel.resetButton()->text(), QStringLiteral("Reset face"));
  QVERIFY(!panel.resetButton()->isEnabled());
  QCOMPARE(panel.resetButton()->statusTip(), QStringLiteral("The face is not changed on this frame."));
  emit panel.tiles()->picked(index("sad"));
  QVERIFY(panel.resetButton()->isEnabled());
  QCOMPARE(panel.resetButton()->toolTip(), QStringLiteral("Every face joint of this frame back to neutral. Undo brings it back."));
  panel.resetButton()->click();
  QCOMPARE(h.lastWrites, FacePose::resetWrites(FacePose::allParts()));
  QCOMPARE(h.lastMessage, QStringLiteral("Face back to neutral."));
  QCOMPARE(panel.lastPick(), -1);
  QVERIFY(!panel.resetButton()->isEnabled());
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: neutral\nEyes: open\nBrows: neutral\nLook: ahead"));
}

void FaceTabTest::overTimeButtons()
{
  FacePanel panel;
  Harness h(&panel);
  QCOMPARE(panel.rangeLine()->text(), QStringLiteral("Frames 2 to 120: the loop."));
  QCOMPARE(panel.blinkHereButton()->text(), QStringLiteral("Blink here"));
  QCOMPARE(panel.blinkRepeatButton()->text(), QStringLiteral("Blink every few seconds"));
  QCOMPARE(panel.lookButton()->text(), QStringLiteral("Look at the camera"));
  panel.blinkHereButton()->click();
  panel.blinkRepeatButton()->click();
  panel.lookButton()->click();
  QCOMPARE(h.overTime, (QList<FacePanel::OverTime>{FacePanel::OverTime::BlinkHere, FacePanel::OverTime::BlinkRepeat, FacePanel::OverTime::LookAtCamera}));
  QCOMPARE(h.changes, 0);
  // the messages the window shows after them
  QCOMPARE(FaceSpec::tr2(FaceSpec::blinkDone).arg(11).arg(18), QStringLiteral("Blink at frames 11 to 18."));
  QCOMPARE(FaceSpec::tr2(FaceSpec::blinksDone).arg(5).arg(2).arg(120), QStringLiteral("5 blinks from frame 2 to 120."));
  QCOMPARE(FaceSpec::tr2(FaceSpec::lookDone).arg(2).arg(120), QStringLiteral("The eyes look at the camera from frame 2 to 120."));
}

void FaceTabTest::tabOrder()
{
  QWidget window;
  QVBoxLayout* layout = new QVBoxLayout(&window);
  FacePanel* panel = new FacePanel(&window);
  layout->addWidget(panel);
  Harness h(panel);
  emit panel->tiles()->picked(index("smile"));   // so Reset face is on
  window.resize(320, 1000);
  window.show();
  QVERIFY(QTest::qWaitForWindowExposed(&window));
  panel->tiles()->setFocus();
  QList<QWidget*> visited;
  QWidget* w = panel->tiles();
  for (int i = 0; i < 6; ++i)
  {
    visited << w;
    w = w->nextInFocusChain();
    while (w && (w->focusPolicy() & Qt::TabFocus) == 0) w = w->nextInFocusChain();
  }
  QCOMPARE(visited, (QList<QWidget*>{panel->tiles(), panel->strengthSlider(), panel->blinkHereButton(), panel->blinkRepeatButton(),
                                     panel->lookButton(), panel->resetButton()}));
  // every control has a name for a screen reader
  for (QWidget* c : visited) QVERIFY2(!c->accessibleName().isEmpty() || !static_cast<QPushButton*>(c)->text().isEmpty(), qPrintable(c->objectName()));
}

void FaceTabTest::applySaveAndOpenAgain()
{
  // the window's path: the panel's writes applied with HandPose::apply at the current frame
  BVH bvh;
  Animation anim(&bvh);
  anim.setNumberOfFrames(60);
  anim.setFPS(30);
  anim.setFrame(12);
  anim.setMirrored(true);
  FacePanel panel;
  FacePanel::State s;
  s.open = true;
  s.frames = 60;
  s.first = 1;
  s.last = 59;
  s.frame = 12;
  panel.setState(s);
  QObject::connect(&panel, &FacePanel::changeRequested, &panel, [&](const FacePose::Writes& writes, const QString&) {
    HandPose::apply(&anim, writes);
    s.face = FacePose::read(&anim, anim.getFrame());
    panel.setState(s);
  });
  panel.strengthSlider()->setValue(70);
  emit panel.tiles()->picked(index("smile"));
  emit panel.tiles()->picked(index("wink_right"));
  emit panel.tiles()->picked(index("look_up"));
  // the animation's Mirror did not copy the wink to the left eye
  QVERIFY(anim.getMirrored());
  QCOMPARE(FacePose::read(&anim, 12).value("mFaceEyeLidUpperLeft"), QVector3D());
  QCOMPARE(panel.nowLine()->text(), QStringLiteral("Mouth: Smile, 70 percent\nEyes: Wink right, 70 percent\nBrows: neutral\nLook: Look up, 70 percent"));
  // a key on every joint of the three parts at frame 12, and nowhere else
  for (Part part : {Part::Mouth, Part::Eyes, Part::Look})
    for (const QString& joint : FacePose::partJoints(part))
    {
      QVERIFY2(HandPose::node(&anim, joint)->isKeyframe(12), qPrintable(joint));
      QVERIFY(!HandPose::node(&anim, joint)->isKeyframe(20));
    }
  for (const QString& joint : FacePose::partJoints(Part::Brows)) QVERIFY(!HandPose::node(&anim, joint)->isKeyframe(12));

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString file = dir.filePath(QStringLiteral("face.dingle"));
  const Animation::SaveResult saved = anim.saveBVH(file);
  QVERIFY2(saved.ok(), qPrintable(saved.error));
  BVH bvh2;
  Animation opened(&bvh2, file);
  const QHash<QString, QVector3D> face = FacePose::read(&opened, 12);
  QCOMPARE(FacePose::readPart(face, Part::Mouth).key, QStringLiteral("smile"));
  QCOMPARE(FacePose::readPart(face, Part::Mouth).strength, 70);
  QCOMPARE(FacePose::readPart(face, Part::Eyes).key, QStringLiteral("wink_right"));
  QCOMPARE(FacePose::readPart(face, Part::Look).key, QStringLiteral("look_up"));
  QCOMPARE(FacePose::readPart(face, Part::Brows).key, QStringLiteral("neutral"));
  // the reopened file shows the same in the panel
  FacePanel again;
  s.face = face;
  again.setState(s);
  QCOMPARE(again.nowLine()->text(), panel.nowLine()->text());
}

void FaceTabTest::bothThemesAndTextSizes()
{
  for (const UiRender::Variant& v : UiRender::variants())
  {
    UiRender::Scope scope(v);
    FacePanel panel;
    FacePanel::State s;
    s.open = true;
    s.frames = 120;
    s.first = 1;
    s.last = 119;
    s.face = faceOf(FacePose::writes(FacePose::expressions().at(index("happy")), 60));
    panel.setState(s);
    const QImage image = UiRender::render(&panel);
    UiRender::save(image, QStringLiteral("facetab"), v);
    const QString why = UiRender::clipping(&panel).join(QLatin1Char('\n'));
    QVERIFY2(why.isEmpty(), qPrintable(v.name() + QStringLiteral(": ") + why));
    // every tile name fits its tile (the tiles are drawn by hand, so clipping() does not see them)
    FaceExpressionTiles* tiles = panel.tiles();
    for (int i = 0; i < tiles->count(); ++i)
    {
      const QRect room = tiles->tileRect(i).adjusted(Theme::Size::spacingS, Theme::Size::spacingXs, -Theme::Size::spacingS, -Theme::Size::spacingXs);
      const QRect need = QFontMetrics(tiles->nameFont(true)).boundingRect(QRect(0, 0, room.width(), 10000), Qt::AlignHCenter | Qt::TextWordWrap, FaceSpec::expressionName(i));
      QVERIFY2(need.height() <= room.height() && need.width() <= room.width(),
               qPrintable(QStringLiteral("%1, %2: needs %3x%4, has %5x%6").arg(v.name(), FaceSpec::expressionName(i)).arg(need.width()).arg(need.height()).arg(room.width()).arg(room.height())));
      QVERIFY(tiles->tileRect(i).right() < tiles->width());
      QVERIFY(tiles->tileRect(i).bottom() < tiles->height());
    }
  }
}

void FaceTabTest::everyWidthOfTheJointsPanel()
{
  // the Joints panel is between about 170 and 600 pixels wide (docs/UX_DECISIONS.md 6c); at every
  // width and text size the panel takes the height it asks for, and nothing is cut
  for (int percent : {100, 200})
  {
    UiRender::Scope scope(UiRender::Variant{true, percent});
    for (int width : {170, 199, 200, 240, 320, 480, 600})
    {
      FacePanel panel;
      FacePanel::State s;
      s.open = true;
      s.frames = 120;
      s.first = 1;
      s.last = 119;
      panel.setState(s);
      const int least = panel.minimumSizeHint().width();
      const int w = qMax(width, least);
      panel.resize(w, panel.heightForWidth(w) > 0 ? panel.heightForWidth(w) : panel.sizeHint().height());
      if (panel.layout()) panel.resize(w, panel.layout()->totalHeightForWidth(w));
      panel.show();
      QCoreApplication::processEvents();
      const QString why = UiRender::clipping(&panel).join(QLatin1Char('\n'));
      QVERIFY2(why.isEmpty(), qPrintable(QStringLiteral("%1 percent, %2 pixels: %3").arg(percent).arg(w).arg(why)));
      // three columns while the longest name's longest word fits, else two
      const int columns = panel.tiles()->columns();
      QVERIFY(columns == 2 || columns == 3);
      if (percent == 100 && w >= 320) QCOMPARE(columns, 3);
      QVERIFY(panel.tiles()->height() >= panel.tiles()->heightForWidth(panel.tiles()->width()));
      // the panel needs no more room than the Hands tab, which the Joints panel already gives
      // (font metrics differ per machine, so the bound is the Hands panel, not a pixel count)
      if (percent == 100)
      {
        JointInfo info;
        QVERIFY(info.load(Constants::pinglyMotionDataPath() + QStringLiteral("/firestorm")).ok());
        HandsPanel hands(HandPose::presets(info));
        const int handsLeast = hands.minimumSizeHint().width();
        QVERIFY2(least <= handsLeast, qPrintable(QStringLiteral("face %1, hands %2").arg(least).arg(handsLeast)));
      }
    }
  }
}

QTEST_MAIN(FaceTabTest)
#include "tst_facetab.moc"
