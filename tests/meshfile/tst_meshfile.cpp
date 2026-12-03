/*
 * PinglyMotion - tests of the mesh file reader (src/meshfile.*, GltfImport::readMesh; WP-10 A1)
 *
 * .obj and .glb/.gltf shapes are read into triangles, fitted into the box -0.5..0.5 with their
 * real size kept, and broken or unsafe files are refused with a reason. The example meshes in
 * examples/meshes are read too.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

#include <cstring>

#include "gltfimport.h"
#include "mesh.h"
#include "meshfile.h"

namespace
{
  // a small glTF file built in memory
  struct Gltf
  {
    QByteArray bin;
    QJsonArray views,accessors,nodes,meshes;
    QJsonObject extraRoot;

    int addView(const QByteArray& bytes)
    {
      while(bin.size()%4) bin.append('\0');
      views.append(QJsonObject{{"buffer",0},{"byteOffset",bin.size()},{"byteLength",bytes.size()}});
      bin+=bytes;
      return views.size()-1;
    }

    int addFloats(const std::vector<float>& values)
    {
      QByteArray bytes(int(values.size()*4),'\0');
      for(size_t i=0;i<values.size();i++)
      {
        quint32 bits;
        std::memcpy(&bits,&values[i],4);
        qToLittleEndian(bits,reinterpret_cast<uchar*>(bytes.data()+i*4));
      }
      accessors.append(QJsonObject{{"bufferView",addView(bytes)},{"componentType",5126},
                                   {"count",int(values.size())/3},{"type","VEC3"}});
      return accessors.size()-1;
    }

    int addIndices(const std::vector<quint16>& values)
    {
      QByteArray bytes(int(values.size()*2),'\0');
      for(size_t i=0;i<values.size();i++) qToLittleEndian(values[i],reinterpret_cast<uchar*>(bytes.data()+i*2));
      accessors.append(QJsonObject{{"bufferView",addView(bytes)},{"componentType",5123},
                                   {"count",int(values.size())},{"type","SCALAR"}});
      return accessors.size()-1;
    }

    QJsonObject json(const QJsonValue& uri=QJsonValue::Undefined) const
    {
      QJsonObject root=extraRoot;
      root["asset"]=QJsonObject{{"version","2.0"}};
      QJsonObject buffer{{"byteLength",bin.size()}};
      if(!uri.isUndefined()) buffer["uri"]=uri;
      root["buffers"]=QJsonArray{buffer};
      root["bufferViews"]=views;
      root["accessors"]=accessors;
      if(!nodes.isEmpty()) root["nodes"]=nodes;
      if(!meshes.isEmpty()) root["meshes"]=meshes;
      return root;
    }

    QByteArray glb() const
    {
      QByteArray j=QJsonDocument(json()).toJson(QJsonDocument::Compact);
      while(j.size()%4) j.append(' ');
      QByteArray b=bin;
      while(b.size()%4) b.append('\0');
      QByteArray out;
      auto put=[&](quint32 v) { uchar c[4]; qToLittleEndian(v,c); out.append(reinterpret_cast<const char*>(c),4); };
      put(0x46546C67); put(2); put(quint32(12+8+j.size()+8+b.size()));
      put(quint32(j.size())); put(0x4E4F534A); out+=j;
      put(quint32(b.size())); put(0x004E4942); out+=b;
      return out;
    }

    QByteArray embedded() const
    {
      return QJsonDocument(json("data:application/octet-stream;base64,"+QString::fromLatin1(bin.toBase64()))).toJson();
    }
  };

  // one quad (two triangles) 2 m wide (x) and 1 m high (y), flat in z, with normals +z
  Gltf quad()
  {
    Gltf g;
    const int pos=g.addFloats({-1,0,0, 1,0,0, 1,1,0, -1,1,0});
    const int nor=g.addFloats({0,0,1, 0,0,1, 0,0,1, 0,0,1});
    const int ind=g.addIndices({0,1,2, 0,2,3});
    g.meshes.append(QJsonObject{{"primitives",QJsonArray{QJsonObject{
      {"attributes",QJsonObject{{"POSITION",pos},{"NORMAL",nor}}},{"indices",ind}}}}});
    g.nodes.append(QJsonObject{{"mesh",0}});
    return g;
  }

  QString examples() { return QStringLiteral(PINGLYMOTION_SOURCE_DIR)+"/examples/meshes/"; }

  bool inBox(const MeshFile::Shape& s)
  {
    for(float v : s.vertices) if(v<-0.5001f || v>0.5001f) return false;
    return true;
  }
}

class TestMeshFile : public QObject
{
  Q_OBJECT

private slots:
  void objTriangleAndQuad()
  {
    const QByteArray obj="# a comment\no Thing\nv 0 0 0\nv 2 0 0\nv 2 1 0\nv 0 1 0\nvn 0 0 1\nvt 0 0\ns off\n"
                         "f 1//1 2//1 3//1\nf 1/1/1 2/1/1 3/1/1 4/1/1\n";
    const MeshFile::Result r=MeshFile::readObj(obj);
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(r.shape->triangleCount(),3);
    QCOMPARE(r.shape->vertices.size(),r.shape->normals.size());
    QVERIFY(inBox(*r.shape));
    // 2 m wide, 1 m high, flat in z (the smallest size)
    QCOMPARE(r.shape->size.x(),2.0f);
    QCOMPARE(r.shape->size.y(),1.0f);
    QCOMPARE(r.shape->size.z(),float(MeshFile::MIN_SIZE_METRES));
    // a flat side stays at 0, the normal stays +z
    QCOMPARE(r.shape->vertices[2],0.0f);
    QCOMPARE(r.shape->normals[2],1.0f);
    QVERIFY(r.shape->notes.isEmpty());
  }

  void objFormsAndNegativeCorners()
  {
    // v, v/t and negative numbers (from the end); no normals: each face gets its own
    const QByteArray obj="v 0 0 0\r\nv 1 0 0\r\nv 0 1 0\r\nv 0 0 1\r\nf -4 -3 -2\r\nf 1/1 2/1 4/1\r\n";
    const MeshFile::Result r=MeshFile::readObj(obj);
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(r.shape->triangleCount(),2);
    // the first face lies in z = const: its normal points along z
    QVERIFY(qAbs(r.shape->normals[2])>0.99f);
  }

  void objPolygonIsCut()
  {
    QByteArray obj;
    for(int i=0;i<6;i++) obj+=QByteArray("v ")+QByteArray::number(std::cos(i))+" "+QByteArray::number(std::sin(i))+" 0\n";
    obj+="f 1 2 3 4 5 6\nl 1 2\n";
    const MeshFile::Result r=MeshFile::readObj(obj);
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(r.shape->triangleCount(),4);
    QCOMPARE(r.shape->notes.size(),1);   // the line "l" was skipped
  }

  void objRefused_data()
  {
    QTest::addColumn<QByteArray>("obj");
    QTest::addColumn<QString>("part");
    QTest::newRow("empty") << QByteArray() << "empty";
    QTest::newRow("no faces") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\n") << "no faces";
    QTest::newRow("bad number") << QByteArray("v 0 x 0\n") << "not a usable number";
    QTest::newRow("nan") << QByteArray("v 0 nan 0\n") << "not a usable number";
    QTest::newRow("too far") << QByteArray("v 0 1e9 0\n") << "not a usable number";
    QTest::newRow("short vertex") << QByteArray("v 0 1\n") << "three numbers";
    QTest::newRow("two corners") << QByteArray("v 0 0 0\nv 1 0 0\nf 1 2\n") << "at least three corners";
    QTest::newRow("missing corner") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n") << "does not exist";
    QTest::newRow("corner zero") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n") << "does not exist";
    QTest::newRow("negative too far") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -1 -2 -4\n") << "does not exist";
    QTest::newRow("missing normal") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1//1 2//1 3//1\n") << "normal that does not exist";
    QTest::newRow("huge number") << QByteArray("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 99999999999999 2 3\n") << "does not exist";
  }

  void objRefused()
  {
    QFETCH(QByteArray,obj);
    QFETCH(QString,part);
    const MeshFile::Result r=MeshFile::readObj(obj);
    QVERIFY(!r.ok());
    QVERIFY2(r.error.contains(part),qPrintable(r.error));
  }

  void objTooManyCorners()
  {
    QByteArray obj="v 0 0 0\nv 1 0 0\nv 0 1 0\nf";
    for(int i=0;i<MeshFile::MAX_FACE_CORNERS+1;i++) obj+=" 1";
    obj+="\n";
    const MeshFile::Result r=MeshFile::readObj(obj);
    QVERIFY(!r.ok());
    QVERIFY2(r.error.contains("more than"),qPrintable(r.error));
  }

  void glbQuad()
  {
    const MeshFile::Result r=MeshFile::read(quad().glb());
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(r.shape->triangleCount(),2);
    QCOMPARE(r.shape->size.x(),2.0f);
    QCOMPARE(r.shape->size.y(),1.0f);
    QVERIFY(inBox(*r.shape));
    QCOMPARE(r.shape->normals[2],1.0f);
  }

  void gltfEmbeddedQuad()
  {
    const MeshFile::Result r=MeshFile::read(quad().embedded());
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(r.shape->triangleCount(),2);
  }

  void nodeTransformIsUsed()
  {
    // the node doubles the size and turns the quad a quarter round y: 2 m wide becomes 4 m deep
    Gltf g=quad();
    const QQuaternion q=QQuaternion::fromAxisAndAngle(0,1,0,90);
    g.nodes[0]=QJsonObject{{"mesh",0},{"scale",QJsonArray{2,2,2}},{"rotation",QJsonArray{q.x(),q.y(),q.z(),q.scalar()}}};
    const GltfImport::MeshResult raw=GltfImport::readMesh(g.glb());
    QVERIFY2(raw.ok(),qPrintable(raw.error));
    const MeshFile::Result r=MeshFile::read(g.glb());
    QVERIFY2(r.ok(),qPrintable(r.error));
    QVERIFY(qAbs(r.shape->size.z()-4.0f)<1e-4f);
    QVERIFY(qAbs(r.shape->size.y()-2.0f)<1e-4f);
    QCOMPARE(r.shape->size.x(),float(MeshFile::MIN_SIZE_METRES));
    // the normal turned with the node: it points along x now
    QVERIFY(qAbs(qAbs(r.shape->normals[0])-1.0f)<1e-4f);
  }

  void childNodesAndScene()
  {
    // the scene names node 0; its child (node 1) holds the mesh, moved 10 m up; node 2 is not in the scene
    Gltf g=quad();
    g.nodes=QJsonArray{QJsonObject{{"children",QJsonArray{1}}},
                       QJsonObject{{"mesh",0},{"translation",QJsonArray{0,10,0}}},
                       QJsonObject{{"mesh",0},{"translation",QJsonArray{0,-50,0}}}};
    g.extraRoot["scenes"]=QJsonArray{QJsonObject{{"nodes",QJsonArray{0}}}};
    g.extraRoot["scene"]=0;
    const GltfImport::MeshResult r=GltfImport::readMesh(g.glb());
    QVERIFY2(r.ok(),qPrintable(r.error));
    QCOMPARE(int(r.mesh->positions.size()),2*9);
    for(size_t i=1;i<r.mesh->positions.size();i+=3) QVERIFY(r.mesh->positions[i]>=10.0f);
  }

  void stripAndFan()
  {
    Gltf g;
    const int pos=g.addFloats({0,0,0, 1,0,0, 0,1,0, 1,1,0, 0,2,0});
    g.meshes.append(QJsonObject{{"primitives",QJsonArray{QJsonObject{{"attributes",QJsonObject{{"POSITION",pos}}},{"mode",5}},
                                                         QJsonObject{{"attributes",QJsonObject{{"POSITION",pos}}},{"mode",6}},
                                                         QJsonObject{{"attributes",QJsonObject{{"POSITION",pos}}},{"mode",1}}}}});
    g.nodes.append(QJsonObject{{"mesh",0}});
    const GltfImport::MeshResult r=GltfImport::readMesh(g.glb());
    QVERIFY2(r.ok(),qPrintable(r.error));
    // 3 triangles from the strip, 3 from the fan; the lines are skipped with a note
    QCOMPARE(int(r.mesh->positions.size()),6*9);
    QCOMPARE(r.mesh->notes.size(),1);
  }

  void skinnedMeshStandsStill()
  {
    Gltf g=quad();
    g.nodes=QJsonArray{QJsonObject{{"mesh",0},{"skin",0},{"translation",QJsonArray{0,100,0}}},QJsonObject{{"name","bone"}}};
    g.extraRoot["skins"]=QJsonArray{QJsonObject{{"joints",QJsonArray{1}}}};
    const GltfImport::MeshResult r=GltfImport::readMesh(g.glb());
    QVERIFY2(r.ok(),qPrintable(r.error));
    // the node's own place is not used for a skinned mesh (glTF rule)
    for(size_t i=1;i<r.mesh->positions.size();i+=3) QVERIFY(r.mesh->positions[i]<=1.0f);
    QCOMPARE(r.mesh->notes.size(),1);
    QVERIFY(r.mesh->notes[0].contains("standing still"));
  }

  void gltfRefused_data()
  {
    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<QString>("part");

    Gltf noMesh=quad();
    noMesh.meshes=QJsonArray();
    noMesh.nodes=QJsonArray{QJsonObject{}};
    QTest::newRow("no mesh") << noMesh.glb() << "no mesh";

    Gltf draco=quad();
    QJsonObject prim=draco.meshes[0].toObject()["primitives"].toArray()[0].toObject();
    prim["extensions"]=QJsonObject{{"KHR_draco_mesh_compression",QJsonObject{}}};
    draco.meshes[0]=QJsonObject{{"primitives",QJsonArray{prim}}};
    QTest::newRow("draco") << draco.glb() << "Draco";

    Gltf badIndex=quad();
    badIndex.addIndices({0,1,9});
    QJsonObject p2=badIndex.meshes[0].toObject()["primitives"].toArray()[0].toObject();
    p2["indices"]=badIndex.accessors.size()-1;
    badIndex.meshes[0]=QJsonObject{{"primitives",QJsonArray{p2}}};
    QTest::newRow("corner that does not exist") << badIndex.glb() << "does not exist";

    Gltf notWhole=quad();
    notWhole.addIndices({0,1,2,3});
    QJsonObject p3=notWhole.meshes[0].toObject()["primitives"].toArray()[0].toObject();
    p3["indices"]=notWhole.accessors.size()-1;
    notWhole.meshes[0]=QJsonObject{{"primitives",QJsonArray{p3}}};
    QTest::newRow("not whole triangles") << notWhole.glb() << "whole triangles";

    Gltf noPositions=quad();
    noPositions.meshes[0]=QJsonObject{{"primitives",QJsonArray{QJsonObject{{"attributes",QJsonObject{}}}}}};
    QTest::newRow("no positions") << noPositions.glb() << "no corner positions";

    Gltf fewNormals=quad();
    const int few=fewNormals.addFloats({0,0,1});
    QJsonObject p4=fewNormals.meshes[0].toObject()["primitives"].toArray()[0].toObject();
    QJsonObject attributes=p4["attributes"].toObject();
    attributes["NORMAL"]=few;
    p4["attributes"]=attributes;
    fewNormals.meshes[0]=QJsonObject{{"primitives",QJsonArray{p4}}};
    QTest::newRow("too few normals") << fewNormals.glb() << "one normal per corner";

    Gltf outside=quad();
    QJsonObject view=outside.views[0].toObject();
    view["byteLength"]=8;
    outside.views[0]=view;
    QTest::newRow("outside its view") << outside.glb() << "outside";

    // a .gltf whose data lies in another file: never opened
    Gltf external=quad();
    QTest::newRow("external file") << QJsonDocument(external.json("stool.bin")).toJson() << "";
  }

  void gltfRefused()
  {
    QFETCH(QByteArray,data);
    QFETCH(QString,part);
    const MeshFile::Result r=MeshFile::read(data);
    QVERIFY(!r.ok());
    QVERIFY(!r.error.isEmpty());
    QVERIFY2(r.error.contains(part),qPrintable(r.error));
  }

  void exampleStool()
  {
    // the same stool in three files: 0.40 m wide and deep, 0.45 m high
    for(const char* name : {"stool.glb","stool.gltf","stool.obj"})
    {
      const MeshFile::Result r=MeshFile::readFile(examples()+name);
      QVERIFY2(r.ok(),qPrintable(QString::fromLatin1(name)+": "+r.error));
      QCOMPARE(r.shape->triangleCount(),5*6*2);
      QVERIFY(qAbs(r.shape->size.x()-0.40f)<1e-4f);
      QVERIFY(qAbs(r.shape->size.y()-0.45f)<1e-4f);
      QVERIFY(qAbs(r.shape->size.z()-0.40f)<1e-4f);
      QVERIFY(inBox(*r.shape));
      QVERIFY(r.shape->notes.isEmpty());
    }
  }

  void readFileLimits()
  {
    QVERIFY(MeshFile::readFile(examples()+"does-not-exist.glb").error.contains("not found"));
    QTemporaryDir dir;
    QFile empty(dir.filePath("empty.obj"));
    QVERIFY(empty.open(QIODevice::WriteOnly));
    empty.close();
    QVERIFY(MeshFile::readFile(dir.filePath("empty.obj")).error.contains("empty"));
  }

  void fileNamesAndFilter()
  {
    QVERIFY(MeshFile::isMeshFileName("chair.GLB"));
    QVERIFY(MeshFile::isMeshFileName("C/x/chair.gltf"));
    QVERIFY(MeshFile::isMeshFileName("chair.obj"));
    QVERIFY(!MeshFile::isMeshFileName("chair.dae"));
    QVERIFY(!MeshFile::isMeshFileName("chair"));
    QVERIFY(MeshFile::fileFilter().contains("*.glb"));
  }

  void meshFromShape()
  {
    const MeshFile::Result r=MeshFile::readFile(examples()+"stool.glb");
    QVERIFY(r.ok());
    const Mesh a(r.shape->vertices,r.shape->normals);
    const Mesh b(r.shape->vertices,r.shape->normals);
    QCOMPARE(a.drawVertices().size(),int(r.shape->vertices.size()));
    QCOMPARE(a.drawNormals().size(),int(r.shape->normals.size()));
    QCOMPARE(a.drawVertices()[5],r.shape->vertices[5]);
    // two meshes never share a revision number (the 3D view keys its buffers by address and revision)
    QVERIFY(a.revision()!=b.revision());
  }
};

QTEST_GUILESS_MAIN(TestMeshFile)
#include "tst_meshfile.moc"
