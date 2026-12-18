/*
 * PinglyMotion - tests of props saved with the animation (src/propsinscene.*, "props" in src/dingle.*)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "animation.h"
#include "bvh.h"
#include "dingle.h"
#include "propmanager.h"
#include "propsinscene.h"
#include "../windowsource.h"

namespace
{
  QByteArray readFile(const QString& path)
  {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  QString example(const char* name)
  {
    return QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/") + QLatin1String(name);
  }

  // three props with names, shapes, places, sizes, turns and attachment points
  void fill(PropManager& props)
  {
    props.addProp(Prop::Box, {}, 0, 1.5, 0, -2, 0.5, 0.5, 0.9, 0, 90, 0, QStringLiteral("Chair"));
    props.addProp(Prop::Torus, {}, 12, 0, 1.25, 0, 0.1, 0.2, 0.3, 10, 20, 30, QStringLiteral("Ring on the hand"));
    props.addProp(Prop::Cone, {}, 0, -0.123456, 7, 0.1, 2, 2, 2, 0, 0, 0);   // no name given: "Cone 0"
  }

  void sameRecords(const QList<PropRecord>& a, const QList<PropRecord>& b)
  {
    QCOMPARE(a.size(), b.size());
    for (int k = 0; k < a.size(); k++)
    {
      QCOMPARE(a[k].name, b[k].name);
      QCOMPARE(a[k].type, b[k].type);
      QCOMPARE(a[k].attachment, b[k].attachment);
      QCOMPARE(a[k].worn, b[k].worn);
      for (int i = 0; i < 3; i++)
      {
        QCOMPARE(a[k].position[i], b[k].position[i]);
        QCOMPARE(a[k].scale[i], b[k].scale[i]);
        QCOMPARE(a[k].rotation[i], b[k].rotation[i]);
      }
    }
  }
}

class TestPropsInFile : public QObject
{
  Q_OBJECT

private slots:
  void recordsKeepEverything();
  void saveAndOpenAgain();
  void saveTwiceIsTheSame();
  void noPropsWritesNoPropsList();
  void oldDingleWithoutPropsOpens();
  void openOldPropFiles();
  void propFileHasNoNames();
  void badPropFileChangesNothing();
  void propNameChecks();
  void unknownShapeIsSkippedAndCounted();
  void badPropsListsAreRefused_data();
  void badPropsListsAreRefused();
  void tooManyProps();
  void fileOpenKnowsPropFiles();
  void savePropsAsksAboutTheRightNameAndNeverFailsSilently();
  // WP-10 A1: mesh props
  void meshPropSavedWithRelativePath();
  void meshPathHelpers();
  void meshPropInOldPropFileIsABox();
  // WP-10 A2: a mesh prop that bends with the skeleton
  void wornMeshPropIsKept();
};

void TestPropsInFile::recordsKeepEverything()
{
  PropManager props(1);
  fill(props);
  const QList<PropRecord> records = PropsInScene::recordsOf(props);
  QCOMPARE(records.size(), 3);
  QCOMPARE(records[0].name, QStringLiteral("Chair"));
  QCOMPARE(records[0].type, int(Prop::Box));
  QCOMPARE(records[0].position[0], 1.5);
  QCOMPARE(records[0].position[2], -2.0);
  QCOMPARE(records[0].scale[2], double(0.9f));
  QCOMPARE(records[0].rotation[1], 90.0);
  QCOMPARE(records[1].name, QStringLiteral("Ring on the hand"));
  QCOMPARE(records[1].attachment, 12);
  QCOMPARE(records[2].name, QStringLiteral("Cone 0"));
  QCOMPARE(records[2].position[0], double(-0.123456f));
}

void TestPropsInFile::saveAndOpenAgain()
{
  PropManager props(1);
  fill(props);

  BVH bvh;
  Animation anim(&bvh);
  anim.setNumberOfFrames(10);
  anim.setProps(PropsInScene::recordsOf(props));

  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString file = dir.filePath(QStringLiteral("with-props.dingle"));
  QString error;
  const Animation::SaveResult saved_anim = anim.saveBVH(file);
  QVERIFY2(saved_anim.ok(), qPrintable(saved_anim.error));
  QVERIFY(readFile(file).contains("\"props\""));

  BVH bvh2;
  Animation opened(&bvh2, file);
  QCOMPARE(opened.getNumberOfFrames(), 10);
  sameRecords(opened.props(), anim.props());

  // and into a scene again: the same props, same names, in the same order
  PropManager scene(1);
  for (const PropRecord& record : opened.props()) QVERIFY(PropsInScene::addRecord(scene, record, {}));
  QCOMPARE(scene.count(), 3);
  QCOMPARE(scene.at(0)->name(), QStringLiteral("Chair"));
  QCOMPARE(scene.at(1)->name(), QStringLiteral("Ring on the hand"));
  QCOMPARE(scene.at(2)->name(), QStringLiteral("Cone 0"));
  QCOMPARE(scene.at(1)->isAttached(), 12u);
  QCOMPARE(scene.at(0)->propType(), Prop::Box);
  QCOMPARE(scene.at(1)->propType(), Prop::Torus);
  QCOMPARE(scene.at(2)->propType(), Prop::Cone);
  QCOMPARE(scene.at(1)->scale(), QVector3D(0.1f, 0.2f, 0.3f));
  QCOMPARE(scene.at(1)->rotation(), QVector3D(10, 20, 30));
  QCOMPARE(scene.at(0)->position(), QVector3D(1.5f, 0, -2));
  sameRecords(PropsInScene::recordsOf(scene), PropsInScene::recordsOf(props));
}

void TestPropsInFile::saveTwiceIsTheSame()
{
  PropManager props(1);
  fill(props);
  BVH bvh;
  Animation anim(&bvh);
  anim.setProps(PropsInScene::recordsOf(props));
  QTemporaryDir dir;
  const QString one = dir.filePath(QStringLiteral("one.dingle"));
  const QString two = dir.filePath(QStringLiteral("two.dingle"));
  QVERIFY(anim.saveBVH(one).ok());
  BVH bvh2;
  Animation opened(&bvh2, one);
  QVERIFY(opened.saveBVH(two).ok());
  QCOMPARE(readFile(two), readFile(one));
}

void TestPropsInFile::noPropsWritesNoPropsList()
{
  BVH bvh;
  Animation anim(&bvh);
  QTemporaryDir dir;
  const QString file = dir.filePath(QStringLiteral("plain.dingle"));
  QVERIFY(anim.saveBVH(file).ok());
  QVERIFY(!readFile(file).contains("props"));
  BVH bvh2;
  Animation opened(&bvh2, file);
  QVERIFY(opened.props().isEmpty());
}

void TestPropsInFile::oldDingleWithoutPropsOpens()
{
  for (const char* name : {"wave.dingle", "jump.dingle", "throne.dingle"})
  {
    const QByteArray data = readFile(example(name));
    QVERIFY2(!data.isEmpty(), name);
    const Dingle::Result result = Dingle::parse(data);
    QVERIFY2(result.ok(), name);
    QVERIFY2(result.props.isEmpty(), name);
    QCOMPARE(result.ignoredKeys, 0);
    BVH bvh;
    Animation opened(&bvh, example(name));
    QVERIFY2(opened.getNumberOfFrames() > 0, name);
    QVERIFY2(opened.props().isEmpty(), name);
    // written back without a props list
    QVERIFY2(!Dingle::write(*result.animation, result.extensions).contains("\"props\""), name);
  }
}

void TestPropsInFile::openOldPropFiles()
{
  // every .prp of the examples opens with the number of props it has lines
  const struct { const char* name; int count; } files[] = {{"ski.prp", 4}, {"throne.prp", 4}, {"boxonhead.prp", 1}};
  for (const auto& f : files)
  {
    const PropsInScene::OpenResult result = PropsInScene::readPropFile(example(f.name));
    QVERIFY2(result.ok(), f.name);
    QCOMPARE(result.props.size(), f.count);
  }
  // the first prop of ski.prp: "0 4.5 -1.4 -12.5 1 1 35 0 0 0 10"
  const PropRecord first = PropsInScene::readPropFile(example("ski.prp")).props[0];
  QCOMPARE(first.type, 0);
  QCOMPARE(first.position[0], 4.5);
  QCOMPARE(first.position[1], -1.4);
  QCOMPARE(first.position[2], -12.5);
  QCOMPARE(first.scale[2], 35.0);
  QCOMPARE(first.attachment, 10);

  // into a scene: the props get the usual names
  PropManager scene(1);
  for (const PropRecord& record : PropsInScene::readPropFile(example("ski.prp")).props)
    QVERIFY(PropsInScene::addRecord(scene, record, {}));
  QCOMPARE(scene.count(), 4);
  for (int i = 0; i < 4; i++) QCOMPARE(scene.at(i)->name(), QStringLiteral("Box %1").arg(i));
  QCOMPARE(scene.at(3)->isAttached(), 23u);
  QCOMPARE(scene.at(3)->position(), QVector3D(0, -3, 3.8f));

  // a file from before attachments (10 values) opens as not attached
  QTemporaryDir dir;
  const QString old = dir.filePath(QStringLiteral("old.prp"));
  QFile file(old);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("1 0 0 1 2 2 2 0 0 0\n");
  file.close();
  const PropsInScene::OpenResult result = PropsInScene::readPropFile(old);
  QVERIFY(result.ok());
  QCOMPARE(result.props.size(), 1);
  QCOMPARE(result.props[0].type, 1);
  QCOMPARE(result.props[0].attachment, 0);
}

void TestPropsInFile::propFileHasNoNames()
{
  // a .prp file stays the same format: no name in the file, and the name of a record is not written
  PropManager props(1);
  fill(props);
  const QByteArray text = PropFile::write(PropsInScene::recordsOf(props));
  QVERIFY(!text.contains("Chair"));
  QCOMPARE(text.count('\n'), 3);
  const PropFile::Result read = PropFile::parse(text);
  QVERIFY(read.ok());
  QCOMPARE(read.props->size(), 3);
  QVERIFY((*read.props)[0].name.isEmpty());
  QCOMPARE((*read.props)[1].attachment, 12);
}

void TestPropsInFile::badPropFileChangesNothing()
{
  QTemporaryDir dir;
  const QString bad = dir.filePath(QStringLiteral("bad.prp"));
  QFile file(bad);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("0 0 0 0 1 1 1 0 0 0 0\n9 0 0 0 1 1 1 0 0 0 0\n");
  file.close();
  const PropsInScene::OpenResult result = PropsInScene::readPropFile(bad);
  QVERIFY(!result.ok());
  QVERIFY(result.props.isEmpty());
  QVERIFY(result.error.contains(QStringLiteral("Line 2")));

  const PropsInScene::OpenResult missing = PropsInScene::readPropFile(dir.filePath(QStringLiteral("missing.prp")));
  QVERIFY(!missing.ok());
}

void TestPropsInFile::propNameChecks()
{
  // a name already taken gets the usual numbered name, so two props never share a name
  PropManager scene(1);
  PropRecord one;
  one.name = QStringLiteral("Hat");
  QCOMPARE(PropsInScene::addRecord(scene, one, {})->name(), QStringLiteral("Hat"));
  QCOMPARE(PropsInScene::addRecord(scene, one, {})->name(), QStringLiteral("Box 0"));

  // a name with quotes and non-ASCII letters is kept exactly
  PropRecord odd;
  odd.name = QStringLiteral("Hatten \"min\" \xC3\xA6\xC3\xB8\xC3\xA5");
  odd.type = 1;
  const QByteArray text = Dingle::write(*Dingle::parse(readFile(example("wave.dingle"))).animation, QJsonObject(), QStringLiteral("PinglyMotion"), {odd});
  const Dingle::Result read = Dingle::parse(text);
  QVERIFY2(read.ok(), qPrintable(read.error));
  QCOMPARE(read.props.size(), 1);
  QCOMPARE(read.props[0].name, odd.name);
  QCOMPARE(read.props[0].type, 1);
}

void TestPropsInFile::unknownShapeIsSkippedAndCounted()
{
  QByteArray text = Dingle::write(*Dingle::parse(readFile(example("wave.dingle"))).animation, QJsonObject(),
                                  QStringLiteral("PinglyMotion"), {PropRecord(), PropRecord()});
  // the second prop becomes a shape a later version might add
  const int at = text.lastIndexOf("\"type\": \"box\"");
  QVERIFY(at > 0);
  text.replace(at, 13, "\"type\": \"cube2\"");
  const Dingle::Result read = Dingle::parse(text);
  QVERIFY2(read.ok(), qPrintable(read.error));
  QCOMPARE(read.props.size(), 1);
  QCOMPARE(read.ignoredKeys, 1);
}

void TestPropsInFile::badPropsListsAreRefused_data()
{
  QTest::addColumn<QByteArray>("props");
  QTest::newRow("not a list") << QByteArray("5");
  QTest::newRow("a prop that is not an object") << QByteArray("[1]");
  QTest::newRow("no type") << QByteArray("[{\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("type is a number") << QByteArray("[{\"type\":0,\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("no position") << QByteArray("[{\"type\":\"box\",\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("two numbers") << QByteArray("[{\"type\":\"box\",\"position\":[0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("text in a number") << QByteArray("[{\"type\":\"box\",\"position\":[0,\"x\",0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("too large") << QByteArray("[{\"type\":\"box\",\"position\":[0,2e6,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("attachment below 0") << QByteArray("[{\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0],\"attachment\":-1}]");
  QTest::newRow("mesh without a file") << QByteArray("[{\"type\":\"mesh\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("mesh file is a number") << QByteArray("[{\"type\":\"mesh\",\"mesh\":5,\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("mesh file of another kind") << QByteArray("[{\"type\":\"mesh\",\"mesh\":\"chair.dae\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("mesh file with a control character") << QByteArray("[{\"type\":\"mesh\",\"mesh\":\"a\\nb.glb\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("mesh file too long") << (QByteArray("[{\"type\":\"mesh\",\"mesh\":\"") + QByteArray(1100, 'a') + ".glb\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("worn is not true or false") << QByteArray("[{\"type\":\"mesh\",\"mesh\":\"a.glb\",\"worn\":1,\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("attachment past the limit") << QByteArray("[{\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0],\"attachment\":10001}]");
  QTest::newRow("attachment not whole") << QByteArray("[{\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0],\"attachment\":1.5}]");
  QTest::newRow("name is a number") << QByteArray("[{\"name\":4,\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("name too long") << ("[{\"name\":\"" + QByteArray(129, 'a') + "\",\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
  QTest::newRow("same key twice") << QByteArray("[{\"type\":\"box\",\"type\":\"box\",\"position\":[0,0,0],\"scale\":[1,1,1],\"rotation\":[0,0,0]}]");
}

void TestPropsInFile::badPropsListsAreRefused()
{
  QFETCH(QByteArray, props);
  QByteArray text = readFile(example("wave.dingle"));
  QVERIFY(text.contains("\"camera\": null,"));
  text.replace("\"camera\": null,", "\"camera\": null, \"props\": " + props + ",");
  const Dingle::Result read = Dingle::parse(text);
  QVERIFY2(!read.ok(), "the file was accepted");
  QVERIFY(!read.error.isEmpty());
  QVERIFY(read.props.isEmpty());
}

void TestPropsInFile::tooManyProps()
{
  const Dingle::Result base = Dingle::parse(readFile(example("wave.dingle")));
  QList<PropRecord> props;
  for (int i = 0; i < PropFile::MAX_PROPS; i++) props << PropRecord();
  const QByteArray full = Dingle::write(*base.animation, QJsonObject(), QStringLiteral("PinglyMotion"), props);
  const Dingle::Result read = Dingle::parse(full);
  QVERIFY2(read.ok(), qPrintable(read.error));
  QCOMPARE(read.props.size(), PropFile::MAX_PROPS);
  // one more is not written, so a saved file always opens
  props << PropRecord();
  QCOMPARE(Dingle::write(*base.animation, QJsonObject(), QStringLiteral("PinglyMotion"), props), full);
}

void TestPropsInFile::fileOpenKnowsPropFiles()
{
  QVERIFY(PropsInScene::isPropFileName(QStringLiteral("ski.prp")));
  QVERIFY(PropsInScene::isPropFileName(QStringLiteral("/a/b/SKI.PRP")));
  QVERIFY(!PropsInScene::isPropFileName(QStringLiteral("ski.dingle")));
  QVERIFY(!PropsInScene::isPropFileName(QStringLiteral("prp")));
  // the Open dialog lists them, and the window routes them and saves the props with the animation
  QFile window(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindowfile.cpp"));
  QVERIFY(window.open(QIODevice::ReadOnly));
  const QString source = QString::fromUtf8(window.readAll());
  QVERIFY(source.contains(QStringLiteral("if(!file.isEmpty() && PropsInScene::isPropFileName(file))")));
  // Save and Save As pass the file being written, so a mesh prop's path is relative to it (WP-10 A1)
  QCOMPARE(source.count(QStringLiteral("storePropsInAnimation(currentFile);")), 1);
  QCOMPARE(source.count(QStringLiteral("storePropsInAnimation(file);")), 1);
  QVERIFY(source.contains(QStringLiteral("showProps(anim->props(),currentFile);")));
  QCOMPARE(source.count(QStringLiteral("showPropsOfOpenedFile();")), 2);
  const QString mainSource = WindowSource::read(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindow.cpp"));
  QVERIFY(!mainSource.isEmpty());
  QVERIFY(mainSource.contains(QStringLiteral("(*.dingle *.avm *.bvh *.prp)")));
  QVERIFY(mainSource.contains(QStringLiteral("w->storePropsInAnimation(path);")));
}

// File > Save Props: the overwrite question is about the file that is written (with .prp), and a file
// that cannot be written says so instead of doing nothing (audit 18 Dec 2026)
void TestPropsInFile::savePropsAsksAboutTheRightNameAndNeverFailsSilently()
{
  QCOMPARE(PropsInScene::withPrpEnding(QStringLiteral("/a/ski")), QStringLiteral("/a/ski.prp"));
  QCOMPARE(PropsInScene::withPrpEnding(QStringLiteral("/a/ski.prp")), QStringLiteral("/a/ski.prp"));
  QCOMPARE(PropsInScene::withPrpEnding(QStringLiteral("/a/SKI.PRP")), QStringLiteral("/a/SKI.PRP"));
  QCOMPARE(PropsInScene::withPrpEnding(QStringLiteral("/a/ski.dingle")), QStringLiteral("/a/ski.dingle.prp"));

  PropManager props(1);
  fill(props);
  const QList<PropRecord> records = PropsInScene::recordsOf(props);
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("ski.prp"));
  QCOMPARE(PropsInScene::writePropFile(path, records), QString());
  const PropsInScene::OpenResult again = PropsInScene::readPropFile(path);
  QVERIFY2(again.ok(), qPrintable(again.error));
  QCOMPARE(again.props.size(), records.size());

  // a folder that is not there: an error for the user, and no file
  const QString nowhere = dir.filePath(QStringLiteral("missing/ski.prp"));
  const QString error = PropsInScene::writePropFile(nowhere, records);
  QVERIFY(!error.isEmpty());
  QVERIFY(error.contains(QStringLiteral("could not be saved")));
  QVERIFY(!QFile::exists(nowhere));

  // the window uses both and shows the error; the old check looked at the name without .prp
  QFile window(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src/pinglymotionwindowfile.cpp"));
  QVERIFY(window.open(QIODevice::ReadOnly));
  const QString source = QString::fromUtf8(window.readAll());
  QVERIFY(source.contains(QStringLiteral("fileName=PropsInScene::withPrpEnding(fileName);")));
  QVERIFY(source.contains(QStringLiteral("if(!checkFileOverwrite(QFileInfo(fileName))) return;")));
  QVERIFY(source.contains(QStringLiteral("PropsInScene::writePropFile(fileName,")));
  QVERIFY(!source.contains(QStringLiteral("file.write(PropFile::write(records))")));
}

// a mesh prop is saved with its file relative to the .dingle file, and opens again with the same file
void TestPropsInFile::meshPropSavedWithRelativePath()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString mesh = dir.filePath(QStringLiteral("meshes/stool.glb"));
  PropManager props(1);
  Prop* stool = props.addProp(Prop::MeshShape, {}, 0, 1, 2, 3, 15.7, 17.7, 15.7, 0, 45, 0, QStringLiteral("stool"));
  QVERIFY(stool);
  QCOMPARE(stool->name(), QStringLiteral("stool"));
  stool->setMeshFile(mesh);
  // a second prop of the same file gets the next name of that file
  Prop* again = props.addProp(Prop::MeshShape, {}, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, QStringLiteral("stool"));
  QCOMPARE(again->name(), QStringLiteral("stool 0"));
  again->setMeshFile(mesh);

  BVH bvh;
  Animation anim(&bvh);
  anim.setNumberOfFrames(5);
  const QString file = dir.filePath(QStringLiteral("scene.dingle"));
  anim.setProps(PropsInScene::withStoredMeshPaths(PropsInScene::recordsOf(props), file));
  QCOMPARE(anim.props()[0].meshFile, QStringLiteral("meshes/stool.glb"));
  const Animation::SaveResult saved = anim.saveBVH(file);
  QVERIFY2(saved.ok(), qPrintable(saved.error));
  const QByteArray text = readFile(file);
  QVERIFY(text.contains("\"type\": \"mesh\", \"mesh\": \"meshes/stool.glb\""));

  BVH bvh2;
  Animation opened(&bvh2, file);
  QCOMPARE(opened.props().size(), 2);
  QCOMPARE(opened.props()[0].type, PropFile::MESH_TYPE);
  QCOMPARE(opened.props()[0].meshFile, QStringLiteral("meshes/stool.glb"));
  sameRecords(opened.props(), anim.props());
  PropManager scene(1);
  for (PropRecord record : opened.props())
  {
    record.meshFile = PropsInScene::resolvedMeshPath(record.meshFile, file);
    QVERIFY(PropsInScene::addRecord(scene, record, {}));
  }
  QCOMPARE(scene.at(0)->propType(), Prop::MeshShape);
  QCOMPARE(scene.at(0)->meshFile(), QDir::cleanPath(mesh));
  QCOMPARE(scene.at(0)->rotation(), QVector3D(0, 45, 0));
  // an older program skips the unknown shape "mesh" and says so (the rule for new shapes)
  QVERIFY(text.contains("\"type\": \"mesh\""));
}

void TestPropsInFile::meshPathHelpers()
{
  QTemporaryDir dir;
  const QString doc = dir.filePath(QStringLiteral("anims/walk.dingle"));
  // next to the file, below it and above it
  QCOMPARE(PropsInScene::storedMeshPath(dir.filePath("anims/chair.glb"), doc), QStringLiteral("chair.glb"));
  QCOMPARE(PropsInScene::storedMeshPath(dir.filePath("anims/m/chair.obj"), doc), QStringLiteral("m/chair.obj"));
  QCOMPARE(PropsInScene::storedMeshPath(dir.filePath("meshes/chair.gltf"), doc), QStringLiteral("../meshes/chair.gltf"));
  QCOMPARE(PropsInScene::resolvedMeshPath(QStringLiteral("../meshes/chair.gltf"), doc), QDir::cleanPath(dir.filePath("meshes/chair.gltf")));
  QCOMPARE(PropsInScene::resolvedMeshPath(QStringLiteral("chair.glb"), doc), QDir::cleanPath(dir.filePath("anims/chair.glb")));
  // no document yet: the path stays as it is; an absolute path stays absolute
  QCOMPARE(PropsInScene::storedMeshPath(dir.filePath("chair.glb"), QString()), dir.filePath("chair.glb"));
  QCOMPARE(PropsInScene::resolvedMeshPath(dir.filePath("chair.glb"), doc), dir.filePath("chair.glb"));
  QCOMPARE(PropsInScene::resolvedMeshPath(QStringLiteral("chair.glb"), QString()), QStringLiteral("chair.glb"));
  QCOMPARE(PropsInScene::storedMeshPath(QString(), doc), QString());
  // only mesh props are changed
  PropRecord box;
  box.meshFile = QStringLiteral("not used");
  QCOMPARE(PropsInScene::withStoredMeshPaths({box}, doc)[0].meshFile, QStringLiteral("not used"));
}

// the old .prp file knows four shapes: a mesh prop is written as a box
void TestPropsInFile::meshPropInOldPropFileIsABox()
{
  PropRecord mesh;
  mesh.type = PropFile::MESH_TYPE;
  mesh.meshFile = QStringLiteral("chair.glb");
  const PropFile::Result read = PropFile::parse(PropFile::write({mesh}));
  QVERIFY2(read.ok(), qPrintable(read.error));
  QCOMPARE(read.props->size(), 1);
  QCOMPARE(read.props->at(0).type, 0);
  QVERIFY(read.props->at(0).meshFile.isEmpty());
}

// a worn mesh prop keeps "worn" through Save and Open; a mesh that is not worn and the other
// shapes write no "worn", so their files stay as before; "worn" on another shape is not used
void TestPropsInFile::wornMeshPropIsKept()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  PropManager props(1);
  Prop* sleeve = props.addProp(Prop::MeshShape, {}, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, QStringLiteral("sleeve"));
  sleeve->setMeshFile(dir.filePath(QStringLiteral("sleeve.glb")));
  sleeve->setWorn(true);
  Prop* stool = props.addProp(Prop::MeshShape, {}, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, QStringLiteral("stool"));
  stool->setMeshFile(dir.filePath(QStringLiteral("stool.glb")));
  props.addProp(Prop::Box, {}, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, QString());

  BVH bvh;
  Animation anim(&bvh);
  anim.setNumberOfFrames(5);
  const QString file = dir.filePath(QStringLiteral("scene.dingle"));
  anim.setProps(PropsInScene::withStoredMeshPaths(PropsInScene::recordsOf(props), file));
  QVERIFY(anim.props()[0].worn);
  QVERIFY(!anim.props()[1].worn);
  const Animation::SaveResult saved = anim.saveBVH(file);
  QVERIFY2(saved.ok(), qPrintable(saved.error));
  const QByteArray text = readFile(file);
  QCOMPARE(text.count("\"worn\": true"), 1);
  QVERIFY(text.contains("\"attachment\": 0, \"worn\": true}"));

  BVH bvh2;
  Animation opened(&bvh2, file);
  QCOMPARE(opened.props().size(), 3);
  sameRecords(opened.props(), anim.props());
  PropManager scene(1);
  for (const PropRecord& record : opened.props()) QVERIFY(PropsInScene::addRecord(scene, record, {}));
  QVERIFY(scene.at(0)->worn());
  QVERIFY(!scene.at(1)->worn());
  QVERIFY(!scene.at(2)->worn());

  // "worn" on a box is read but not used
  QByteArray boxWorn = text;
  boxWorn.replace("\"type\": \"mesh\", \"mesh\": \"sleeve.glb\"", "\"type\": \"box\"");
  const QString other = dir.filePath(QStringLiteral("box.dingle"));
  QFile out(other);
  QVERIFY(out.open(QIODevice::WriteOnly));
  out.write(boxWorn);
  out.close();
  BVH bvh3;
  Animation boxes(&bvh3, other);
  QCOMPARE(boxes.props().size(), 3);
  QVERIFY(!boxes.props()[0].worn);
}

QTEST_MAIN(TestPropsInFile)
#include "tst_propsinfile.moc"

