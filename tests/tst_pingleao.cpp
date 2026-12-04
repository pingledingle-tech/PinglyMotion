/*
 * PinglyMotion - the Pingle AO script in the Script Lab sandbox (WP-04, examples/ao/pingle_ao.lsl)
 *
 * The AO is a worn HUD. Each test wears it in a sandbox world with its animations in the
 * contents, sends touches and menu buttons, and compares the exact RLV lines, animation
 * overrides, linkset data and chat lines it gives. The RLV answers are the sandbox's, not
 * Second Life's: nothing here proves the AO works in Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/session.h"
#include "scriptlab/rlvstate.h"

using namespace lsl;

namespace
{
  const char* const AO = "Pingle AO";

  QString aoSource()
  {
    QFile file(QString(PINGLYMOTION_EXAMPLES) + "/ao/pingle_ao.lsl");
    if (!file.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(file.readAll());
  }

  QJsonArray animations(const QStringList& names)
  {
    QJsonArray out;
    for (const QString& n : names) out.append(QJsonObject{{"name", n}, {"type", "animation"}});
    return out;
  }

  const QStringList ALL_POSES = {"Stand", "Bundle", "Kne", "Kneel up", "TT Bow", "Doggie", "Belly", "Lay", "Crawl", "Crawl walk", "Neck"};

  QJsonObject touch(double at) { return QJsonObject{{"at", at}, {"type", "touch"}, {"object", AO}}; }
  QJsonObject press(double at, const QString& button)
  {
    return QJsonObject{{"at", at}, {"type", "dialog"}, {"object", AO}, {"button", button}};
  }

  // the avatar holds (or lets go of) the forward key
  QJsonObject forward(double at, bool down)
  {
    return QJsonObject{{"at", at}, {"type", "control"}, {"levels", down ? QJsonValue("forward") : QJsonValue(0)}, {"edges", "forward"}};
  }

  QJsonObject runAo(const QJsonArray& inputs, double seconds, const QStringList& anims = ALL_POSES,
                    const QJsonArray& more = QJsonArray())
  {
    RlvState rlv;
    QJsonArray objects{QJsonObject{{"name", AO}, {"source", aoSource()}, {"attached", 35}, {"inventory", animations(anims)}}};
    for (const QJsonValue& v : more) objects.append(v);
    QJsonObject request{{"command", "lsl_run"}, {"objects", objects}, {"seconds", seconds}, {"inputs", inputs}};
    return Control::run(request, &rlv, nullptr);
  }

  // one short line per log entry of the given types, so whole sequences compare at once
  QStringList lines(const QJsonObject& answer, const QStringList& types)
  {
    QStringList out;
    if (answer.contains("error")) out << "ERROR " + answer["error"].toString();   // a refused request shows up in the comparison
    for (const QJsonValue& v : answer["log"].toArray())
    {
      const QJsonObject e = v.toObject();
      const QString type = e["type"].toString();
      if (!types.contains(type)) continue;
      if (type == "rlv_command") out << "rlv " + e["text"].toString();
      else if (type == "owner_say") out << "say " + e["text"].toString();
      else if (type == "animation_override")
        out << "ao " + e["op"].toString() + " " + e["state"].toString() +
                 (e.contains("animation") ? " = " + e["animation"].toString() : QString());
      else if (type == "animation_start" || type == "animation_stop")
        out << (type == "animation_start" ? "anim start " : "anim stop ") + e["name"].toString();
      else if (type == "linkset_data")
        out << "lsd " + e["op"].toString() + " " + e["name"].toString() +
                 (e.contains("value") ? " = " + e["value"].toString() : QString());
      else if (type == "dialog")
      {
        QStringList buttons;
        for (const QJsonValue& b : e["buttons"].toArray()) buttons << b.toString();
        out << "dialog " + e["message"].toString().replace('\n', " | ") + " [" + buttons.join(",") + "]";
      }
      else if (type == "debug" || type == "error") out << type + " " + e["text"].toString() + e["message"].toString();
      else out << type;
    }
    if (qEnvironmentVariableIsSet("PINGLEAO_DUMP")) qDebug().noquote() << out.join("\n");
    return out;
  }

  const QStringList TYPES = {"rlv_command", "owner_say", "animation_override", "linkset_data", "debug", "error"};
}

class PingleAoTest : public QObject
{
  Q_OBJECT

  private slots:
    void compiles();
    void poseSetsOverridesAndStartHover();
    void sliderMovesHoverAndSaveKeepsIt();
    void saveOutfitShiftsEveryPose();
    void clearForgetsThePoseValue();
    void hoverMenuTexts();
    void missingAnimationIsNamed();
    void resetGivesBackTheStates();
    void buttonPrimSetsPose();
    void groundPoseSitsOnGround();
    void groundToStandStandsUp();
    void setupChangesTheMode();
    void groundPoseWaitsWhileOnObject();
    void controlsAreTaken();
    void crawlFromGroundPoseAndSitAgain();
    void keyAgainKeepsCrawling();
    void noCrawlFromStandPose();
    void crawlPoseWalksWithCrawl();
    void crawlUsesCrawlHoverOfOutfit();
    void noCrawlOnObject();
    void outfitAddedChosenAndHoverFollows();
    void outfitNamesAreChecked();
    void outfitRemovedWithItsHover();
    void outfitIsRememberedAfterRelog();
    void hoverHeldOnObjectAndSentAfterStanding();
    void restraintLeavesGroundSitToIt();
    void otherAttachmentsDoNotCount();
    void neckLayerPlaysOnTheHeadDownPoses();
    void neckLayerNeedsItsAnimation();
    void everyPoseHasItsAnimationFile();
};

void PingleAoTest::compiles()
{
  const QString source = aoSource();
  QVERIFY(!source.isEmpty());
  RlvState rlv;
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_check"}, {"source", source}}, &rlv, nullptr);
  QVERIFY2(a["ok"].toBool(), qPrintable(QJsonDocument(a).toJson()));
  QCOMPARE(a["errors"].toArray().size(), 0);
  QCOMPARE(a["warnings"].toArray().size(), 0);
}

void PingleAoTest::poseSetsOverridesAndStartHover()
{
  // Stand plays standing: it replaces Standing and both Turning states
  const QJsonObject a = runAo({touch(1), press(2, "Stand")}, 5);
  QVERIFY2(!a["stopped"].toBool(), qPrintable(a["stop_reason"].toString()));
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Stand",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::sliderMovesHoverAndSaveKeepsIt()
{
  // Kne starts at -0.3; +1, +0.5, -0.1 gives 1.1; Save keeps it for Kne in Standard; Lay then Kne again uses it
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), press(3, "Hover"), press(4, "+1"), press(5, "+0.5"), press(6, "-0.1"),
                               press(7, "Save"), press(8, "Back"), press(9, "Lay"), press(10, "Kne")},
                              12);
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data"}), QStringList({
    "lsd write ao:pose = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "rlv @adjustheight:0.7=force",
    "rlv @adjustheight:1.2=force",
    "rlv @adjustheight:1.1=force",
    "lsd write hover:Standard:Kne = 1.1",
    "say Saved: Kne in Standard, hover 1.1 cm.",
    "lsd write ao:pose = Lay",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
    "lsd write ao:pose = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:1.1=force",
  }));
}

void PingleAoTest::saveOutfitShiftsEveryPose()
{
  // Kne -0.3 -> 0.7, Save outfit: offset +1.0 for Standard; Lay (0.0) becomes 1.0, Kneel up (0.0) becomes 1.0
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), press(3, "Hover"), press(4, "+1"), press(5, "Save outfit"),
                               press(6, "Back"), press(7, "Lay"), press(8, "Kneel up")},
                              10);
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data"}), QStringList({
    "lsd write ao:pose = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "rlv @adjustheight:0.7=force",
    "lsd write hover:outfit:Standard = 1.0",
    "lsd delete hover:Standard:Kne",
    "say Saved for every pose in Standard: +1.0 cm. Poses with their own saved value keep it.",
    "lsd write ao:pose = Lay",
    "rlv @sitground=force",
    "rlv @adjustheight:1.0=force",
    "lsd write ao:pose = Kneel up",
    "rlv @sitground=force",
    "rlv @adjustheight:1.0=force",
  }));
}

void PingleAoTest::clearForgetsThePoseValue()
{
  // a saved override for Lay wins over the outfit offset; Clear goes back to base + offset
  const QJsonObject a = runAo({touch(1), press(2, "Lay"), press(3, "Hover"), press(4, "-5"), press(5, "Save"),
                               press(6, "Clear")},
                              8);
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data"}), QStringList({
    "lsd write ao:pose = Lay",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
    "rlv @adjustheight:-5.0=force",
    "lsd write hover:Standard:Lay = -5.0",
    "say Saved: Lay in Standard, hover -5.0 cm.",
    "lsd delete hover:Standard:Lay",
    "rlv @adjustheight:0.0=force",
    "say Cleared: Lay in Standard uses 0.0 cm again.",
  }));
}

void PingleAoTest::hoverMenuTexts()
{
  const QJsonObject a = runAo({touch(1), press(2, "Hover"), press(3, "Kne"), press(4, "Hover"), press(5, "+5"), press(6, "Save")}, 8);
  const QString hoverButtons = "[-0.1,+0.1,Back,-0.5,+0.5,Clear,-1,+1,Save outfit,-5,+5,Save]";
  const QString poseButtons = "[Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]";
  QCOMPARE(lines(a, {"dialog", "owner_say"}), QStringList({
    "dialog Pingle AO | Outfit: Standard " + poseButtons,
    "say Choose a pose first.",
    "dialog Pingle AO | Outfit: Standard " + poseButtons,
    "dialog Pingle AO | Outfit: Standard | Pose: Kne, hover -0.3 cm " + poseButtons,
    "dialog Hover for Kne in Standard: -0.3 cm. | Start value -0.3, outfit 0.0. | Move it, then Save (this pose) or Save outfit (every pose in Standard). " + hoverButtons,
    "dialog Hover for Kne in Standard: 4.7 cm. | Start value -0.3, outfit 0.0. | Move it, then Save (this pose) or Save outfit (every pose in Standard). " + hoverButtons,
    "say Saved: Kne in Standard, hover 4.7 cm.",
    "dialog Hover for Kne in Standard: 4.7 cm. | Saved for this pose and outfit: 4.7 cm. | Move it, then Save (this pose) or Save outfit (every pose in Standard). " + hoverButtons,
  }));
}

void PingleAoTest::missingAnimationIsNamed()
{
  const QJsonObject a = runAo({touch(1), press(2, "Bundle")}, 4, {"Kne"});
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Bundle",
    "say The animation \"Bundle\" is missing. Put it in the AO's contents.",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
  }));
}

void PingleAoTest::resetGivesBackTheStates()
{
  const QJsonObject a = runAo({touch(1), press(2, "Stand"), press(3, "Reset")}, 5);
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Stand",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
    "lsd write ao:pose = Reset",
    "ao reset Standing",
    "ao reset Turning Left",
    "ao reset Turning Right",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::buttonPrimSetsPose()
{
  // a HUD with button prims: touching the prim named "Belly" sets that pose without a menu
  // (a one-line script names link 2, because the sandbox's prims start without names)
  RlvState rlv;
  const QJsonObject ao{{"name", AO}, {"attached", 35}, {"inventory", animations(ALL_POSES)}, {"prims", 2},
                       {"scripts", QJsonArray{QJsonObject{{"name", "pingle_ao"}, {"source", aoSource()}, {"link", 1}},
                                              QJsonObject{{"name", "button"}, {"link", 2},
                                                          {"source", "default { state_entry() { llSetLinkPrimitiveParamsFast(LINK_THIS, [PRIM_NAME, \"Belly\"]); } }"}}}}};
  const QJsonArray inputs{QJsonObject{{"at", 1}, {"type", "touch"}, {"object", AO}, {"link", 2}}};
  const QJsonObject a = Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", QJsonArray{ao}}, {"seconds", 3}, {"inputs", inputs}}, &rlv, nullptr);
  QCOMPARE(lines(a, {"rlv_command", "dialog", "animation_override"}), QStringList({
    "ao set Sitting on Ground = Belly",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::groundPoseSitsOnGround()
{
  // Kne is a ground pose: it replaces Sitting on Ground, the AO sits the avatar down, then sets the hover
  const QJsonObject a = runAo({touch(1), press(2, "Kne")}, 4);
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Kne",
    "ao set Sitting on Ground = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
  }));
}

void PingleAoTest::groundToStandStandsUp()
{
  // stand -> ground resets the standing states; ground -> stand gives back Sitting on Ground and stands up
  const QJsonObject a = runAo({touch(1), press(2, "Stand"), press(3, "Doggie"), press(4, "Stand")}, 6);
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Stand",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
    "lsd write ao:pose = Doggie",
    "ao reset Standing",
    "ao reset Turning Left",
    "ao reset Turning Right",
    "ao set Sitting on Ground = Doggie",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
    "lsd write ao:pose = Stand",
    "ao reset Sitting on Ground",
    "rlv @unsit=force",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::setupChangesTheMode()
{
  // Setup for Kne: Standing makes it a standing pose (saved), Ground sit makes it a ground pose again
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), press(3, "Setup"), press(4, "Standing"), press(5, "Ground sit")}, 7);
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data", "animation_override", "dialog"}), QStringList({
    "dialog Pingle AO | Outfit: Standard [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "lsd write ao:pose = Kne",
    "ao set Sitting on Ground = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "dialog Pingle AO | Outfit: Standard | Pose: Kne, hover -0.3 cm [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "dialog Setup | Outfit: Standard | Kne plays as ground sit (replaces Sitting on Ground). [Ground sit,Standing,Outfit,Back]",
    "lsd write sit:Kne = stand",
    "say Kne now plays standing.",
    "lsd write ao:pose = Kne",
    "ao reset Sitting on Ground",
    "rlv @unsit=force",
    "ao set Standing = Kne",
    "ao set Turning Left = Kne",
    "ao set Turning Right = Kne",
    "rlv @adjustheight:-0.3=force",
    "dialog Setup | Outfit: Standard | Kne plays standing (replaces Standing and Turning). [Ground sit,Standing,Outfit,Back]",
    "lsd write sit:Kne = ground",
    "say Kne now plays as ground sit.",
    "lsd write ao:pose = Kne",
    "ao reset Standing",
    "ao reset Turning Left",
    "ao reset Turning Right",
    "ao set Sitting on Ground = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "dialog Setup | Outfit: Standard | Kne plays as ground sit (replaces Sitting on Ground). [Ground sit,Standing,Outfit,Back]",
  }));
}

void PingleAoTest::groundPoseWaitsWhileOnObject()
{
  // sitting on a chair: a ground pose neither forces a ground sit nor changes anything; a standing pose never unsits
  // and sends no hover there
  const QJsonObject chair{{"name", "chair"}, {"source", "default { state_entry() { } }"}, {"position", QJsonArray{2, 0, 0}}};
  const QJsonObject a = runAo({touch(1), press(2, "Stand"), QJsonObject{{"at", 3}, {"type", "sit"}, {"object", "chair"}},
                               press(4, "Kne"), press(5, "Reset")},
                              7, ALL_POSES, {chair});
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data"}), QStringList({
    "lsd write ao:pose = Stand",
    "rlv @adjustheight:0.0=force",
    "say You sit on something. Kne plays when you sit on the ground.",
    "lsd write ao:pose = Reset",
  }));
}

void PingleAoTest::controlsAreTaken()
{
  // the move keys are taken and passed on, so the avatar still walks
  const QJsonObject a = runAo({}, 2);
  QStringList takes;
  for (const QJsonValue& v : a["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    if (e["type"].toString() == "controls")
      takes << QString("%1 %2 %3 %4").arg(e["op"].toString()).arg(e["controls"].toInt()).arg(e["accept"].toBool() ? "true" : "false", e["pass_on"].toBool() ? "true" : "false");
  }
  QCOMPARE(takes, QStringList({"take 15 true true", "take 15 true true"}));   // state_entry and attach both ask in the sandbox
}

void PingleAoTest::crawlFromGroundPoseAndSitAgain()
{
  // Kne, forward at 3: stand up and crawl at the Crawl pose's hover; let go at 4: 0.6 s later sit in Kne again
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), forward(3, true), forward(4, false)}, 6);
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Kne",
    "ao set Sitting on Ground = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "rlv @unsit=force",
    "ao set Standing = Crawl",
    "ao set Turning Left = Crawl",
    "ao set Turning Right = Crawl",
    "ao set Walking = Crawl walk",
    "ao set Running = Crawl walk",
    "rlv @adjustheight:0.0=force",
    "ao reset Walking",
    "ao reset Running",
    "ao reset Standing",
    "ao reset Turning Left",
    "ao reset Turning Right",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
  }));
  // the sit comes CRAWL_STOP_DELAY after the key is let go
  double sitAt = -1;
  for (const QJsonValue& v : a["log"].toArray())
    if (v.toObject()["type"].toString() == "rlv_command" && v.toObject()["text"].toString() == "@sitground=force") sitAt = v.toObject()["t"].toDouble();
  QCOMPARE(sitAt, 4.6);
}

void PingleAoTest::keyAgainKeepsCrawling()
{
  // a key pressed again within the delay keeps crawling: one stand-up, one sit
  const QJsonObject a = runAo({touch(1), press(2, "Lay"), forward(3, true), forward(4, false), forward(4.3, true), forward(5, false)}, 7);
  QCOMPARE(lines(a, {"rlv_command"}), QStringList({
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
    "rlv @unsit=force",
    "rlv @adjustheight:0.0=force",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::noCrawlFromStandPose()
{
  const QJsonObject a = runAo({touch(1), press(2, "Stand"), forward(3, true), forward(4, false)}, 6);
  QCOMPARE(lines(a, {"rlv_command"}), QStringList({"rlv @adjustheight:0.0=force"}));
}

void PingleAoTest::crawlPoseWalksWithCrawl()
{
  // the Crawl pose stands with Crawl and walks with Crawl walk; Stand gives walking back
  const QJsonObject a = runAo({touch(1), press(2, "Crawl"), press(3, "Stand")}, 5);
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Crawl",
    "ao set Standing = Crawl",
    "ao set Turning Left = Crawl",
    "ao set Turning Right = Crawl",
    "ao set Walking = Crawl walk",
    "ao set Running = Crawl walk",
    "rlv @adjustheight:0.0=force",
    "lsd write ao:pose = Stand",
    "ao reset Walking",
    "ao reset Running",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::crawlUsesCrawlHoverOfOutfit()
{
  // the hover saved for the Crawl pose is the crawl's hover from every ground pose
  const QJsonObject a = runAo({touch(1), press(2, "Crawl"), press(3, "Hover"), press(4, "+1"), press(5, "Save"), press(6, "Back"),
                               press(7, "Belly"), forward(8, true), forward(9, false)},
                              11);
  QCOMPARE(lines(a, {"rlv_command"}), QStringList({
    "rlv @adjustheight:0.0=force",
    "rlv @adjustheight:1.0=force",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
    "rlv @unsit=force",
    "rlv @adjustheight:1.0=force",
    "rlv @sitground=force",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::noCrawlOnObject()
{
  // Kne chosen, then the avatar sits on a chair: the move keys do nothing
  const QJsonObject chair{{"name", "chair"}, {"source", "default { state_entry() { } }"}, {"position", QJsonArray{2, 0, 0}}};
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), QJsonObject{{"at", 3}, {"type", "sit"}, {"object", "chair"}},
                               forward(4, true), forward(5, false)},
                              7, ALL_POSES, {chair});
  QCOMPARE(lines(a, {"rlv_command"}), QStringList({"rlv @sitground=force", "rlv @adjustheight:-0.3=force"}));
}

void PingleAoTest::outfitAddedChosenAndHoverFollows()
{
  // a new outfit Latex: Kne saved there at 0.7; Standard keeps -0.3; back in Latex Kne is 0.7 again
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), press(3, "Setup"), press(4, "Outfit"), press(5, "New outfit"), press(6, "Latex"),
                               press(7, "Back"), press(8, "Back"), press(9, "Hover"), press(10, "+1"), press(11, "Save"),
                               press(12, "Back"), press(13, "Setup"), press(14, "Outfit"), press(15, "Standard"), press(16, "Latex")},
                              18);
  QCOMPARE(lines(a, {"rlv_command", "owner_say", "linkset_data", "dialog"}), QStringList({
    "dialog Pingle AO | Outfit: Standard [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "lsd write ao:pose = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
    "dialog Pingle AO | Outfit: Standard | Pose: Kne, hover -0.3 cm [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "dialog Setup | Outfit: Standard | Kne plays as ground sit (replaces Sitting on Ground). [Ground sit,Standing,Outfit,Back]",
    "dialog Outfit worn now: Standard | Choose the outfit you wear, so the AO uses its hover. [Standard,New outfit,Back]",
    "dialog Name of the new outfit (at most 20 letters): []",
    "lsd write ao:outfits = Standard|Latex",
    "lsd write ao:outfit = Latex",
    "rlv @adjustheight:-0.3=force",
    "say Outfit: Latex. Hover for Kne: -0.3 cm.",
    "dialog Outfit worn now: Latex | Choose the outfit you wear, so the AO uses its hover. [Standard,Latex,New outfit,Remove,Back]",
    "dialog Setup | Outfit: Latex | Kne plays as ground sit (replaces Sitting on Ground). [Ground sit,Standing,Outfit,Back]",
    "dialog Pingle AO | Outfit: Latex | Pose: Kne, hover -0.3 cm [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "dialog Hover for Kne in Latex: -0.3 cm. | Start value -0.3, outfit 0.0. | Move it, then Save (this pose) or Save outfit (every pose in Latex). [-0.1,+0.1,Back,-0.5,+0.5,Clear,-1,+1,Save outfit,-5,+5,Save]",
    "rlv @adjustheight:0.7=force",
    "dialog Hover for Kne in Latex: 0.7 cm. | Start value -0.3, outfit 0.0. | Move it, then Save (this pose) or Save outfit (every pose in Latex). [-0.1,+0.1,Back,-0.5,+0.5,Clear,-1,+1,Save outfit,-5,+5,Save]",
    "lsd write hover:Latex:Kne = 0.7",
    "say Saved: Kne in Latex, hover 0.7 cm.",
    "dialog Hover for Kne in Latex: 0.7 cm. | Saved for this pose and outfit: 0.7 cm. | Move it, then Save (this pose) or Save outfit (every pose in Latex). [-0.1,+0.1,Back,-0.5,+0.5,Clear,-1,+1,Save outfit,-5,+5,Save]",
    "dialog Pingle AO | Outfit: Latex | Pose: Kne, hover 0.7 cm [Stand,Bundle,Kne,Kneel up,TT Bow,Doggie,Belly,Lay,Crawl,Reset,Hover,Setup]",
    "dialog Setup | Outfit: Latex | Kne plays as ground sit (replaces Sitting on Ground). [Ground sit,Standing,Outfit,Back]",
    "dialog Outfit worn now: Latex | Choose the outfit you wear, so the AO uses its hover. [Standard,Latex,New outfit,Remove,Back]",
    "lsd write ao:outfit = Standard",
    "rlv @adjustheight:-0.3=force",
    "say Outfit: Standard. Hover for Kne: -0.3 cm.",
    "dialog Outfit worn now: Standard | Choose the outfit you wear, so the AO uses its hover. [Standard,Latex,New outfit,Remove,Back]",
    "lsd write ao:outfit = Latex",
    "rlv @adjustheight:0.7=force",
    "say Outfit: Latex. Hover for Kne: 0.7 cm.",
    "dialog Outfit worn now: Latex | Choose the outfit you wear, so the AO uses its hover. [Standard,Latex,New outfit,Remove,Back]",
  }));
}

void PingleAoTest::outfitNamesAreChecked()
{
  const QJsonObject a = runAo({touch(1), press(2, "Setup"), press(3, "Outfit"),
                               press(4, "New outfit"), press(5, "Kne:x"),
                               press(6, "New outfit"), press(7, "Standard"),
                               press(8, "New outfit"), press(9, "   "),
                               press(10, "New outfit"), press(11, "Back"),
                               press(12, "New outfit"), press(13, "A name that is far too long")},
                              15);
  QCOMPARE(lines(a, {"owner_say", "linkset_data"}), QStringList({
    "say Do not use : or | in the name.",
    "say You already have that outfit.",
    "say The name is empty.",
    "say That word is used by the AO. Choose another name.",
    "say Use at most 20 letters.",
  }));
}

void PingleAoTest::outfitRemovedWithItsHover()
{
  // Latex with a saved Kne hover and an offset; Remove > Latex deletes both and goes back to Standard
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), press(3, "Setup"), press(4, "Outfit"), press(5, "New outfit"), press(6, "Latex"),
                               press(7, "Back"), press(8, "Back"), press(9, "Hover"), press(10, "+1"), press(11, "Save outfit"), press(12, "Save"),
                               press(13, "Back"), press(14, "Setup"), press(15, "Outfit"), press(16, "Remove"), press(17, "Latex")},
                              19);
  QStringList l = lines(a, {"owner_say", "linkset_data", "rlv_command"});
  const int from = l.indexOf("lsd write hover:Latex:Kne = 0.7");
  QVERIFY(from > 0);
  QCOMPARE(l.mid(from), QStringList({
    "lsd write hover:Latex:Kne = 0.7",
    "say Saved: Kne in Latex, hover 0.7 cm.",
    "lsd write ao:outfits = Standard",
    "lsd delete hover:outfit:Latex",
    "lsd delete hover:Latex:Stand",
    "lsd delete hover:Latex:Bundle",
    "lsd delete hover:Latex:Kne",
    "lsd delete hover:Latex:Kneel up",
    "lsd delete hover:Latex:TT Bow",
    "lsd delete hover:Latex:Doggie",
    "lsd delete hover:Latex:Belly",
    "lsd delete hover:Latex:Lay",
    "lsd delete hover:Latex:Crawl",
    "lsd delete hover:Latex:Reset",
    "say Removed the outfit Latex.",
    "lsd write ao:outfit = Standard",
    "rlv @adjustheight:-0.3=force",
    "say Outfit: Standard. Hover for Kne: -0.3 cm.",
  }));
}

void PingleAoTest::outfitIsRememberedAfterRelog()
{
  // the outfit and the pose are kept: taking the AO off and wearing it again (as a relog) uses them again
  RlvState rlv;
  Session session;
  QJsonArray objects{QJsonObject{{"name", AO}, {"source", aoSource()}, {"attached", 35}, {"inventory", animations(ALL_POSES)}}};
  Control::run(QJsonObject{{"command", "lsl_run"}, {"objects", objects}, {"seconds", 12},
                           {"inputs", QJsonArray{touch(1), press(2, "Kne"), press(3, "Setup"), press(4, "Outfit"), press(5, "New outfit"),
                                                 press(6, "Latex"), press(7, "Back"), press(8, "Back"), press(9, "Hover"), press(10, "-1"),
                                                 press(11, "Save")}}},
               &rlv, &session);
  const QJsonObject b = Control::event(QJsonObject{{"command", "lsl_event"}, {"type", "detach"}, {"object", AO}}, &session);
  QVERIFY2(!b.contains("error"), qPrintable(b["error"].toString()));
  const QJsonObject c = Control::event(QJsonObject{{"command", "lsl_event"}, {"type", "attach"}, {"object", AO}}, &session);
  QCOMPARE(lines(c, {"rlv_command", "owner_say"}), QStringList({"rlv @sitground=force", "rlv @adjustheight:-1.3=force"}));
}

void PingleAoTest::hoverHeldOnObjectAndSentAfterStanding()
{
  // Stand, sit on a chair at 3: the slider sends nothing and the menu says why; stand up at 6.5: the next look
  // (every 2 s from the last timer start) sends the hover the slider left, 1.0
  const QJsonObject chair{{"name", "chair"}, {"source", "default { state_entry() { } }"}, {"position", QJsonArray{2, 0, 0}}};
  const QJsonObject a = runAo({touch(1), press(2, "Stand"), QJsonObject{{"at", 3}, {"type", "sit"}, {"object", "chair"}},
                               press(4, "Hover"), press(5, "+1"), QJsonObject{{"at", 6.5}, {"type", "stand"}, {"object", "chair"}}},
                              10, ALL_POSES, {chair});
  QCOMPARE(lines(a, {"rlv_command"}), QStringList({"rlv @adjustheight:0.0=force", "rlv @adjustheight:1.0=force"}));
  double sentAt = -1;
  QString menu;
  for (const QJsonValue& v : a["log"].toArray())
  {
    const QJsonObject e = v.toObject();
    if (e["type"].toString() == "rlv_command" && e["text"].toString() == "@adjustheight:1.0=force") sentAt = e["t"].toDouble();
    if (e["type"].toString() == "dialog" && e["message"].toString().startsWith("Hover for Stand")) menu = e["message"].toString();
  }
  QVERIFY2(sentAt > 6.5 && sentAt <= 8.5, qPrintable(QString::number(sentAt)));
  QCOMPARE(menu, QString("Hover for Stand in Standard: 1.0 cm.\nStart value 0.0, outfit 0.0.\n"
                         "You sit on something, so the AO does not send it now.\n"
                         "Move it, then Save (this pose) or Save outfit (every pose in Standard)."));
}

void PingleAoTest::restraintLeavesGroundSitToIt()
{
  // worn wrist cuffs: Kne only sits down (no animation of the AO, no hover) and the move keys do not crawl;
  // Stand afterwards works as always
  const QJsonObject cuffs{{"name", "RR Wrist Cuffs"}, {"source", "default { state_entry() { } }"}, {"attached", 6}};
  const QJsonObject a = runAo({touch(1), press(2, "Kne"), forward(3, true), forward(4, false), press(6, "Stand")}, 8, ALL_POSES, {cuffs});
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Kne",
    "ao reset Sitting on Ground",
    "rlv @sitground=force",
    "say You wear RR Wrist Cuffs. The AO only sits you down and leaves the animation and the hover to it.",
    "lsd write ao:pose = Stand",
    "ao reset Sitting on Ground",
    "rlv @unsit=force",
    "ao set Standing = Stand",
    "ao set Turning Left = Stand",
    "ao set Turning Right = Stand",
    "rlv @adjustheight:0.0=force",
  }));
}

void PingleAoTest::otherAttachmentsDoNotCount()
{
  // a worn necklace is not a restraint: Kne plays as usual
  const QJsonObject necklace{{"name", "Silver necklace"}, {"source", "default { state_entry() { } }"}, {"attached", 39}};
  const QJsonObject a = runAo({touch(1), press(2, "Kne")}, 4, ALL_POSES, {necklace});
  QCOMPARE(lines(a, TYPES), QStringList({
    "lsd write ao:pose = Kne",
    "ao set Sitting on Ground = Kne",
    "rlv @sitground=force",
    "rlv @adjustheight:-0.3=force",
  }));
}

void PingleAoTest::neckLayerPlaysOnTheHeadDownPoses()
{
  // Doggie starts the layer, Belly keeps it (no second start), Lay stops it, Doggie starts it again, Reset stops it
  const QJsonObject a = runAo({touch(1), press(2, "Doggie"), press(3, "Belly"), press(4, "Lay"), press(5, "Doggie"), press(6, "Reset")}, 8);
  QVERIFY2(!a["stopped"].toBool(), qPrintable(a["stop_reason"].toString()));
  QCOMPARE(lines(a, {"animation_start", "animation_stop"}), QStringList({
    "anim start Neck",
    "anim stop Neck",
    "anim start Neck",
    "anim stop Neck",
  }));
  // Crawl is one of them too; Stand is not
  const QJsonObject b = runAo({touch(1), press(2, "Crawl"), press(3, "Stand")}, 5);
  QCOMPARE(lines(b, {"animation_start", "animation_stop"}), QStringList({"anim start Neck", "anim stop Neck"}));
}

void PingleAoTest::neckLayerNeedsItsAnimation()
{
  // without "Neck" in the contents nothing starts and nothing is said about it
  QStringList anims = ALL_POSES;
  anims.removeAll("Neck");
  const QJsonObject a = runAo({touch(1), press(2, "Doggie")}, 4, anims);
  QCOMPARE(lines(a, {"animation_start", "animation_stop"}), QStringList());
  QVERIFY(!lines(a, {"owner_say"}).join("\n").contains("Neck"));
}

void PingleAoTest::everyPoseHasItsAnimationFile()
{
  // each animation the script plays is in examples/ao as the Second Life file and as the PinglyMotion file
  for (const QString& name : ALL_POSES)
  {
    for (const char* ext : {".anim", ".dingle"})
    {
      QFile f(QString(PINGLYMOTION_EXAMPLES) + "/ao/" + name + ext);
      QVERIFY2(f.exists(), qPrintable(name + ext + " is missing in examples/ao"));
      QVERIFY2(f.size() > 100, qPrintable(name + ext + " is empty"));
    }
  }
}

QTEST_GUILESS_MAIN(PingleAoTest)
#include "tst_pingleao.moc"
