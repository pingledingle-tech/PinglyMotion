/*
 * PinglyMotion - tests of meshes that bend with the skeleton (WP-10 A2)
 *
 * GltfImport::readRiggedMesh reads the skinned meshes of a .glb/.gltf file with their joints and
 * weights and refuses broken files with a reason; WornMesh::fromRigged finds the Second Life joint
 * of every joint name, turns a file that faces another way and puts its pelvis on the program's;
 * WornMeshes reads a file once and AvatarSkin bends the result with the skeleton. The example
 * examples/meshes/sleeve.glb (tools/make_example_meshes.py) is read end to end.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

#include <cmath>
#include <cstring>

#include "avatarskin.h"
#include "gltfimport.h"
#include "wornmesh.h"
#include "wornmeshes.h"

namespace
{
  const QString dataPath=QStringLiteral(PINGLYMOTION_SOURCE_DIR "/bin/data");
  const QString sleeveFile=QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/meshes/sleeve.glb");

  QByteArray readAll(const QString& name)
  {
    QFile file(name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  // a small skinned glTF file built in memory: one triangle bound to two joints
  struct Rig
  {
    QByteArray bin;
    QJsonArray views,accessors;
    QJsonObject attributes;

    int addView(const QByteArray& bytes)
    {
      while(bin.size()%4) bin.append('\0');
      views.append(QJsonObject{{"buffer",0},{"byteOffset",bin.size()},{"byteLength",bytes.size()}});
      bin+=bytes;
      return views.size()-1;
    }
    int addFloats(const std::vector<float>& values,const char* type,int perItem)
    {
      QByteArray bytes(int(values.size()*4),'\0');
      for(size_t i=0;i<values.size();i++)
      {
        quint32 bits;
        std::memcpy(&bits,&values[i],4);
        qToLittleEndian(bits,reinterpret_cast<uchar*>(bytes.data()+i*4));
      }
      accessors.append(QJsonObject{{"bufferView",addView(bytes)},{"componentType",5126},
                                   {"count",int(values.size())/perItem},{"type",type}});
      return accessors.size()-1;
    }
    int addBytes(const std::vector<quint8>& values,bool normalized=false)
    {
      QByteArray bytes(reinterpret_cast<const char*>(values.data()),int(values.size()));
      QJsonObject a{{"bufferView",addView(bytes)},{"componentType",5121},{"count",int(values.size())/4},{"type","VEC4"}};
      if(normalized) a["normalized"]=true;
      accessors.append(a);
      return accessors.size()-1;
    }

    // joints: four per corner; weights: four per corner
    QByteArray build(const std::vector<quint8>& joints,const std::vector<float>& weights,bool withWeights=true,
                     bool normalizedJoints=false,const QStringList& names={"mShoulderLeft","mElbowLeft"})
    {
      attributes["POSITION"]=addFloats({0.2f,1.4f,0.0f, 0.4f,1.4f,0.0f, 0.3f,1.5f,0.0f},"VEC3",3);
      attributes["JOINTS_0"]=addBytes(joints,normalizedJoints);
      if(withWeights) attributes["WEIGHTS_0"]=addFloats(weights,"VEC4",4);
      QJsonArray nodes;
      nodes.append(QJsonObject{{"name",names.value(0)},{"translation",QJsonArray{0.15,1.4,0.0}},{"children",QJsonArray{1}}});
      nodes.append(QJsonObject{{"name",names.value(1)},{"translation",QJsonArray{0.25,0.0,0.0}}});
      nodes.append(QJsonObject{{"name","Mesh"},{"mesh",0},{"skin",0}});
      QJsonObject root{
        {"asset",QJsonObject{{"version","2.0"}}},
        {"scene",0},
        {"scenes",QJsonArray{QJsonObject{{"nodes",QJsonArray{0,2}}}}},
        {"nodes",nodes},
        {"skins",QJsonArray{QJsonObject{{"joints",QJsonArray{0,1}}}}},
        {"meshes",QJsonArray{QJsonObject{{"primitives",QJsonArray{QJsonObject{{"attributes",attributes}}}}}}},
        {"accessors",accessors},
        {"bufferViews",views},
        {"buffers",QJsonArray{QJsonObject{{"byteLength",bin.size()},
                                          {"uri",QString("data:application/octet-stream;base64,")+QString::fromLatin1(bin.toBase64())}}}}};
      return QJsonDocument(root).toJson(QJsonDocument::Compact);
    }
  };

  // RiggedMeshData by hand: one triangle per joint, each corner fully on that joint
  GltfImport::RiggedMeshData handMade(const QStringList& names,const QVector<int>& parents,const QVector<QVector3D>& bind)
  {
    GltfImport::RiggedMeshData d;
    d.nodeNames=names;
    d.nodeParents=parents;
    for(int j=0;j<names.size();j++)
    {
      d.jointNodes << j;
      d.jointBindPositions << bind.value(j);
      for(int c=0;c<3;c++)
      {
        const QVector3D p=bind.value(j)+QVector3D(0.01f*c,0.01f*(c==2),0.0f);
        d.positions.insert(d.positions.end(),{p.x(),p.y(),p.z()});
        d.normals.insert(d.normals.end(),{0.0f,0.0f,1.0f});
        d.joints.insert(d.joints.end(),{quint16(j),0,0,0});
        d.weights.insert(d.weights.end(),{1.0f,0.0f,0.0f,0.0f});
      }
    }
    return d;
  }

  QHash<QString,QString> knownNames()
  {
    AvatarSkin skin;
    if(!skin.loadSkeleton(dataPath).ok()) return {};
    return skin.jointNameLookup();
  }
}

class TestWornMesh : public QObject
{
  Q_OBJECT

private slots:
  void readsTheSleeve();
  void staticReaderStillReadsTheSleeve();
  void fileWithoutSkinIsRefused();
  void brokenRigsAreRefused();
  void cornerWithoutWeightFollowsItsFirstJoint();
  void jointNames();
  void unknownJointsFollowTheirParent();
  void noKnownJointIsRefused();
  void turnsToFaceTheFront_data();
  void turnsToFaceTheFront();
  void pelvisIsMovedToTheFigure();
  void bigMeshesAreSplitIntoParts();
  void sleeveBendsWithTheElbow();
  void cacheAndErrors();
  void bodyStillLoads();
};

void TestWornMesh::readsTheSleeve()
{
  const QByteArray data=readAll(sleeveFile);
  QVERIFY(!data.isEmpty());
  const GltfImport::RiggedResult read=GltfImport::readRiggedMesh(data);
  QVERIFY2(read.ok(),qPrintable(read.error));
  const GltfImport::RiggedMeshData& m=*read.mesh;
  QCOMPARE(m.triangleCount(),8*12*2);
  QCOMPARE(m.jointNodes.size(),9);
  QCOMPARE(m.nodeNames.value(m.jointNodes[4]),QStringLiteral("mShoulderLeft"));
  QCOMPARE(m.joints.size(),m.positions.size()/3*4);
  for(size_t c=0;c<m.weights.size()/4;c++)
  {
    const float sum=m.weights[c*4]+m.weights[c*4+1]+m.weights[c*4+2]+m.weights[c*4+3];
    QVERIFY(std::fabs(sum-1.0f)<1e-5f);
  }
  // the bind matrices give the joints' places: the left shoulder 6.44 inches left of the middle
  QVERIFY(std::fabs(m.jointBindPositions[4].x()-6.443504f/39.3700787f)<1e-4f);
  QVERIFY(std::fabs(m.jointBindPositions[0].y()-1.067015f)<1e-4f);
  QVERIFY(m.notes.isEmpty());
}

void TestWornMesh::staticReaderStillReadsTheSleeve()
{
  const GltfImport::MeshResult read=GltfImport::readMesh(readAll(sleeveFile));
  QVERIFY2(read.ok(),qPrintable(read.error));
  QCOMPARE(int(read.mesh->positions.size()/9),8*12*2);
  QVERIFY(read.mesh->notes.join(' ').contains(QStringLiteral("bend with a skeleton")));
}

void TestWornMesh::fileWithoutSkinIsRefused()
{
  const GltfImport::RiggedResult read=GltfImport::readRiggedMesh(readAll(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/meshes/stool.glb")));
  QVERIFY(!read.ok());
  QVERIFY(read.error.contains(QStringLiteral("no skeleton weights")));
  QVERIFY(!GltfImport::readRiggedMesh(QByteArray()).ok());
  QVERIFY(!GltfImport::readRiggedMesh(QByteArray("{not json")).ok());
}

void TestWornMesh::brokenRigsAreRefused()
{
  const std::vector<float> w={1,0,0,0, 1,0,0,0, 0.5f,0.5f,0,0};
  {
    Rig rig;
    const GltfImport::RiggedResult ok=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 1,0,0,0, 0,1,0,0},w));
    QVERIFY2(ok.ok(),qPrintable(ok.error));
    QCOMPARE(ok.mesh->triangleCount(),1);
  }
  {
    // a joint the skin does not have
    Rig rig;
    const GltfImport::RiggedResult bad=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 5,0,0,0, 0,1,0,0},w));
    QVERIFY(!bad.ok());
    QVERIFY(bad.error.contains(QStringLiteral("joint that the skin does not have")));
  }
  {
    Rig rig;
    const GltfImport::RiggedResult bad=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 1,0,0,0, 0,1,0,0},w,false));
    QVERIFY(!bad.ok());
    QVERIFY(bad.error.contains(QStringLiteral("no joint weights")));
  }
  {
    Rig rig;
    const GltfImport::RiggedResult bad=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 1,0,0,0, 0,1,0,0},w,true,true));
    QVERIFY(!bad.ok());
  }
  {
    // too few joint sets for the corners
    Rig rig;
    const GltfImport::RiggedResult bad=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 1,0,0,0},w));
    QVERIFY(!bad.ok());
  }
}

void TestWornMesh::cornerWithoutWeightFollowsItsFirstJoint()
{
  Rig rig;
  const GltfImport::RiggedResult read=GltfImport::readRiggedMesh(rig.build({0,0,0,0, 1,0,0,0, 1,0,0,0},{1,0,0,0, 0,0,0,0, 2,2,0,0}));
  QVERIFY2(read.ok(),qPrintable(read.error));
  const GltfImport::RiggedMeshData& m=*read.mesh;
  QVERIFY(m.notes.join(' ').contains(QStringLiteral("no weight")));
  QCOMPARE(m.weights[4],1.0f);
  QCOMPARE(int(m.joints[4]),1);
  // weights are made to add up to 1
  QCOMPARE(m.weights[8],0.5f);
  QCOMPARE(m.weights[9],0.5f);
}

void TestWornMesh::jointNames()
{
  const QHash<QString,QString> known=knownNames();
  QVERIFY(!known.isEmpty());
  QCOMPARE(WornMesh::slName(QStringLiteral("mShoulderLeft"),known),QStringLiteral("mShoulderLeft"));
  QCOMPARE(WornMesh::slName(QStringLiteral("MSHOULDERLEFT"),known),QStringLiteral("mShoulderLeft"));
  QCOMPARE(WornMesh::slName(QStringLiteral("lForeArm"),known),QStringLiteral("mElbowLeft"));
  QCOMPARE(WornMesh::slName(QStringLiteral("hip"),known),QStringLiteral("mPelvis"));
  QCOMPARE(WornMesh::slName(QStringLiteral("L_UPPER_ARM"),known),QStringLiteral("mShoulderLeft"));
  QCOMPARE(WornMesh::slName(QStringLiteral("BELLY"),known),QStringLiteral("mTorso"));
  QCOMPARE(WornMesh::slName(QStringLiteral("mHandIndex1Left"),known),QStringLiteral("mHandIndex1Left"));
  QCOMPARE(WornMesh::slName(QStringLiteral("Bone.001"),known),QString());
  QCOMPARE(WornMesh::slName(QString(),known),QString());
  QCOMPARE(WornMesh::collisionVolumeJoint(QStringLiteral("r_foot")),QStringLiteral("mAnkleRight"));
}

void TestWornMesh::unknownJointsFollowTheirParent()
{
  const QHash<QString,QString> known=knownNames();
  const GltfImport::RiggedMeshData d=handMade({"mPelvis","lForeArm","Bone.001","Bone.002"},{-1,0,1,2},
                                              {{0,1.067f,0},{0.4f,1.5f,0},{0.5f,1.5f,0},{0.6f,1.5f,0}});
  const WornMesh::Result r=WornMesh::fromRigged(d,known);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.mesh->joints,QStringList({"mPelvis","mElbowLeft"}));
  QVERIFY(r.notes.join(' ').contains(QStringLiteral("nearest known joint")));
  // every corner of the last triangle follows mElbowLeft fully
  const PMMesh::Part& part=r.mesh->parts[0];
  QCOMPARE(part.vertices.size(),12);
  QCOMPARE(int(part.joints[11*4]),1);
  QCOMPARE(part.weights[11*4],1.0f);
}

void TestWornMesh::noKnownJointIsRefused()
{
  const GltfImport::RiggedMeshData d=handMade({"Root","Bone.001"},{-1,0},{{0,1,0},{0,1.5f,0}});
  const WornMesh::Result r=WornMesh::fromRigged(d,knownNames());
  QVERIFY(!r.ok());
  QVERIFY(r.error.contains(QStringLiteral("Second Life joint names")));
  // incomplete data is refused, not read past its end
  GltfImport::RiggedMeshData broken=d;
  broken.weights.pop_back();
  QVERIFY(!WornMesh::fromRigged(broken,knownNames()).ok());
}

void TestWornMesh::turnsToFaceTheFront_data()
{
  QTest::addColumn<QVector3D>("leftHip");    // where the left hip is, from the pelvis, in the file
  QTest::addColumn<int>("quarters");
  QTest::newRow("left is +x (Blender front -Y)") << QVector3D(0.1f,0,0) << 0;
  QTest::newRow("left is +z") << QVector3D(0,0,0.1f) << 1;
  QTest::newRow("left is -x (faces the back)") << QVector3D(-0.1f,0,0) << 2;
  QTest::newRow("left is -z") << QVector3D(0,0,-0.1f) << 3;
}

void TestWornMesh::turnsToFaceTheFront()
{
  QFETCH(QVector3D,leftHip);
  QFETCH(int,quarters);
  const QVector3D pelvis(0,1.067015f,0);
  const GltfImport::RiggedMeshData d=handMade({"mPelvis","mHipLeft","mHipRight"},{-1,0,0},{pelvis,pelvis+leftHip,pelvis-leftHip});
  const WornMesh::Result r=WornMesh::fromRigged(d,knownNames());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.quarterTurns,quarters);
  QCOMPARE(quarters!=0,r.notes.join(' ').contains(QStringLiteral("turned")));
  // after the turn the left hip's triangle is on the figure's left: +y in Second Life axes
  const QVector3D hip=r.mesh->parts[0].vertices[3];
  QVERIFY2(hip.y()>0.09f && std::fabs(hip.x())<0.03f,qPrintable(QString("%1 %2 %3").arg(hip.x()).arg(hip.y()).arg(hip.z())));
  QVERIFY(std::fabs(hip.z()-1.067015f)<0.02f);
}

void TestWornMesh::pelvisIsMovedToTheFigure()
{
  // a rig with its pelvis at the origin of the scene (not 1.07 m above the feet)
  const GltfImport::RiggedMeshData d=handMade({"mPelvis","mTorso"},{-1,0},{{0,0,0},{0,0.084f,0}});
  const WornMesh::Result r=WornMesh::fromRigged(d,knownNames());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QVERIFY(r.notes.join(' ').contains(QStringLiteral("moved to fit")));
  QVERIFY(std::fabs(r.mesh->parts[0].vertices[0].z()-1.067015f)<1e-4f);
  QVERIFY(std::fabs(r.mesh->parts[0].vertices[3].z()-(1.067015f+0.084f))<1e-4f);
}

void TestWornMesh::bigMeshesAreSplitIntoParts()
{
  GltfImport::RiggedMeshData d=handMade({"mPelvis"},{-1},{{0,1.067f,0}});
  const size_t triangles=30000;   // 90000 corners: more than one part of 65535
  for(size_t t=1;t<triangles;t++)
  {
    for(int c=0;c<3;c++)
    {
      d.positions.insert(d.positions.end(),{0.001f*c,1.0f,0.0f});
      d.normals.insert(d.normals.end(),{0,0,1});
      d.joints.insert(d.joints.end(),{0,0,0,0});
      d.weights.insert(d.weights.end(),{1,0,0,0});
    }
  }
  const WornMesh::Result r=WornMesh::fromRigged(d,knownNames());
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.mesh->parts.size(),2);
  QCOMPARE(r.mesh->parts[0].vertices.size(),WornMesh::MAX_PART_VERTICES);
  QCOMPARE(r.mesh->parts[0].vertices.size()+r.mesh->parts[1].vertices.size(),int(triangles*3));
  QCOMPARE(int(r.mesh->parts[1].indices.last()),r.mesh->parts[1].vertices.size()-1);
}

void TestWornMesh::sleeveBendsWithTheElbow()
{
  WornMeshes meshes(dataPath);
  const WornMeshes::Loaded loaded=meshes.load(sleeveFile);
  QVERIFY2(loaded.ok(),qPrintable(loaded.error));
  AvatarSkin& skin=*loaded.skin;
  QVERIFY(skin.isLoaded());
  // the joints are named as in the BVH files
  const QStringList& names=skin.jointNames();
  QVERIFY(names.contains(QStringLiteral("lShldr")));
  QVERIFY(names.contains(QStringLiteral("lForeArm")));
  const int elbow=names.indexOf(QStringLiteral("lForeArm"));

  // the rest pose: every joint at its rest place, nothing turned
  QVector<QMatrix4x4> rest;
  for(int j=0;j<names.size();j++)
  {
    QMatrix4x4 m;
    m.translate(skin.restPosition(j));
    rest << m;
  }
  skin.skin(rest);
  QVector<QVector3D> before;
  for(const AvatarSkin::Part& part : skin.parts()) before+=part.vertices;
  QCOMPARE(before.size(),8*12*2*3);
  // the sleeve is round the left arm: left of the middle (+x in BVH axes), at shoulder height
  float minX=1e9f,maxX=-1e9f;
  for(const QVector3D& v : before) { minX=qMin(minX,v.x()); maxX=qMax(maxX,v.x()); }
  QVERIFY(minX>6.0f && maxX<24.5f);

  // the elbow bends 90 degrees round the up axis: the forearm moves, the upper arm stays
  QVector<QMatrix4x4> bent=rest;
  bent[elbow].rotate(90.0f,0,1,0);
  skin.skin(bent);
  QVector<QVector3D> after;
  for(const AvatarSkin::Part& part : skin.parts()) after+=part.vertices;
  int stayed=0,moved=0;
  const float elbowX=skin.restPosition(elbow).x();
  for(int i=0;i<before.size();i++)
  {
    const float distance=(after[i]-before[i]).length();
    if(before[i].x()<elbowX-3.0f) { QVERIFY(distance<1e-3f); stayed++; }
    if(before[i].x()>elbowX+6.0f) { QVERIFY(distance>4.0f); moved++; }
  }
  QVERIFY(stayed>0 && moved>0);
}

void TestWornMesh::cacheAndErrors()
{
  WornMeshes meshes(dataPath);
  QVERIFY(!meshes.load(QString()).ok());
  const WornMeshes::Loaded obj=meshes.load(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/meshes/stool.obj"));
  QVERIFY(!obj.ok());
  QVERIFY(obj.error.contains(QStringLiteral(".obj")));
  QVERIFY(!meshes.load(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/meshes/stool.glb")).ok());
  QVERIFY(!meshes.load(QStringLiteral("/no/such/folder/coat.glb")).ok());
  const int failures=meshes.count();
  // the same file twice: one reading, the same skin
  const WornMeshes::Loaded first=meshes.load(sleeveFile);
  const WornMeshes::Loaded second=meshes.load(sleeveFile);
  QVERIFY(first.ok());
  QCOMPARE(first.skin.data(),second.skin.data());
  QCOMPARE(meshes.count(),failures+1);

  // a copy that changes on the disk is read again
  QTemporaryDir dir;
  const QString copy=dir.filePath(QStringLiteral("sleeve.glb"));
  QVERIFY(QFile::copy(sleeveFile,copy));
  const WornMeshes::Loaded a=meshes.load(copy);
  QVERIFY(a.ok());
  QFile file(copy);
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("not a mesh");
  file.close();
  const WornMeshes::Loaded b=meshes.load(copy);
  QVERIFY(!b.ok());
  // a skin's revision is its own: two skins never share one
  QVERIFY(first.skin->restRevision()!=a.skin->restRevision());
  // no data folder: a clear error
  WornMeshes nowhere(QStringLiteral("/no/such/data"));
  QVERIFY(!nowhere.load(sleeveFile).ok());
}

void TestWornMesh::bodyStillLoads()
{
  AvatarSkin body;
  const AvatarSkin::Result result=body.load(dataPath);
  QVERIFY2(result.ok(),qPrintable(result.error));
  QVERIFY(body.isLoaded());
  QVERIFY(body.jointNames().contains(QStringLiteral("hip")));
}

QTEST_GUILESS_MAIN(TestWornMesh)
#include "tst_wornmesh.moc"
