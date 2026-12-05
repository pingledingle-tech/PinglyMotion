/*
 * PinglyMotion - tests of the body measuring (WP-02, part B): the avatar
 * profile from a shape XML (B1), measure_clearance (B2), check_balance (B3)
 * and suggest_hover (B4), through the control commands.
 *
 * Only synthetic shapes are used (tests/data/shapes, made by make_shapes.py
 * from the default skeleton); never a real avatar's file.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QtTest>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>

#include <cmath>

#include "animation.h"
#include "avatarprofile.h"
#include "bodymeasure.h"
#include "bodyshape.h"
#include "bvh.h"
#include "bvhnode.h"
#include "controlapi.h"
#include "usersettings.h"

namespace
{
  class Host : public ControlHost
  {
    public:
      explicit Host(Animation* animation) : m_animation(animation) {}
      Animation* animation() override { return m_animation; }
      void goToFrame(int frame) override { m_animation->setFrame(frame); }
      void refresh() override {}
      void selectJoint(const QString&) override {}
      QImage screenshot(int, int) override { return QImage(1, 1, QImage::Format_RGB32); }
      ControlResult newAnimation() override { return {}; }
      ControlResult openFile(const QString&) override { return {}; }
      ControlResult openFileData(const QString&, const QByteArray&) override { return {}; }
      ControlResult saveFile(const QString&) override { return {}; }
      void setPlaying(bool) override {}
      bool playing() override { return false; }
      QString fileName() override { return name; }
      bool unsavedChanges() override { return false; }
      bool male() override { return false; }
      void setMale(bool) override {}
      void setCamera(float, float, float) override {}
      void resetCamera() override {}
      QVector3D camera() override { return QVector3D(); }
      // WP-26 part 2: the body shape the window shows
      std::shared_ptr<const AvatarProfile::Profile> bodyShapeProfile() override { return windowShape; }
      std::shared_ptr<const AvatarProfile::Profile> windowShape;
      QString name;
    private:
      Animation* m_animation;
  };

  QByteArray readShape(const char* name)
  {
    QFile file(QString(PINGLYMOTION_SHAPES) + "/" + name);
    if (!file.open(QIODevice::ReadOnly)) return QByteArray();
    return file.readAll();
  }

  QStringList pairNames(const QJsonArray& pairs)
  {
    QStringList out;
    for (const QJsonValue& v : pairs) out << v["a"].toString() + "/" + v["b"].toString();
    return out;
  }
}

class BodyMeasureTest : public QObject
{
  Q_OBJECT

  private slots:
    void init();
    void cleanup();

    void defaultProfileHasTheSkeletonAndVolumes();
    void shapeXmlIsRead();
    void badShapeFilesAreRefused();
    void avatarProfileCommand();
    void windowShapeIsMeasuredWhenNoneIsLoaded();

    void standingStraightIsClear();
    void kneesPushedTogetherGoThrough();
    void sunkIntoTheFloorIsFound();
    void walkStepsAndPassingAreFound();

    void standingIsInBalance();
    void leaningFarOverIsOutOfBalance();

    void hoverPutsTheContactSetOnTheFloor();
    void hoverFromShapeFilesMatchesTheWorkedExamples();
    void hoverTableIsSavedAsANotecard();
    void badRequestsAreRefused();

  private:
    QJsonObject run(const QJsonObject& request) { return m_api->execute(request); }
    QJsonObject run(const char* json) { return m_api->execute(QJsonDocument::fromJson(json).object()); }
    void pose(int frame, const QJsonObject& joints);
    void lowerHip(int frame, double centimetres);

    QTemporaryDir* m_folder = nullptr;
    BVH* m_bvh = nullptr;
    Animation* m_animation = nullptr;
    Host* m_host = nullptr;
    ControlApi* m_api = nullptr;
};

void BodyMeasureTest::init()
{
  UserSettings::setJointLimits(false);
  UserSettings::setProtectFirstFrame(true);
  m_folder = new QTemporaryDir();
  QVERIFY(m_folder->isValid());
  for (const char* name : {"synthetic_stand.xml", "synthetic_lay.xml", "synthetic_kne.xml"})
    QVERIFY(QFile::copy(QString(PINGLYMOTION_SHAPES) + "/" + name, m_folder->filePath(name)));
  m_bvh = new BVH();
  m_animation = new Animation(m_bvh);
  m_animation->setNumberOfFrames(10);
  m_host = new Host(m_animation);
  m_api = new ControlApi(m_host);
  m_api->setWorkFolder(m_folder->path());
}

void BodyMeasureTest::cleanup()
{
  delete m_api;
  delete m_host;
  delete m_animation;
  delete m_bvh;
  delete m_folder;
}

void BodyMeasureTest::pose(int frame, const QJsonObject& joints)
{
  const QJsonObject answer = run(QJsonObject{{"command", "set_pose"}, {"frame", frame}, {"joints", joints}, {"easing", "linear"}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
}

// puts the hip lower than standing height on a frame (1-based), by centimetres
void BodyMeasureTest::lowerHip(int frame, double centimetres)
{
  const QJsonObject answer = run(QJsonObject{{"command", "set_position"}, {"frame", frame}, {"x", 0},
                                              {"y", Animation::StandingHipHeight - centimetres / 2.54}, {"z", 0}});
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
}

// ------------------------------------------------------------ B1: the profile

void BodyMeasureTest::defaultProfileHasTheSkeletonAndVolumes()
{
  QString error;
  const AvatarProfile::Profile& p = AvatarProfile::defaultProfile(&error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QCOMPARE(p.bones.size(), 133);
  QCOMPARE(p.volumes.size(), 26);
  QCOMPARE(p.bones.first().name, QString("mPelvis"));
  QVERIFY(p.rigBoxes.isEmpty());
  QVERIFY(!p.fromShape);
  // every bone of the profile finds its joint in the program's skeleton
  const AvatarProfile::Fit f = AvatarProfile::fit(p, m_animation);
  for (int i = 0; i < p.bones.size(); i++) QVERIFY2(f.nodes[i], qPrintable(p.bones[i].name));
  QVERIFY(!f.hasYellow);

  const QJsonObject summary = AvatarProfile::summary(p);
  const double height = summary["sizes"]["height_cm"].toDouble();
  QVERIFY2(height > 170 && height < 200, qPrintable(QString::number(height)));
  QVERIFY(summary["sizes"]["thigh_length_cm"].toDouble() > 40);
  QCOMPARE(summary["yellow_limit"].toBool(), false);

  // standing straight, the blue feet are on the floor
  const AvatarProfile::Body body = AvatarProfile::standing(p, f, m_animation);
  QCOMPARE(body.blue.size(), 26);
  double lowest = 1e9;
  for (const AvatarProfile::Shape& s : body.blue) lowest = std::min(lowest, AvatarProfile::lowest(s));
  QVERIFY(std::fabs(lowest - f.floorBlue) < 1e-6);
}

void BodyMeasureTest::shapeXmlIsRead()
{
  AvatarProfile::Profile p = AvatarProfile::defaultProfile();
  const AvatarProfile::Profile before = p;
  const QString error = AvatarProfile::applyShape(readShape("synthetic_stand.xml"), "synthetic_stand.xml", p);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(p.fromShape);
  QCOMPARE(p.source, QString("synthetic_stand.xml"));
  QCOMPARE(p.rigBoxes.size(), 19);
  QCOMPARE(p.jointOffsets, 1);
  QVERIFY2(p.warnings.isEmpty(), qPrintable(p.warnings.join(" ")));
  // the legs of the synthetic shape are 4 % longer
  const int knee = p.bone("mKneeLeft");
  QVERIFY(std::fabs(p.bones[knee].pos.z() - before.bones[knee].pos.z() * 1.04) < 1e-4);

  const QJsonObject summary = AvatarProfile::summary(p);
  QCOMPARE(summary["yellow_limit"].toBool(), true);
  QCOMPARE(summary["rig_boxes"].toInt(), 19);
  // the shoes: the shape values and the mesh under the blue foot (3 cm of shoe plus 1.5 cm)
  const QJsonArray shoes = summary["feet"]["shape_values"].toArray();
  QStringList names;
  for (const QJsonValue& v : shoes) names << v["name"].toString();
  QVERIFY2(names.contains("heel_height") && names.contains("platform_height"), qPrintable(names.join(",")));
  QVERIFY2(std::fabs(summary["feet"]["mesh_below_blue_foot_cm"].toDouble() - 4.5) < 0.6,
           qPrintable(QString::number(summary["feet"]["mesh_below_blue_foot_cm"].toDouble())));
  // only body data: not the archetype's name, no ids
  const QByteArray text = QJsonDocument(summary).toJson();
  QVERIFY(!text.contains("Synthetic Test Shape"));
  QVERIFY(!text.contains("00000000-0000"));
}

void BodyMeasureTest::badShapeFilesAreRefused()
{
  const AvatarProfile::Profile base = AvatarProfile::defaultProfile();
  auto refused = [&](const QByteArray& xml, const char* expect) {
    AvatarProfile::Profile p = base;
    const QString error = AvatarProfile::applyShape(xml, "x.xml", p);
    if (error.isEmpty() || !error.contains(expect, Qt::CaseInsensitive)) return false;
    return !p.fromShape && p.bones.size() == base.bones.size();
  };
  QVERIFY(refused("", "not a shape"));
  QVERIFY(refused("<html><body/></html>", "not a shape"));
  QVERIFY(refused("<linden_genepool><archetype/></linden_genepool>", "not a shape"));
  QVERIFY(refused("<?xml version=\"1.0\"?><!DOCTYPE x [<!ENTITY a \"aaaa\">]><linden_genepool/>", "DTD"));
  QVERIFY(refused("<linden_genepool><bone name=\"mKneeLeft\"", ""));
  QVERIFY(refused(QByteArray(AvatarProfile::MAX_SHAPE_BYTES + 1, ' '), "too big"));
  // Second Life writes US-ASCII in the declaration; it must be read everywhere (Qt on Windows has no ICU)
  {
    AvatarProfile::Profile p = base;
    QVERIFY(readShape("synthetic_stand.xml").startsWith("<?xml version=\"1.0\" encoding=\"US-ASCII\""));
    const QString e = AvatarProfile::applyShape("<?xml version='1.0' encoding='ascii'?><linden_genepool><archetype>"
                                                "<bone name=\"mKneeRight\" position=\"0 0 -0.5\" scale=\"1 1 1\"/></archetype></linden_genepool>", "x.xml", p);
    QVERIFY2(e.isEmpty(), qPrintable(e));
  }

  // numbers that cannot be used are skipped with a warning, the rest is read
  AvatarProfile::Profile p = base;
  const QString error = AvatarProfile::applyShape(
    "<linden_genepool><archetype>"
    "<bone name=\"mKneeLeft\" position=\"nan 0 0\" scale=\"1 1 1\"/>"
    "<bone name=\"mKneeRight\" position=\"0 0 -0.5\" scale=\"1 1 1\"/>"
    "<bone name=\"mNoSuchBone\" position=\"0 0 0\" scale=\"1 1 1\"/>"
    "<collision_volume name=\"HEAD\" position=\"0 0 1e9\" scale=\"1 1 1\"/>"
    "</archetype></linden_genepool>", "x.xml", p);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(std::fabs(p.bones[p.bone("mKneeRight")].pos.z() + 0.5) < 1e-6);
  QCOMPARE(p.bones[p.bone("mKneeLeft")].pos, base.bones[base.bone("mKneeLeft")].pos);
  const QString warnings = p.warnings.join(" ");
  QVERIFY2(warnings.contains("could not be read") && warnings.contains("does not have") && warnings.contains("yellow"), qPrintable(warnings));
}

void BodyMeasureTest::avatarProfileCommand()
{
  QJsonObject answer = run(R"({"command":"avatar_profile"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["from_shape"].toBool(), false);

  answer = run(R"({"command":"avatar_profile","shape":"synthetic_stand.xml"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["from_shape"].toBool(), true);
  QVERIFY(answer["source"].toString().contains("synthetic_stand.xml"));
  // it stays loaded
  QCOMPARE(run(R"({"command":"avatar_profile"})")["yellow_limit"].toBool(), true);
  QCOMPARE(run(R"({"command":"measure_clearance"})")["yellow_limit"].toBool(), true);

  // files outside the folder, other types and missing files are refused, and the loaded shape stays
  for (const char* bad : {R"({"command":"avatar_profile","shape":"../synthetic_stand.xml"})",
                          R"({"command":"avatar_profile","shape":"walk.bvh"})",
                          R"({"command":"avatar_profile","shape":"missing.xml"})",
                          R"({"command":"avatar_profile","shape":""})",
                          R"({"command":"avatar_profile","reset":1})",
                          R"({"command":"avatar_profile","reset":true,"shape":"synthetic_stand.xml"})"})
  {
    answer = run(bad);
    QVERIFY2(!answer["ok"].toBool() && !answer["error"].toString().isEmpty(), bad);
  }
  QCOMPARE(run(R"({"command":"avatar_profile"})")["from_shape"].toBool(), true);

  answer = run(R"({"command":"avatar_profile","reset":true})");
  QCOMPARE(answer["from_shape"].toBool(), false);
}

// WP-26 part 2: the body shape the window shows (View > Body) is measured when avatar_profile
// has loaded none; a shape loaded with avatar_profile still wins, and reset goes back to the window's
void BodyMeasureTest::windowShapeIsMeasuredWhenNoneIsLoaded()
{
  QCOMPARE(run(R"({"command":"avatar_profile"})")["body_from"].toString(), QStringLiteral("default"));
  QCOMPARE(run(R"({"command":"measure_clearance"})")["body_from"].toString(), QStringLiteral("default"));
  const double defaultHeight = run(R"({"command":"avatar_profile"})")["sizes"].toObject()["height_cm"].toDouble();

  // the window takes a shape (a synthetic one with longer legs; nothing from a real avatar)
  BodyShape::Shape shape;
  QVERIFY(BodyShape::read(readShape("synthetic_stand.xml"), BodyShape::Source::Aurora, QString(), shape).isEmpty());
  m_host->windowShape = shape.profile;
  QJsonObject answer = run(R"({"command":"avatar_profile"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  QCOMPARE(answer["from_shape"].toBool(), true);
  QVERIFY2(answer["source"].toString().contains("your avatar in Aurora (View > Body)"), qPrintable(answer["source"].toString()));
  QCOMPARE(answer["yellow_limit"].toBool(), true);
  QVERIFY(std::fabs(answer["sizes"].toObject()["height_cm"].toDouble() - shape.heightCm) < 0.01);
  QVERIFY(std::fabs(answer["sizes"].toObject()["height_cm"].toDouble() - defaultHeight) > 0.5);

  // every measuring command measures that body and says so
  answer = run(R"({"command":"measure_clearance"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  QCOMPARE(answer["yellow_limit"].toBool(), true);
  answer = run(R"({"command":"check_balance"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  answer = run(R"({"command":"suggest_hover","type":"stand"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  QCOMPARE(answer["rows"].toArray()[0].toObject()["basis"].toString().isEmpty(), false);
  answer = run(R"({"command":"suggest_hover","stand_shape":"synthetic_stand.xml","shapes":["synthetic_lay.xml"],"type":"lie"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("shapes"));

  // a shape loaded with the command wins over the window's
  answer = run(R"({"command":"avatar_profile","shape":"synthetic_kne.xml"})");
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("avatar_profile"));
  QVERIFY(answer["source"].toString().contains("synthetic_kne.xml"));
  QCOMPARE(run(R"({"command":"check_balance"})")["body_from"].toString(), QStringLiteral("avatar_profile"));
  // reset goes back to the window's shape, not to the default
  answer = run(R"({"command":"avatar_profile","reset":true})");
  QCOMPARE(answer["body_from"].toString(), QStringLiteral("window"));
  QVERIFY(answer["source"].toString().contains("View > Body"));

  // the window goes back to the default shape
  m_host->windowShape.reset();
  QCOMPARE(run(R"({"command":"measure_clearance"})")["body_from"].toString(), QStringLiteral("default"));
  QCOMPARE(run(R"({"command":"avatar_profile"})")["from_shape"].toBool(), false);
}

// ------------------------------------------------------------ B2: clearance

void BodyMeasureTest::standingStraightIsClear()
{
  const QJsonObject answer = run(R"({"command":"measure_clearance"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  // frame 1 is the reference pose and is left out
  QCOMPARE(answer["from"].toInt(), 2);
  QCOMPARE(answer["to"].toInt(), 10);
  QVERIFY(answer["pairs_checked"].toInt() > 100);
  for (const QJsonValue& pair : answer["pairs"].toArray()) QVERIFY(pair["status"].toString() != "through");
  QVERIFY(answer["floor"]["through_floor"].toArray().isEmpty());
  QVERIFY(std::fabs(answer["floor"]["lowest_by_group"]["feet"]["blue_cm"].toDouble()) < 0.2);
  QCOMPARE(answer["floor"]["lowest_cm"].toArray().size(), 9);
  QVERIFY(answer["walk"].isNull());
  QVERIFY(answer["summary"].toString().startsWith("Nothing goes through"));
  // the current frame never moves
  QCOMPARE(m_animation->getFrame(), 0);
}

void BodyMeasureTest::kneesPushedTogetherGoThrough()
{
  // frames 4 to 6: both thighs turned in, so the knees cross the middle
  for (int frame = 2; frame <= 10; frame++)
  {
    const double in = (frame >= 4 && frame <= 6) ? 10.0 : 0.0;
    pose(frame, QJsonObject{{"lThigh", QJsonArray{0, 0, -in}}, {"rThigh", QJsonArray{0, 0, in}}});
  }
  QJsonObject answer = run(R"({"command":"measure_clearance","pairs":[["lShin","rShin"],["L_UPPER_ARM","R_UPPER_ARM"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray pairs = answer["pairs"].toArray();
  QCOMPARE(pairs.size(), 2);
  const QJsonObject knees = pairs[0].toObject();
  QCOMPARE(knees["a"].toString(), QString("L_LOWER_LEG"));
  QCOMPARE(knees["b"].toString(), QString("R_LOWER_LEG"));
  QCOMPARE(knees["status"].toString(), QString("through"));
  QVERIFY(knees["worst"]["blue_cm"].toDouble() < 0);
  const int worst = knees["worst"]["frame"].toInt();
  QVERIFY2(worst >= 4 && worst <= 6, qPrintable(QString::number(worst)));
  // the knees go through on frames 4 to 6, not on the frames where they stand apart
  const QJsonArray through = knees["through"].toArray();
  QVERIFY(!through.isEmpty());
  QVERIFY(through.first()[0].toInt() >= 3 && through.last()[1].toInt() <= 7);
  QCOMPARE(pairs[1]["status"].toString(), QString("free"));

  // without pairs the program finds it among all pairs, worst first
  answer = run(R"({"command":"measure_clearance"})");
  const QStringList found = pairNames(answer["pairs"].toArray());
  QVERIFY2(found.contains("L_LOWER_LEG/R_LOWER_LEG") || found.contains("R_LOWER_LEG/L_LOWER_LEG"), qPrintable(found.join(" ")));
  // parts that touch standing straight (the trunk) are not listed
  QVERIFY2(!found.contains("CHEST/HEAD"), qPrintable(found.join(" ")));
  QVERIFY(!answer["touching_when_standing"].toArray().isEmpty());
  QCOMPARE(answer["pairs"][0]["status"].toString(), QString("through"));
  QVERIFY(!answer["summary"].toString().startsWith("Nothing"));

  // with the shape loaded there is a yellow value too
  QVERIFY(run(R"({"command":"avatar_profile","shape":"synthetic_stand.xml"})")["ok"].toBool());
  answer = run(R"({"command":"measure_clearance","pairs":[["lShin","rShin"]]})");
  QCOMPARE(answer["pairs"][0]["status"].toString(), QString("through"));
  QVERIFY(answer["pairs"][0]["worst"]["yellow_cm"].isDouble());
}

void BodyMeasureTest::sunkIntoTheFloorIsFound()
{
  for (int frame = 2; frame <= 10; frame++) lowerHip(frame, frame == 7 ? 10.0 : 0.0);
  const QJsonObject answer = run(R"({"command":"measure_clearance","pairs":[["lShin","rShin"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray floor = answer["floor"]["through_floor"].toArray();
  QStringList parts;
  for (const QJsonValue& v : floor) parts << v["part"].toString();
  QVERIFY2(parts.contains("L_FOOT") && parts.contains("R_FOOT"), qPrintable(parts.join(",")));
  for (const QJsonValue& v : floor)
  {
    if (v["part"].toString() != "L_FOOT") continue;
    QCOMPARE(v["worst_frame"].toInt(), 7);
    QVERIFY(std::fabs(v["worst_cm"].toDouble() + 10.0) < 0.3);
  }
  QVERIFY(std::fabs(answer["floor"]["lowest_cm"].toArray()[5].toDouble() + 10.0) < 0.3);
}

void BodyMeasureTest::walkStepsAndPassingAreFound()
{
  // a walk in place over frames 2 to 31: the legs swing in turn, the swinging leg bends its
  // knee to lift the foot; the ankles are level (passing) where both thighs have the same angle
  m_animation->setNumberOfFrames(31);
  for (int frame = 2; frame <= 31; frame++)
  {
    const double phase = 2 * M_PI * (frame - 2) / 15.0;   // a step every 7.5 frames
    const double swing = 10.0 * std::sin(phase);
    const double lift = 35.0 * std::max(0.0, std::cos(phase));
    const double other = 35.0 * std::max(0.0, -std::cos(phase));
    pose(frame, QJsonObject{{"lThigh", QJsonArray{-swing - lift / 2, 0, 0}}, {"rThigh", QJsonArray{swing - other / 2, 0, 0}},
                            {"lShin", QJsonArray{lift, 0, 0}}, {"rShin", QJsonArray{other, 0, 0}}});
  }
  const QJsonObject answer = run(R"({"command":"measure_clearance","pairs":[["lShin","rShin"]]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QVERIFY2(answer["walk"].isObject(), qPrintable(QJsonDocument(answer["floor"].toObject()).toJson()));
  const QJsonObject walk = answer["walk"].toObject();
  QCOMPARE(walk["in_place"].toBool(), true);
  const QJsonArray passing = walk["passing_frames"].toArray();
  QVERIFY2(passing.size() >= 3, qPrintable(QString::number(passing.size())));
  // found between frames, with tenths, not only on whole frames
  bool between = false;
  for (const QJsonValue& v : passing) between = between || std::fabs(v.toDouble() - std::round(v.toDouble())) > 0.05;
  QVERIFY(between);
  QCOMPARE(walk["knees_at_passing"].toArray().size(), passing.size());
  QVERIFY(walk["knees_at_passing"][0]["joints_apart_cm"].toDouble() > 5);
  QStringList feet;
  for (const QJsonValue& step : walk["steps"].toArray())
  {
    feet << step["foot"].toString();
    QVERIFY(step["to"].toInt() > step["from"].toInt());
    QVERIFY(step["sideways_cm"].toDouble() < 1.0);
  }
  QVERIFY2(feet.contains("left") && feet.contains("right"), qPrintable(feet.join(",")));
}

// ------------------------------------------------------------ B3: balance

void BodyMeasureTest::standingIsInBalance()
{
  const QJsonObject answer = run(R"({"command":"check_balance"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["margin_cm"].toArray().size(), 9);
  QVERIFY(answer["out_of_balance"].toArray().isEmpty());
  QVERIFY(answer["worst"]["margin_cm"].toDouble() > 0);
  QCOMPARE(answer["support"][0].toString(), QString("feet"));
  QVERIFY(answer["summary"].toString().startsWith("In balance"));
}

void BodyMeasureTest::leaningFarOverIsOutOfBalance()
{
  // the whole body leans 35 degrees on frames 5 and 6: it rests on the edge of the feet
  // and the centre of mass is far outside them
  for (int frame = 2; frame <= 10; frame++)
    pose(frame, QJsonObject{{"hip", QJsonArray{(frame == 5 || frame == 6) ? 35.0 : 0.0, 0, 0}}});
  const QJsonObject answer = run(R"({"command":"check_balance"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray out = answer["out_of_balance"].toArray();
  QCOMPARE(out.size(), 1);
  QCOMPARE(out[0][0].toInt(), 5);
  QCOMPARE(out[0][1].toInt(), 6);
  QVERIFY(answer["worst"]["margin_cm"].toDouble() < -10);
  QVERIFY(answer["margin_cm"][0].toDouble() > 0);
  QVERIFY(answer["summary"].toString().startsWith("Out of balance"));
}

// ------------------------------------------------------------ B4: hover

void BodyMeasureTest::hoverPutsTheContactSetOnTheFloor()
{
  // standing straight: the feet are on the floor, so standing needs no hover
  QJsonObject answer = run(R"({"command":"suggest_hover","type":"stand","name":"Stand"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QJsonObject row = answer["rows"][0].toObject();
  QVERIFY(std::fabs(row["hover_cm"].toDouble()) < 0.2);
  QCOMPARE(row["name"].toString(), QString("Stand"));
  QVERIFY(row["basis"].toString().startsWith("blue"));
  QVERIFY(row["hover_yellow_cm"].isNull());

  // sunk 12 cm into the floor: hover lifts it back up; the owner's stand hover is added
  for (int frame = 2; frame <= 10; frame++) lowerHip(frame, 12.0);
  answer = run(R"({"command":"suggest_hover","type":"stand","stand_hover":-1.9})");
  row = answer["rows"][0].toObject();
  QVERIFY2(std::fabs(row["hover_cm"].toDouble() - (12.0 - 1.9)) < 0.3, qPrintable(QString::number(row["hover_cm"].toDouble())));
  QVERIFY2(row["rlv"].toString().startsWith("@adjustheight:0.10") && row["rlv"].toString().endsWith("=force"), qPrintable(row["rlv"].toString()));
  QVERIFY(row["spread_cm"].toDouble() < 0.1);

  // kneel counts thighs and lower legs, not the feet: those are higher, so the hover is lower
  answer = run(R"({"command":"suggest_hover","type":"kneel"})");
  QVERIFY(answer["rows"][0]["hover_cm"].toDouble() < 12.0 - 10);
  QCOMPARE(answer["rows"][0]["type"].toString(), QString("kneel"));

  // with the shape loaded the yellow boxes are used (the shoes reach lower: more hover)
  QVERIFY(run(R"({"command":"avatar_profile","shape":"synthetic_stand.xml"})")["ok"].toBool());
  answer = run(R"({"command":"suggest_hover","contact":["feet"]})");
  row = answer["rows"][0].toObject();
  QVERIFY(row["basis"].toString().startsWith("yellow"));
  QVERIFY(row["hover_yellow_cm"].isDouble());
  QVERIFY2(std::fabs(row["hover_cm"].toDouble() - 12.0) < 0.5, qPrintable(QString::number(row["hover_cm"].toDouble())));
}

void BodyMeasureTest::hoverFromShapeFilesMatchesTheWorkedExamples()
{
  // docs/research/HOVER_AND_POSE_HEIGHT.md, section 4: Lay -9.5 and Kne +4.7 with stand hover -1.9
  const QJsonObject answer = run(R"({"command":"suggest_hover","stand_shape":"synthetic_stand.xml","stand_hover":-1.9,
    "shapes":[{"file":"synthetic_lay.xml","name":"Lay","type":"lie"},
              {"file":"synthetic_kne.xml","name":"Kne","type":"kneel","state":"ground"},
              {"file":"synthetic_kne.xml","name":"Kne feet","contact":["feet"]}]})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  const QJsonArray rows = answer["rows"].toArray();
  QCOMPARE(rows.size(), 3);
  QCOMPARE(rows[0]["hover_cm"].toDouble(), -9.5);
  QCOMPARE(rows[0]["lowest_part"].toString(), QString("mWristLeft"));
  QCOMPARE(rows[1]["hover_cm"].toDouble(), 4.7);
  QCOMPARE(rows[1]["lowest_part"].toString(), QString("mKneeLeft"));
  QCOMPARE(rows[1]["state"].toString(), QString("ground"));
  // counting the boots (the feet) gives the +12.4 the research warns about
  QCOMPARE(rows[2]["hover_cm"].toDouble(), 12.4);
  const QString notecard = answer["notecard"].toString();
  QVERIFY2(notecard.contains("\nLay|-9.5|stand\n") && notecard.contains("\nKne|4.7|ground\n"), qPrintable(notecard));
  QVERIFY(notecard.startsWith("# PinglyMotion hover table"));
}

void BodyMeasureTest::hoverTableIsSavedAsANotecard()
{
  m_host->name = "/somewhere/Kneel|deep.dingle";
  QJsonObject answer = run(R"({"command":"suggest_hover","save":"hover.txt"})");
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["saved"].toString(), QString("hover.txt"));
  QFile file(m_folder->filePath("hover.txt"));
  QVERIFY(file.open(QIODevice::ReadOnly));
  const QString text = QString::fromUtf8(file.readAll());
  QCOMPARE(text, answer["notecard"].toString());
  // the name cannot break the line format
  QVERIFY2(text.contains("\nKneel deep|"), qPrintable(text));
  // never replaces a file, and only writes .txt in the folder
  QVERIFY(!run(R"({"command":"suggest_hover","save":"hover.txt"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"suggest_hover","save":"hover.lsl"})")["ok"].toBool());
  QVERIFY(!run(R"({"command":"suggest_hover","save":"../hover2.txt"})")["ok"].toBool());
}

void BodyMeasureTest::badRequestsAreRefused()
{
  for (const char* bad : {
         R"({"command":"measure_clearance","pairs":[["lShin","nose"]]})",
         R"({"command":"measure_clearance","pairs":[["lShin","lShin"]]})",
         R"({"command":"measure_clearance","pairs":"lShin"})",
         R"({"command":"measure_clearance","pairs":[]})",
         R"({"command":"measure_clearance","from":0})",
         R"({"command":"measure_clearance","to":99})",
         R"({"command":"measure_clearance","all":"yes"})",
         R"({"command":"check_balance","tolerance_cm":0})",
         R"({"command":"check_balance","tolerance_cm":"2"})",
         R"({"command":"suggest_hover","type":"fly"})",
         R"({"command":"suggest_hover","contact":["wings"]})",
         R"({"command":"suggest_hover","contact":[]})",
         R"({"command":"suggest_hover","state":"floating"})",
         R"({"command":"suggest_hover","stand_hover":500})",
         R"({"command":"suggest_hover","shapes":["synthetic_lay.xml"]})",
         R"({"command":"suggest_hover","shapes":[],"stand_shape":"synthetic_stand.xml"})",
         R"({"command":"suggest_hover","shapes":[{"name":"x"}],"stand_shape":"synthetic_stand.xml"})",
         R"({"command":"suggest_hover","shapes":["synthetic_lay.xml"],"stand_shape":"nothing.xml"})",
         R"({"command":"suggest_hover","files":["missing.dingle"]})",
         R"({"command":"suggest_hover","files":[42]})",
         R"({"command":"suggest_hover","files":["a.dingle"],"shapes":["b.xml"]})"})
  {
    const QJsonObject answer = run(bad);
    QVERIFY2(!answer["ok"].toBool() && !answer["error"].toString().isEmpty(), bad);
  }
  // with no animation open, avatar_profile and suggest_hover from shapes still work
  Host empty(nullptr);
  ControlApi api(&empty);
  api.setWorkFolder(m_folder->path());
  QVERIFY(api.execute(QJsonObject{{"command", "avatar_profile"}})["ok"].toBool());
  QVERIFY(!api.execute(QJsonObject{{"command", "measure_clearance"}})["ok"].toBool());
  QVERIFY(!api.execute(QJsonObject{{"command", "suggest_hover"}})["ok"].toBool());
  const QJsonObject answer = api.execute(QJsonDocument::fromJson(
    R"({"command":"suggest_hover","stand_shape":"synthetic_stand.xml","shapes":["synthetic_lay.xml"],"type":"lie"})").object());
  QVERIFY2(answer["ok"].toBool(), qPrintable(answer["error"].toString()));
  QCOMPARE(answer["rows"][0]["name"].toString(), QString("synthetic_lay"));
}

QTEST_MAIN(BodyMeasureTest)
#include "tst_bodymeasure.moc"
