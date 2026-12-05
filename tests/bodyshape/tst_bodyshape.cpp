/*
 * PinglyMotion - tests of the body shape on the figure (WP-26)
 *
 * src/bodyshape.* turns a shape XML (Appearance to XML, or the same text from
 * our Aurora fork) into a scale and a shift per bone against the default
 * shape; AvatarSkin::setBodyShape() makes the view draw the figure with them.
 * The shapes are the synthetic files of tests/data/shapes (nothing from a real
 * avatar) and small shapes written here.
 *
 * Run from the bin/ folder, so the program finds ./data like it does normally.
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QtTest>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

#include "avatarprofile.h"
#include "avatarskin.h"
#include "bodyshape.h"
#include "constants.h"

namespace
{
  const float INCH = 39.3700787f;

  QByteArray readShape(const char* name)
  {
    QFile file(QStringLiteral(PINGLYMOTION_SHAPES "/") + QLatin1String(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  QByteArray bones(const QString& lines)
  {
    return QStringLiteral("<?xml version=\"1.0\"?>\n<linden_genepool version=\"1.0\"><archetype name=\"t\">\n%1\n</archetype></linden_genepool>\n")
      .arg(lines).toUtf8();
  }

  bool near(const QVector3D& a, const QVector3D& b, float eps = 1e-3f)
  {
    return (a - b).length() < eps;
  }

  // the default position of a bone, metres in Second Life axes
  QVector3D defaultPos(const char* name)
  {
    const AvatarProfile::Profile& p = AvatarProfile::defaultProfile();
    return p.bones[p.bone(QLatin1String(name))].pos;
  }
}

class TestBodyShape : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void defaultSkeletonLoads();
    void longerLegsMoveKneesAndAnklesOnly();
    void scaleIsPerAxisInBvhAxes();
    void childOffsetFollowsTheParentsNewSize();
    void rootPositionIsNotALength();
    void absurdNumbersAreKeptInBounds();
    void notAShapeIsRefused();
    void messages();
    void skinUsesTheShapeInPlaceOfTheMaleSkeleton();
    void skinFeetStayOnTheFloor();
    void shapeStaysWhenTheBodyChanges();
    void readShapeCarriesTheProfileForMeasuring();
    void rememberedShapeComesBack();
    void damagedRememberedShapeIsNotUsed();

  private:
    // the settings folder of this test (body_shape.json is kept next to the settings file)
    QTemporaryDir m_settings;
};

void TestBodyShape::initTestCase()
{
  QVERIFY(m_settings.isValid());
  QStandardPaths::setTestModeEnabled(true);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void TestBodyShape::defaultSkeletonLoads()
{
  QString error;
  const AvatarProfile::Profile& p = AvatarProfile::defaultProfile(&error);
  QVERIFY2(error.isEmpty(), qPrintable(error));
  QVERIFY(p.bone(QStringLiteral("mKneeLeft")) >= 0);
  // the default shape compared with itself: nothing changes
  const BodyShape::Shape same = BodyShape::fromProfiles(p, p);
  QVERIFY(same.isEmpty());
  QVERIFY(same.heightCm > 150 && same.heightCm < 220);
  QCOMPARE(same.heightCm, same.defaultHeightCm);
}

// synthetic_stand.xml: the default skeleton with the knees and ankles 4 % further from their parents
void TestBodyShape::longerLegsMoveKneesAndAnklesOnly()
{
  BodyShape::Shape shape;
  QCOMPARE(BodyShape::read(readShape("synthetic_stand.xml"), BodyShape::Source::File, QStringLiteral("/somewhere/synthetic_stand.xml"), shape), QString());
  QCOMPARE(shape.source, BodyShape::Source::File);
  QCOMPARE(shape.fileName, QStringLiteral("synthetic_stand.xml"));
  const QStringList changed{"mAnkleLeft", "mAnkleRight", "mKneeLeft", "mKneeRight"};
  QStringList keys = shape.joints.keys();
  keys.sort();
  QCOMPARE(keys, changed);
  for (const QString& name : changed)
  {
    const BodyShape::Joint j = shape.joints.value(name);
    QCOMPARE(j.scale, QVector3D(1, 1, 1));
    // the file's positions are the default ones times 1.04 (written with 6 decimals)
    const QVector3D sl = AvatarProfile::defaultProfile().bones[AvatarProfile::defaultProfile().bone(name)].pos * 0.04f;
    const QVector3D bvh = QVector3D(sl.y(), sl.z(), sl.x()) * INCH;
    QVERIFY2(near(j.shift, bvh, 0.01f), qPrintable(name));
    QVERIFY2(j.shift.y() < -0.7f, qPrintable(name));   // the shin and the thigh both grow downwards
  }
  QVERIFY(shape.heightCm > shape.defaultHeightCm + 3.0);
  QVERIFY(shape.heightCm < shape.defaultHeightCm + 5.0);
}

void TestBodyShape::scaleIsPerAxisInBvhAxes()
{
  BodyShape::Shape shape;
  // Second Life x (forward) 1.1, y (left) 1.2, z (up) 0.9
  QCOMPARE(BodyShape::read(bones(QStringLiteral("<bone name=\"mHead\" position=\"%1\" scale=\"1.1 1.2 0.9\"/>")
                                   .arg(QStringLiteral("%1 %2 %3").arg(defaultPos("mHead").x()).arg(defaultPos("mHead").y()).arg(defaultPos("mHead").z()))),
                           BodyShape::Source::Aurora, QString(), shape), QString());
  QCOMPARE(shape.joints.size(), 1);
  // BVH x is left (SL y), y is up (SL z), z is forward (SL x)
  QVERIFY(near(shape.joints.value("mHead").scale, QVector3D(1.2f, 0.9f, 1.1f)));
  QVERIFY(shape.joints.value("mHead").shift.isNull());
  QVERIFY(shape.fileName.isEmpty());
}

void TestBodyShape::childOffsetFollowsTheParentsNewSize()
{
  // the hip twice as tall and the knee 10 cm further down: the knee's shift is the
  // parent's new size times the change, so default * 2 + shift is the shape's offset
  const QVector3D hip = defaultPos("mHipLeft");
  const QVector3D knee = defaultPos("mKneeLeft");
  const QVector3D longer = knee + QVector3D(0, 0, -0.1f);
  BodyShape::Shape shape;
  const QString lines = QStringLiteral("<bone name=\"mHipLeft\" position=\"%1 %2 %3\" scale=\"1 1 2\"/>"
                                       "<bone name=\"mKneeLeft\" position=\"%4 %5 %6\" scale=\"1 1 1\"/>")
                          .arg(hip.x()).arg(hip.y()).arg(hip.z()).arg(longer.x()).arg(longer.y()).arg(longer.z());
  QCOMPARE(BodyShape::read(bones(lines), BodyShape::Source::File, QStringLiteral("t.xml"), shape), QString());
  QVERIFY(near(shape.joints.value("mHipLeft").scale, QVector3D(1, 2, 1)));
  QVERIFY(near(shape.joints.value("mKneeLeft").shift, QVector3D(0, -0.2f * INCH, 0)));
  // what the view draws: default offset * parent's scale + shift = the shape's offset * parent's scale
  const QVector3D drawn = QVector3D(knee.y(), knee.z() * 2, knee.x()) * INCH + shape.joints.value("mKneeLeft").shift;
  QVERIFY(near(drawn, QVector3D(longer.y(), longer.z() * 2, longer.x()) * INCH));
}

void TestBodyShape::rootPositionIsNotALength()
{
  BodyShape::Shape shape;
  // the pelvis somewhere in the world: where the avatar stands, not a bone length
  QCOMPARE(BodyShape::read(bones(QStringLiteral("<bone name=\"mPelvis\" position=\"0.4 0.2 1.3\" scale=\"1 1 1\"/>")),
                           BodyShape::Source::File, QStringLiteral("t.xml"), shape), QString());
  QVERIFY(shape.isEmpty());
}

void TestBodyShape::absurdNumbersAreKeptInBounds()
{
  AvatarProfile::Profile p = AvatarProfile::defaultProfile();
  const int head = p.bone(QStringLiteral("mHead"));
  const int knee = p.bone(QStringLiteral("mKneeLeft"));
  p.bones[head].scale = QVector3D(100, 0.001f, 1);
  p.bones[knee].pos += QVector3D(0, 0, -50);
  const BodyShape::Shape shape = BodyShape::fromProfiles(p, AvatarProfile::defaultProfile());
  QVERIFY(near(shape.joints.value("mHead").scale, QVector3D(BodyShape::MIN_SCALE, 1, BodyShape::MAX_SCALE)));
  QVERIFY(std::fabs(shape.joints.value("mKneeLeft").shift.length() - BodyShape::MAX_SHIFT_INCHES) < 1e-3f);
}

void TestBodyShape::notAShapeIsRefused()
{
  BodyShape::Shape shape;
  shape.joints.insert(QStringLiteral("mHead"), BodyShape::Joint());
  const QString error = BodyShape::read(QByteArray("<html><body>no</body></html>"), BodyShape::Source::File, QStringLiteral("page.xml"), shape);
  QCOMPARE(error, QStringLiteral("page.xml: this is not a shape XML. Save one in the viewer with Develop > Avatar > "
                                 "Character Tests > Appearance to XML."));
  QCOMPARE(shape.joints.size(), 1);   // left as it was
  QVERIFY(!BodyShape::read(QByteArray("<!DOCTYPE x [<!ENTITY a \"b\">]><linden_genepool/>"), BodyShape::Source::Aurora, QString(), shape).isEmpty());
}

void TestBodyShape::messages()
{
  BodyShape::Shape shape;
  shape.heightCm = 183.4;
  shape.defaultHeightCm = 176.0;
  shape.source = BodyShape::Source::Aurora;
  QCOMPARE(BodyShape::message(shape), QStringLiteral("Your avatar in Aurora has the default body shape, so the figure stays as it was."));
  shape.joints.insert(QStringLiteral("mHead"), BodyShape::Joint());
  QCOMPARE(BodyShape::message(shape), QStringLiteral("The figure now has the body shape of your avatar in Aurora: 1.83 m tall (the default is 1.76 m)."));
  shape.leftOut = 1;
  QCOMPARE(BodyShape::message(shape), QStringLiteral("The figure now has the body shape of your avatar in Aurora: 1.83 m tall (the default is 1.76 m). "
                                                     "Aurora left out 1 worn item you may not modify."));
  shape.leftOut = 3;
  QVERIFY(BodyShape::message(shape).endsWith(QStringLiteral("Aurora left out 3 worn items you may not modify.")));
  shape.leftOut = 0;
  shape.source = BodyShape::Source::File;
  shape.fileName = QStringLiteral("me.xml");
  QCOMPARE(BodyShape::message(shape), QStringLiteral("The figure now has the body shape from me.xml: 1.83 m tall (the default is 1.76 m)."));
  shape.joints.clear();
  QCOMPARE(BodyShape::message(shape), QStringLiteral("me.xml has the default body shape, so the figure stays as it was."));
}

void TestBodyShape::skinUsesTheShapeInPlaceOfTheMaleSkeleton()
{
  AvatarSkin skin;
  QVERIFY(skin.load(Constants::pinglyMotionDataPath()).ok());
  QVERIFY(!skin.hasBodyShape());
  skin.setMale(true);
  const bool rothShown = skin.maleMeshShown();
  // the male skeleton (when the Roth2 mesh is not shown) makes the collars wider
  const QVector3D maleCollar = skin.jointScale(QStringLiteral("lCollar"));
  if (!rothShown) QVERIFY(maleCollar.x() > 1.3f);
  const int before = skin.restRevision();
  QHash<QString, AvatarSkin::ShapeJoint> joints;
  joints.insert(QStringLiteral("mKneeLeft"), AvatarSkin::ShapeJoint{QVector3D(1, 1, 1), QVector3D(0, -2, 0)});
  joints.insert(QStringLiteral("mHead"), AvatarSkin::ShapeJoint{QVector3D(1.1f, 1.1f, 1.1f), QVector3D()});
  joints.insert(QStringLiteral("mNoSuchBone"), AvatarSkin::ShapeJoint{QVector3D(3, 3, 3), QVector3D(1, 1, 1)});
  skin.setBodyShape(joints);
  QVERIFY(skin.hasBodyShape());
  QVERIFY(skin.restRevision() != before);
  // by the names of the BVH files; the male skeleton is not used on top
  QCOMPARE(skin.jointShift(QStringLiteral("lShin")), QVector3D(0, -2, 0));
  QCOMPARE(skin.jointScale(QStringLiteral("head")), QVector3D(1.1f, 1.1f, 1.1f));
  QCOMPARE(skin.jointScale(QStringLiteral("lCollar")), QVector3D(1, 1, 1));
  QCOMPARE(skin.jointShift(QStringLiteral("lCollar")), QVector3D());
  // back to the default shape: the male skeleton again
  skin.clearBodyShape();
  QVERIFY(!skin.hasBodyShape());
  QCOMPARE(skin.jointScale(QStringLiteral("lCollar")), maleCollar);
  QCOMPARE(skin.jointShift(QStringLiteral("lShin")), QVector3D());
}

void TestBodyShape::skinFeetStayOnTheFloor()
{
  AvatarSkin skin;
  QVERIFY(skin.load(Constants::pinglyMotionDataPath()).ok());
  QCOMPARE(skin.footDrop(), 0.0f);
  // the shin 2 inches longer and the thigh twice as tall: the ankle goes down by
  // 2 inches plus the shin's default length again, and the figure is lifted by that much
  QHash<QString, AvatarSkin::ShapeJoint> joints;
  joints.insert(QStringLiteral("mAnkleLeft"), AvatarSkin::ShapeJoint{QVector3D(1, 1, 1), QVector3D(0, -2, 0)});
  skin.setBodyShape(joints);
  QVERIFY(std::fabs(skin.footDrop() - 2.0f) < 1e-4f);
  joints.insert(QStringLiteral("mKneeLeft"), AvatarSkin::ShapeJoint{QVector3D(1, 2, 1), QVector3D()});
  skin.setBodyShape(joints);
  const float shin = 20.946890f - 39.389764f;   // ankle minus knee in skin_joints.txt, inches (negative)
  QVERIFY(std::fabs(skin.footDrop() - (2.0f - shin)) < 1e-3f);
  skin.clearBodyShape();
  QCOMPARE(skin.footDrop(), 0.0f);
}

void TestBodyShape::shapeStaysWhenTheBodyChanges()
{
  AvatarSkin skin;
  QVERIFY(skin.load(Constants::pinglyMotionDataPath()).ok());
  QHash<QString, AvatarSkin::ShapeJoint> joints;
  joints.insert(QStringLiteral("mHead"), AvatarSkin::ShapeJoint{QVector3D(1.2f, 1.2f, 1.2f), QVector3D()});
  skin.setBodyShape(joints);
  QVERIFY(skin.load(Constants::pinglyMotionDataPath(), AvatarSkin::MaxBody).ok());
  QVERIFY(skin.hasBodyShape());
  QCOMPARE(skin.jointScale(QStringLiteral("head")), QVector3D(1.2f, 1.2f, 1.2f));
}

// WP-26 part 2: the shape read for the view also carries the whole profile, so the measuring
// commands measure the same body; its source says where it came from
void TestBodyShape::readShapeCarriesTheProfileForMeasuring()
{
  BodyShape::Shape shape;
  QVERIFY(BodyShape::read(readShape("synthetic_stand.xml"), BodyShape::Source::File, QStringLiteral("/some/folder/synthetic_stand.xml"), shape).isEmpty());
  QVERIFY(shape.profile);
  QVERIFY(shape.profile->fromShape);
  QCOMPARE(shape.profile->source, QStringLiteral("synthetic_stand.xml (View > Body)"));
  QVERIFY(!shape.profile->rigBoxes.isEmpty());
  BodyShape::Shape aurora;
  QVERIFY(BodyShape::read(readShape("synthetic_stand.xml"), BodyShape::Source::Aurora, QString(), aurora).isEmpty());
  QCOMPARE(aurora.profile->source, QStringLiteral("your avatar in Aurora (View > Body)"));
  // a shape equal to the default still has a profile (its rig boxes give the yellow limit)
  BodyShape::Shape same;
  QVERIFY(BodyShape::read(bones(QStringLiteral("<bone name=\"mKneeLeft\" position=\"%1 %2 %3\" scale=\"1 1 1\"/>")
                                  .arg(defaultPos("mKneeLeft").x()).arg(defaultPos("mKneeLeft").y()).arg(defaultPos("mKneeLeft").z())),
                          BodyShape::Source::File, QStringLiteral("same.xml"), same).isEmpty());
  QVERIFY(same.isEmpty());
  QVERIFY(same.profile);
}

void TestBodyShape::rememberedShapeComesBack()
{
  BodyShape::forget();
  BodyShape::Shape shape;
  QVERIFY(!BodyShape::recall(shape));
  QString error;
  QVERIFY(!BodyShape::recall(shape, &error));
  QVERIFY(error.isEmpty());
  // the file is in the test's own settings folder, never in the user's
  QVERIFY2(BodyShape::rememberedPath().startsWith(m_settings.path()), qPrintable(BodyShape::rememberedPath()));

  const QByteArray xml = readShape("synthetic_stand.xml");
  QVERIFY(!xml.isEmpty());
  QCOMPARE(BodyShape::remember(xml, BodyShape::Source::File, QStringLiteral("/home/someone/shapes/synthetic_stand.xml"), 0), QString());
  // only the file's name is kept, never its folder
  QFile kept(BodyShape::rememberedPath());
  QVERIFY(kept.open(QIODevice::ReadOnly));
  const QJsonObject json = QJsonDocument::fromJson(kept.readAll()).object();
  kept.close();
  QCOMPARE(json.value("file").toString(), QStringLiteral("synthetic_stand.xml"));
  QCOMPARE(json.value("source").toString(), QStringLiteral("file"));
  QCOMPARE(json.value("version").toInt(), 1);
  QVERIFY(!json.contains("someone"));

  QVERIFY(BodyShape::recall(shape, &error));
  QVERIFY(error.isEmpty());
  QCOMPARE(shape.source, BodyShape::Source::File);
  QCOMPARE(shape.fileName, QStringLiteral("synthetic_stand.xml"));
  QVERIFY(!shape.isEmpty());
  QVERIFY(shape.profile && shape.profile->fromShape);
  BodyShape::Shape direct;
  QVERIFY(BodyShape::read(xml, BodyShape::Source::File, QStringLiteral("synthetic_stand.xml"), direct).isEmpty());
  QCOMPARE(shape.heightCm, direct.heightCm);
  QCOMPARE(shape.joints.size(), direct.joints.size());
  QVERIFY(BodyShape::recalledMessage(shape).startsWith(QStringLiteral("The figure has the body shape from synthetic_stand.xml from last time: ")));

  // from Aurora: the left-out count comes back too, and a new shape replaces the old one
  QCOMPARE(BodyShape::remember(xml, BodyShape::Source::Aurora, QString(), 2), QString());
  QVERIFY(BodyShape::recall(shape));
  QCOMPARE(shape.source, BodyShape::Source::Aurora);
  QCOMPARE(shape.leftOut, 2);
  QVERIFY(BodyShape::recalledMessage(shape).startsWith(QStringLiteral("The figure has the body shape of your avatar in Aurora from last time: ")));

  BodyShape::forget();
  QVERIFY(!QFile::exists(BodyShape::rememberedPath()));
  QVERIFY(!BodyShape::recall(shape));
}

void TestBodyShape::damagedRememberedShapeIsNotUsed()
{
  auto write = [](const QByteArray& data) {
    QFile file(BodyShape::rememberedPath());
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write(data);
  };
  const QList<QByteArray> bad = {
    "not json",
    "[1,2]",
    R"({"version":2,"source":"file","xml":"<linden_genepool/>"})",
    R"({"version":1,"source":"elsewhere","xml":"<linden_genepool/>"})",
    R"({"version":1,"source":"file","xml":""})",
    R"({"version":1,"source":"aurora","xml":"<html>no</html>"})",
  };
  for (const QByteArray& data : bad)
  {
    write(data);
    BodyShape::Shape shape;
    QString error;
    QVERIFY2(!BodyShape::recall(shape, &error), data.constData());
    QVERIFY2(error.startsWith(QStringLiteral("The body shape kept from last time could not be used: ")), qPrintable(error));
    QVERIFY(shape.isEmpty() && !shape.profile);
    // left alone, so a newer version may still read it
    QVERIFY(QFile::exists(BodyShape::rememberedPath()));
    // the bytes on their own (what fuzz_bodyshape feeds) give the same answer
    QString direct;
    QVERIFY(!BodyShape::recallFrom(data, shape, &direct));
    QCOMPARE(direct, error);
  }
  // too big is refused before it is read
  {
    BodyShape::Shape shape;
    QString error;
    QVERIFY(!BodyShape::recallFrom(QByteArray(int(BodyShape::RECALL_LIMIT) + 1, ' '), shape, &error));
    QCOMPARE(error, QStringLiteral("The body shape kept from last time could not be used: the file is too big."));
  }
  // a file name with folders in it gives only the name
  write(QJsonDocument(QJsonObject{{"version", 1}, {"source", "file"}, {"file", "../../x/y.xml"},
                                  {"xml", QString::fromUtf8(readShape("synthetic_stand.xml"))}}).toJson());
  BodyShape::Shape shape;
  QVERIFY(BodyShape::recall(shape));
  QCOMPARE(shape.fileName, QStringLiteral("y.xml"));
  BodyShape::forget();
}

QTEST_GUILESS_MAIN(TestBodyShape)
#include "tst_bodyshape.moc"
