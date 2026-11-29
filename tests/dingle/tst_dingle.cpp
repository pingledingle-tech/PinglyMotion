/*
 * PinglyMotion - tests of the .dingle reader and writer (src/dingle.*, issue #26)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

#include <cmath>

#include "animfile.h"
#include "dingle.h"
#include "easing.h"

namespace
{
  const char* const KEY0="{\"frame\":0,\"values\":[0,0,0],\"easeIn\":false,\"easeOut\":false}";

  // a small animation: 4 joints (root with position, a chest with an end site, a thigh)
  QByteArray sample()
  {
    return QByteArray(
      "{\"format\":\"dingle\",\"version\":1,\"generator\":\"test\","
      "\"timing\":{\"frames\":11,\"frameTime\":0.1},\"figure\":\"male\",\"scale\":1.5,"
      "\"loop\":{\"in\":2,\"out\":9},"
      "\"skeleton\":["
      "{\"name\":\"hip\",\"kind\":\"root\",\"parent\":-1,\"offset\":[0,0,0],"
        "\"channels\":[\"Xposition\",\"Yposition\",\"Zposition\",\"Zrotation\",\"Xrotation\",\"Yrotation\"]},"
      "{\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0,\"offset\":[0,1.25,0],"
        "\"channels\":[\"Zrotation\",\"Xrotation\",\"Yrotation\"]},"
      "{\"name\":\"Site\",\"kind\":\"endsite\",\"parent\":1,\"offset\":[0,1,0],\"channels\":[]},"
      "{\"name\":\"lThigh\",\"kind\":\"joint\",\"parent\":0,\"offset\":[1,0,0],"
        "\"channels\":[\"Zrotation\",\"Xrotation\",\"Yrotation\"]}],"
      "\"tracks\":["
      "{\"joint\":0,\"rotation\":["
        "{\"frame\":0,\"values\":[0,0,0],\"easeIn\":false,\"easeOut\":false},"
        "{\"frame\":5,\"values\":[10,20,30],\"easeIn\":false,\"easeOut\":true},"
        "{\"frame\":10,\"values\":[10,0,-30],\"easeIn\":true,\"easeOut\":false}],"
       "\"position\":["
        "{\"frame\":0,\"values\":[0,0,0],\"easeIn\":false,\"easeOut\":false},"
        "{\"frame\":10,\"values\":[10,20,30],\"easeIn\":false,\"easeOut\":false}]},"
      "{\"joint\":1,\"rotation\":["+QByteArray(KEY0)+
        ",{\"frame\":10,\"values\":[10,10,10],\"easeIn\":false,\"easeOut\":false}]},"
      "{\"joint\":3,\"rotation\":[{\"frame\":0,\"values\":[1,2,3],\"easeIn\":false,\"easeOut\":false}]}],"
      "\"camera\":null,\"extensions\":{\"addon\":{\"b\":2,\"a\":[1,2]}}}");
  }

  QByteArray mutate(QByteArray text,const QByteArray& from,const QByteArray& to)
  {
    if(text.count(from)!=1) qFatal("the test text has %d copies of %s",static_cast<int>(text.count(from)),from.constData());
    return text.replace(from,to);
  }

  QByteArray readFile(const QString& path)
  {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  // 'count' joints in a chain, each the child of the one before, no channels
  QByteArray chain(int count)
  {
    QByteArray text="{\"format\":\"dingle\",\"version\":1,\"timing\":{\"frames\":1,\"frameTime\":0.1},\"skeleton\":[";
    for(int i=0;i<count;i++)
    {
      if(i>0) text+=",";
      text+="{\"name\":\"j"+QByteArray::number(i)+"\",\"kind\":\""+(i==0 ? "root" : "joint")+"\",\"parent\":"+
            QByteArray::number(i-1)+",\"offset\":[0,0,0],\"channels\":[]}";
    }
    return text+"],\"tracks\":[]}";
  }
}

class TestDingle : public QObject
{
  Q_OBJECT

private slots:
  void readsTheSample();
  void derivesTheFramesInBetween();
  void roundTrip();
  void outputIsByteStable();
  void writesBvhAnimationsAsKeyFrames();
  void keepsExtensions();
  void countsUnknownKeys();
  void newerVersionIsRefused();
  void badFiles_data();
  void badFiles();
  void limits();
  void corpus();
  void avmFilesGoThroughTheWriter();
  void storedEasingRoundTrip();
  void oldFileHasNoStoredEasing();
  void propsCorpusFiles();
  void unknownEasingFallsBackToEven();
  void storedEasingShapesTheFramesInBetween();
  void storedEasingOnPositionKeys();
  void customCurveRoundTrip();
  void customCurveShapesTheFramesInBetween();
  void badCustomCurveFallsBackToEven();
  void customCurveWinsOverNamedChoice();
  void roundTripOfEdgeNumbersAndText_data();
  void roundTripOfEdgeNumbersAndText();
};

void TestDingle::readsTheSample()
{
  const Dingle::Result r=Dingle::parse(sample());
  QVERIFY2(r.ok(),qPrintable(r.error));
  const AnimFile::Animation& a=*r.animation;
  QCOMPARE(a.frames,11);
  QCOMPARE(a.frameTime,0.1);
  QCOMPARE(a.figure,AnimFile::FIGURE_MALE);
  QCOMPARE(a.avatarScale,1.5f);
  QCOMPARE(a.loopIn,2);
  QCOMPARE(a.loopOut,9);
  QCOMPARE(a.joints.size(),4);
  QCOMPARE(a.valuesPerFrame,12);
  QCOMPARE(a.joints[1].depth,1);
  QCOMPARE(a.joints[2].depth,2);
  QCOMPARE(a.joints[3].firstValue,9);
  QCOMPARE(a.joints[0].keys.size(),3);
  QVERIFY(a.joints[0].keys[1].easeOut && !a.joints[0].keys[1].easeIn);
  QVERIFY(a.joints[0].keys[2].easeIn);
  QCOMPARE(a.positionKeys.size(),2);
  QVERIFY(a.hasPositionKeys);
  QCOMPARE(a.joints[2].keys.size(),1);   // an end site gets frame 0
  QCOMPARE(r.ignoredKeys,0);
  QCOMPARE(a.values.size(),static_cast<size_t>(11*12));
}

void TestDingle::derivesTheFramesInBetween()
{
  const AnimFile::Animation a=*Dingle::parse(sample()).animation;
  // position of the root: linear from (0,0,0) at frame 0 to (10,20,30) at frame 10
  QCOMPARE(a.position(0,5),QVector3D(5,10,15));
  QCOMPARE(a.position(0,10),QVector3D(10,20,30));
  // Zrotation of the root: linear 0 to 10 over frames 0..5, then 10 to 10
  QCOMPARE(a.value(1,3),2.0f);
  QCOMPARE(a.value(5,3),10.0f);
  QCOMPARE(a.value(8,3),10.0f);
  // Xrotation: 20 at frame 5 to 0 at frame 10, eased out of frame 5 (sine curve in the first half)
  const double step=3.1415/5.0;
  QCOMPARE(a.value(6,4),static_cast<float>(20.0+(0.5-cos(step*1.0)/2)*(-20.0)));
  QCOMPARE(a.value(7,4),static_cast<float>(20.0+(0.5-cos(step*2.0)/2)*(-20.0)));
  // third frame after the key is in the second half: easeIn of frame 10 is set, so it is eased too
  QCOMPARE(a.value(8,4),static_cast<float>(20.0+(0.5-cos(step*3.0)/2)*(-20.0)));
  // the chest, joint 1: linear from 0 to 10 over 10 frames
  QCOMPARE(a.value(5,6),5.0f);
  // a joint with one key keeps its value in every frame
  for(int frame=0;frame<a.frames;frame++) QCOMPARE(a.rotation(3,frame),QVector3D(2,3,1));
}

void TestDingle::roundTrip()
{
  const Dingle::Result first=Dingle::parse(sample());
  QVERIFY(first.ok());
  const QByteArray written=Dingle::write(*first.animation,first.extensions,"PinglyMotion test");
  const Dingle::Result second=Dingle::parse(written);
  QVERIFY2(second.ok(),qPrintable(second.error));
  QVERIFY(Dingle::equal(*first.animation,*second.animation));
  QCOMPARE(second.ignoredKeys,0);
  QCOMPARE(second.extensions,first.extensions);
}

void TestDingle::outputIsByteStable()
{
  const Dingle::Result first=Dingle::parse(sample());
  const QByteArray one=Dingle::write(*first.animation,first.extensions);
  const Dingle::Result again=Dingle::parse(one);
  QVERIFY(again.ok());
  const QByteArray two=Dingle::write(*again.animation,again.extensions);
  QCOMPARE(two,one);
  QVERIFY(one.endsWith("}\n"));
  // the fixed key order
  const char* order[]={"\"format\"","\"version\"","\"generator\"","\"timing\"","\"figure\"","\"scale\"","\"loop\"",
                       "\"skeleton\"","\"tracks\"","\"camera\"","\"extensions\""};
  qsizetype last=-1;
  for(const char* key : order)
  {
    const qsizetype at=one.indexOf(key);
    QVERIFY2(at>last,key);
    last=at;
  }
  // floats with 9 significant digits
  AnimFile::Animation a=*first.animation;
  a.values[3]=0.1f;
  QVERIFY(Dingle::write(a).isEmpty()==false);
  const QByteArray with=Dingle::write(a);
  const Dingle::Result back=Dingle::parse(with);
  QVERIFY(back.ok());
  QCOMPARE(back.animation->value(0,3),0.1f);   // exact after the round trip
  QVERIFY(with.contains("0.100000001"));
}

void TestDingle::writesBvhAnimationsAsKeyFrames()
{
  AnimFile::Animation a=*Dingle::parse(sample()).animation;
  a.format=AnimFile::Format::Bvh;
  a.positionKeys.clear();
  for(AnimFile::Joint& joint : a.joints) joint.keys.clear();
  const Dingle::Result r=Dingle::parse(Dingle::write(a));
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->joints[0].keys.size(),11);
  QCOMPARE(r.animation->positionKeys.size(),11);
  QCOMPARE(r.animation->values,a.values);
}

void TestDingle::keepsExtensions()
{
  const Dingle::Result r=Dingle::parse(sample());
  QCOMPARE(r.extensions.value("addon").toObject().value("b").toInt(),2);
  const QByteArray written=Dingle::write(*r.animation,r.extensions);
  QVERIFY(written.contains("\"extensions\": {\"addon\":{\"a\":[1,2],\"b\":2}}"));
  // a duplicate key inside "extensions" is not checked
  const Dingle::Result dup=Dingle::parse(mutate(sample(),"\"b\":2","\"b\":2,\"b\":3"));
  QVERIFY2(dup.ok(),qPrintable(dup.error));
  // too large
  QByteArray big=sample();
  big=mutate(big,"\"extensions\":{","\"extensions\":{\"big\":\""+QByteArray(1100000,'x')+"\",");
  const Dingle::Result r2=Dingle::parse(big);
  QVERIFY(!r2.ok());
  QVERIFY(!r2.error.isEmpty());
}

void TestDingle::countsUnknownKeys()
{
  QByteArray text=sample();
  text=mutate(text,"\"generator\":\"test\",","\"generator\":\"test\",\"extra\":1,");
  text=mutate(text,"\"frameTime\":0.1}","\"frameTime\":0.1,\"other\":true}");
  text=mutate(text,"\"joint\":3,","\"joint\":3,\"note\":\"x\",");
  text=mutate(text,"\"camera\":null","\"camera\":{\"keys\":[]}");
  const Dingle::Result r=Dingle::parse(text);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.ignoredKeys,4);
  // a curve of a type this version does not know is counted (and falls back to Even)
  const Dingle::Result curve=Dingle::parse(mutate(sample(),"{\"frame\":5,","{\"frame\":5,\"curve\":{\"type\":\"bezier\"},"));
  QVERIFY2(curve.ok(),qPrintable(curve.error));
  QCOMPARE(curve.ignoredKeys,1);
}

void TestDingle::newerVersionIsRefused()
{
  const Dingle::Result r=Dingle::parse(mutate(sample(),"\"version\":1","\"version\":2"));
  QVERIFY(!r.ok());
  QVERIFY(r.newerVersion);
  QVERIFY(r.error.contains("newer version of PinglyMotion"));
  // even when the rest of the file is something this version cannot read
  const Dingle::Result r2=Dingle::parse("{\"format\":\"dingle\",\"version\":99,\"skeleton\":5}");
  QVERIFY(r2.newerVersion);
  QVERIFY(!Dingle::parse(sample()).newerVersion);
}

void TestDingle::badFiles_data()
{
  QTest::addColumn<QByteArray>("text");

  auto bad=[](const char* name,const QByteArray& text) { QTest::newRow(name) << text; };
  auto change=[&](const char* name,const QByteArray& from,const QByteArray& to) { bad(name,mutate(sample(),from,to)); };

  bad("empty",QByteArray());
  bad("not json",QByteArray("HIERARCHY\nROOT hip\n"));
  bad("array",QByteArray("[1,2,3]"));
  bad("truncated",sample().left(sample().size()/2));
  bad("trailing text",sample()+"x");
  bad("byte order mark",QByteArray("\xEF\xBB\xBF")+sample());
  bad("invalid utf8",mutate(sample(),"\"test\"","\"te\xFF\xFEst\""));
  bad("overlong utf8",mutate(sample(),"\"test\"","\"te\xC0\x80st\""));
  bad("cut utf8 at the end",sample()+"\xE2\x82");
  bad("nan as text",mutate(sample(),"{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[\"NaN\",20,30]"));
  bad("nan literal",mutate(sample(),"{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[NaN,20,30]"));
  bad("infinity",mutate(sample(),"{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[1e999,20,30]"));
  bad("too big for a float",mutate(sample(),"{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[1e300,20,30]"));
  bad("deep nesting",QByteArray(40,'[')+QByteArray(40,']'));
  bad("deep nesting in extensions",mutate(sample(),"{\"b\":2,\"a\":[1,2]}",QByteArray(20,'[')+QByteArray(20,']')));

  change("wrong format","\"format\":\"dingle\"","\"format\":\"avm\"");
  change("no format","\"format\":\"dingle\",","");
  change("no version","\"version\":1,","");
  change("version 0","\"version\":1","\"version\":0");
  change("version negative","\"version\":1","\"version\":-1");
  change("version fraction","\"version\":1","\"version\":1.5");
  change("version text","\"version\":1","\"version\":\"1\"");

  change("no timing","\"timing\":{\"frames\":11,\"frameTime\":0.1},","");
  change("frames 0","\"frames\":11","\"frames\":0");
  change("frames negative","\"frames\":11","\"frames\":-3");
  change("frames fraction","\"frames\":11","\"frames\":10.5");
  change("frames too many","\"frames\":11","\"frames\":10001");
  change("frames huge","\"frames\":11","\"frames\":99999999999999");
  change("frame time 0","\"frameTime\":0.1","\"frameTime\":0");
  change("frame time too long","\"frameTime\":0.1","\"frameTime\":11");
  change("frame time text","\"frameTime\":0.1","\"frameTime\":\"0.1\"");
  change("figure unknown","\"figure\":\"male\"","\"figure\":\"cat\"");
  change("scale 0","\"scale\":1.5","\"scale\":0");
  change("scale negative","\"scale\":1.5","\"scale\":-1");
  change("scale too large","\"scale\":1.5","\"scale\":11");
  change("loop out past the end","\"out\":9","\"out\":12");
  change("loop in below -1","\"in\":2","\"in\":-2");
  change("loop in fraction","\"in\":2","\"in\":2.5");
  change("loop not an object","\"loop\":{\"in\":2,\"out\":9}","\"loop\":5");
  change("extensions not an object","\"extensions\":{\"addon\":{\"b\":2,\"a\":[1,2]}}","\"extensions\":[1]");

  change("no skeleton","\"skeleton\":[","\"bones\":[");
  change("empty skeleton",
         "\"skeleton\":[{\"name\":\"hip\",\"kind\":\"root\",\"parent\":-1,\"offset\":[0,0,0],"
         "\"channels\":[\"Xposition\",\"Yposition\",\"Zposition\",\"Zrotation\",\"Xrotation\",\"Yrotation\"]},",
         "\"skeleton\":[],\"x\":[");
  change("parent is a later joint","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":2");
  change("parent is itself","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":1");
  change("parent below -1","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":-2");
  change("second root","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0","\"name\":\"chest\",\"kind\":\"root\",\"parent\":0");
  change("joint without parent","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":0","\"name\":\"chest\",\"kind\":\"joint\",\"parent\":-1");
  change("first joint not a root","\"name\":\"hip\",\"kind\":\"root\"","\"name\":\"hip\",\"kind\":\"joint\"");
  change("not depth first","\"Yrotation\"]}],\"tracks\"",
         "\"Yrotation\"]},{\"name\":\"x\",\"kind\":\"joint\",\"parent\":1,\"offset\":[0,0,0],\"channels\":[]}],\"tracks\"");
  change("child of an end site","\"name\":\"lThigh\",\"kind\":\"joint\",\"parent\":0","\"name\":\"lThigh\",\"kind\":\"joint\",\"parent\":2");
  change("unknown kind","\"kind\":\"endsite\"","\"kind\":\"leaf\"");
  change("empty name","\"name\":\"chest\"","\"name\":\"\"");
  change("name with control character","\"name\":\"chest\"","\"name\":\"ch\\u0007est\"");
  change("name too long","\"name\":\"chest\"","\"name\":\""+QByteArray(129,'a')+"\"");
  change("name is a number","\"name\":\"chest\"","\"name\":7");
  change("offset has 2 numbers","\"offset\":[0,1.25,0]","\"offset\":[0,1.25]");
  change("offset has text","\"offset\":[0,1.25,0]","\"offset\":[0,\"x\",0]");
  change("unknown channel","\"Yrotation\"]},{\"name\":\"chest\"","\"Wrotation\"]},{\"name\":\"chest\"");
  change("channel twice","\"Yrotation\"]},{\"name\":\"chest\"","\"Zrotation\"]},{\"name\":\"chest\"");
  change("7 channels","\"channels\":[\"Xposition\",\"Yposition\",\"Zposition\",\"Zrotation\",\"Xrotation\",\"Yrotation\"]",
         "\"channels\":[\"Xposition\",\"Yposition\",\"Zposition\",\"Zrotation\",\"Xrotation\",\"Yrotation\",\"Yrotation\"]");
  change("end site with a channel","\"kind\":\"endsite\",\"parent\":1,\"offset\":[0,1,0],\"channels\":[]",
         "\"kind\":\"endsite\",\"parent\":1,\"offset\":[0,1,0],\"channels\":[\"Xrotation\"]");

  change("no tracks","\"tracks\":[","\"trax\":[");
  change("track twice","{\"joint\":3,","{\"joint\":1,\"rotation\":["+QByteArray(KEY0)+"]},{\"joint\":3,");
  change("track joint out of range","{\"joint\":3,","{\"joint\":4,");
  change("track joint negative","{\"joint\":3,","{\"joint\":-1,");
  change("track joint fraction","{\"joint\":3,","{\"joint\":3.5,");
  change("missing rotation keys","{\"joint\":3,\"rotation\":","{\"joint\":3,\"rotatio\":");
  change("missing position keys","\"position\":[","\"positio\":[");
  change("position on a joint without position channels","{\"joint\":3,\"rotation\"",
         "{\"joint\":3,\"position\":[{\"frame\":0,\"values\":[1],\"easeIn\":false,\"easeOut\":false}],\"rotation\"");
  change("no keys","\"joint\":3,\"rotation\":[{\"frame\":0,\"values\":[1,2,3],\"easeIn\":false,\"easeOut\":false}]",
         "\"joint\":3,\"rotation\":[]");
  change("first key not at frame 0","\"joint\":3,\"rotation\":[{\"frame\":0,","\"joint\":3,\"rotation\":[{\"frame\":1,");
  change("negative key frame","{\"frame\":5,","{\"frame\":-5,");
  change("key frame fraction","{\"frame\":5,","{\"frame\":5.5,");
  change("key frame past the end","{\"frame\":10,\"values\":[10,0,-30]","{\"frame\":11,\"values\":[10,0,-30]");
  change("key frames not sorted","{\"frame\":5,\"values\":[10,20,30]","{\"frame\":12,\"values\":[10,20,30]");
  change("key frame twice","{\"frame\":10,\"values\":[10,0,-30]","{\"frame\":5,\"values\":[10,0,-30]");
  change("too few values","{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[10,20]");
  change("too many values","{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":[10,20,30,40]");
  change("values not a list","{\"frame\":5,\"values\":[10,20,30]","{\"frame\":5,\"values\":5");
  change("ease flag is a number","\"easeOut\":true","\"easeOut\":1");
  change("ease flag missing","\"easeIn\":true,","");
  change("position keys differ between joints",
         "\"joint\":3,\"rotation\":[{\"frame\":0,\"values\":[1,2,3],\"easeIn\":false,\"easeOut\":false}]",
         "\"joint\":3,\"rotation\":[{\"frame\":0,\"values\":[1,2,3],\"easeIn\":false,\"easeOut\":false}],"
         "\"position\":[{\"frame\":0,\"values\":[1],\"easeIn\":false,\"easeOut\":false}]");

  // the same key twice in one object
  change("duplicate key at the top","\"version\":1,","\"version\":1,\"version\":1,");
  change("duplicate key in timing","\"frameTime\":0.1}","\"frameTime\":0.1,\"frames\":11}");
  change("duplicate key in a joint","\"parent\":-1,","\"parent\":-1,\"parent\":-1,");
  change("duplicate key in a key","{\"frame\":5,","{\"frame\":5,\"frame\":5,");
  change("duplicate key spelled with an escape","\"version\":1,","\"version\":1,\"vers\\u0069on\":1,");
}

void TestDingle::badFiles()
{
  QFETCH(QByteArray,text);
  const Dingle::Result r=Dingle::parse(text);
  QVERIFY2(!r.ok(),"the file was accepted");
  QVERIFY(!r.error.isEmpty());
  QVERIFY(!r.animation.has_value());
}

void TestDingle::limits()
{
  // 65 joints in a chain: the deepest is at depth 64, which is allowed
  Dingle::Result r=Dingle::parse(chain(65));
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->joints.last().depth,64);
  // one more is too deep
  QVERIFY(!Dingle::parse(chain(66)).ok());
  // 256 joints are allowed, 257 are not (in a chain they would also be too deep, so use a flat list)
  auto flat=[](int count)
  {
    QByteArray text="{\"format\":\"dingle\",\"version\":1,\"timing\":{\"frames\":1,\"frameTime\":0.1},\"skeleton\":["
                    "{\"name\":\"r\",\"kind\":\"root\",\"parent\":-1,\"offset\":[0,0,0],\"channels\":[]}";
    for(int i=1;i<count;i++)
      text+=",{\"name\":\"j"+QByteArray::number(i)+"\",\"kind\":\"joint\",\"parent\":0,\"offset\":[0,0,0],\"channels\":[]}";
    return text+"],\"tracks\":[]}";
  };
  QVERIFY2(Dingle::parse(flat(256)).ok(),"256 joints");
  QVERIFY(!Dingle::parse(flat(257)).ok());
  // more than 16 MB
  QVERIFY(!Dingle::parse(QByteArray(Dingle::MAX_FILE_BYTES+1,' ')).ok());
  // 10000 frames with one key each is fine, and the frames are all there
  r=Dingle::parse(mutate(sample(),"\"frames\":11","\"frames\":10000"));
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->values.size(),static_cast<size_t>(10000*12));
}

void TestDingle::corpus()
{
  const QDir dir(PINGLYMOTION_DINGLE_CORPUS);
  const QStringList files=dir.entryList(QDir::Files,QDir::Name);
  QVERIFY2(files.size()>=10,"the seed corpus is missing");
  int good=0;
  int bad=0;
  for(const QString& name : files)
  {
    const QByteArray data=readFile(dir.filePath(name));
    const Dingle::Result r=Dingle::parse(data);
    if(name.startsWith("good_"))
    {
      QVERIFY2(r.ok(),qPrintable(name+": "+r.error));
      good++;
      const QByteArray written=Dingle::write(*r.animation,r.extensions,"PinglyMotion",r.props);
      const Dingle::Result again=Dingle::parse(written);
      QVERIFY2(again.ok() && Dingle::equal(*r.animation,*again.animation),qPrintable(name));
      // the files written by the writer itself must come out the same, byte for byte
      if(name.startsWith("good_stable_")) QVERIFY2(written==data,qPrintable(name));
    }
    else
    {
      QVERIFY2(name.startsWith("bad_"),qPrintable(name));
      QVERIFY2(!r.ok(),qPrintable(name));
      QVERIFY2(!r.error.isEmpty(),qPrintable(name));
      bad++;
    }
  }
  QVERIFY(good>=3);
  QVERIFY(bad>=6);
}

// every AVM file of the fuzz corpus that opens must give the same animation back from .dingle,
// as long as its in-between frames are what the interpolation makes of its keys
void TestDingle::avmFilesGoThroughTheWriter()
{
  const QDir dir(PINGLYMOTION_AVM_CORPUS);
  int tried=0;
  for(const QString& name : dir.entryList({"good_*.avm"},QDir::Files,QDir::Name))
  {
    const AnimFile::Result avm=AnimFile::parseAvm(readFile(dir.filePath(name)));
    QVERIFY2(avm.ok(),qPrintable(name));
    // the file is written, read back, written again: the output does not change and parses
    const QByteArray one=Dingle::write(*avm.animation);
    const Dingle::Result back=Dingle::parse(one);
    QVERIFY2(back.ok(),qPrintable(name+": "+back.error));
    QCOMPARE(Dingle::write(*back.animation),one);
    // the key frames, ease flags, joints, loop, figure and scale survive
    QCOMPARE(back.animation->joints.size(),avm.animation->joints.size());
    QCOMPARE(back.animation->loopIn,avm.animation->loopIn);
    QCOMPARE(back.animation->loopOut,avm.animation->loopOut);
    QCOMPARE(back.animation->figure,avm.animation->figure);
    QCOMPARE(back.animation->avatarScale,avm.animation->avatarScale);
    QCOMPARE(back.animation->frames,avm.animation->frames);
    tried++;
  }
  QVERIFY(tried>=3);
}

// ---------------------------------------------------------------- stored easing (issue #53 step 3)

namespace
{
  // the sample with a "curve" on the root's rotation key at frame 5
  QByteArray withCurve(const QByteArray& curve)
  {
    return mutate(sample(),"{\"frame\":5,\"values\":[10,20,30],\"easeIn\":false,\"easeOut\":true}",
                  "{\"frame\":5,\"values\":[10,20,30],\"easeIn\":false,\"easeOut\":true,\"curve\":"+curve+"}");
  }
}

// every one of the six choices is written and read back unchanged
void TestDingle::storedEasingRoundTrip()
{
  for(int i=0;i<Easing::PresetCount;i++)
  {
    const Easing::Preset preset=static_cast<Easing::Preset>(i);
    const QByteArray name=Easing::technicalName(preset);
    const Dingle::Result first=Dingle::parse(withCurve("{\"type\":\""+name+"\"}"));
    QVERIFY2(first.ok(),qPrintable(first.error));
    QCOMPARE(first.ignoredKeys,0);
    QCOMPARE(first.animation->joints[0].keys[1].curve,std::optional<Easing::Preset>(preset));
    // keys without a curve keep none
    QVERIFY(!first.animation->joints[0].keys[0].curve);
    QVERIFY(!first.animation->joints[0].keys[2].curve);
    QVERIFY(!first.animation->joints[1].keys[0].curve);

    const QByteArray written=Dingle::write(*first.animation,first.extensions,"PinglyMotion test");
    QCOMPARE(written.count("\"curve\""),1);
    QVERIFY(written.contains("\"curve\": {\"type\": \""+name+"\"}"));
    const Dingle::Result second=Dingle::parse(written);
    QVERIFY2(second.ok(),qPrintable(second.error));
    QCOMPARE(second.ignoredKeys,0);
    QVERIFY(Dingle::equal(*first.animation,*second.animation));
    QCOMPARE(second.animation->joints[0].keys[1].curve,std::optional<Easing::Preset>(preset));
    // and byte for byte the same when saved again
    QCOMPARE(Dingle::write(*second.animation,second.extensions,"PinglyMotion test"),written);
  }
  // a different choice is a different animation
  const Dingle::Result a=Dingle::parse(withCurve("{\"type\":\"constant\"}"));
  const Dingle::Result b=Dingle::parse(withCurve("{\"type\":\"ease-out-overshoot\"}"));
  QVERIFY(!Dingle::equal(*a.animation,*b.animation));
}

// a version 1 file from before step 3 has no curve: nothing is stored, the switches
// decide as before, and it is written back exactly as it was
void TestDingle::oldFileHasNoStoredEasing()
{
  const Dingle::Result r=Dingle::parse(sample());
  QVERIFY2(r.ok(),qPrintable(r.error));
  for(const AnimFile::Joint& joint : r.animation->joints)
    for(const AnimFile::Key& key : joint.keys) QVERIFY(!key.curve);
  for(const AnimFile::Key& key : r.animation->positionKeys) QVERIFY(!key.curve);
  QVERIFY(!Dingle::write(*r.animation).contains("curve"));

  // the files written before step 3 still come out byte for byte the same
  const QDir dir(PINGLYMOTION_DINGLE_CORPUS);
  int stable=0;
  for(const QString& name : dir.entryList({"good_stable_*"},QDir::Files,QDir::Name))
  {
    const QByteArray data=readFile(dir.filePath(name));
    if(data.contains("\"curve\"")) continue;
    const Dingle::Result old=Dingle::parse(data);
    QVERIFY2(old.ok(),qPrintable(name));
    QCOMPARE(Dingle::write(*old.animation,old.extensions,"PinglyMotion",old.props),data);
    stable++;
  }
  QVERIFY(stable>=3);
}

// a curve this version cannot read never refuses the file and never crashes: the
// segment is Even, the curve counts as ignored (save warns), and the rest is kept
void TestDingle::propsCorpusFiles()
{
  const QDir dir(PINGLYMOTION_DINGLE_CORPUS);
  const Dingle::Result two=Dingle::parse(readFile(dir.filePath("good_stable_props.dingle")));
  QVERIFY2(two.ok(),qPrintable(two.error));
  QCOMPARE(two.props.size(),2);
  QCOMPARE(two.ignoredKeys,0);
  QCOMPARE(two.props[0].name,QStringLiteral("Chair"));
  QCOMPARE(two.props[0].type,0);
  QCOMPARE(two.props[0].position[0],1.5);
  QCOMPARE(two.props[0].position[2],-2.0);
  QCOMPARE(two.props[0].scale[2],0.9);
  QCOMPARE(two.props[0].rotation[1],90.0);
  QCOMPARE(two.props[1].name,QStringLiteral("Ring"));
  QCOMPARE(two.props[1].type,3);
  QCOMPARE(two.props[1].attachment,12);

  // a shape this version does not know: that prop is left out and counted
  const Dingle::Result unknown=Dingle::parse(readFile(dir.filePath("good_props_unknown_type.dingle")));
  QVERIFY2(unknown.ok(),qPrintable(unknown.error));
  QCOMPARE(unknown.props.size(),1);
  QCOMPARE(unknown.ignoredKeys,1);
}

void TestDingle::unknownEasingFallsBackToEven()
{
  const QList<QByteArray> unknown={
    "{\"type\":\"bezier\",\"out\":[0.2,0.8]}", "{\"type\":\"Linear\"}", "{\"type\":\"\"}",
    "{\"type\":5}", "{\"type\":null}", "{\"type\":[\"constant\"]}", "{}", "{\"kind\":\"constant\"}",
    "\"constant\"", "null", "7", "true", "[]", "[\"constant\"]",
    "{\"type\":\"constant\\u0000x\"}"};
  for(const QByteArray& curve : unknown)
  {
    const Dingle::Result r=Dingle::parse(withCurve(curve));
    QVERIFY2(r.ok(),qPrintable(curve+": "+r.error));
    QVERIFY2(r.ignoredKeys==1,qPrintable(curve));
    QCOMPARE(r.animation->joints[0].keys[1].curve,std::optional<Easing::Preset>(Easing::Preset::Even));
    // Even: a straight line from 20 at frame 5 to 0 at frame 10, although easeOut is set
    QCOMPARE(r.animation->value(6,4),16.0f);
    QCOMPARE(r.animation->value(8,4),8.0f);
    // saved as Even, which reads back without a warning
    const Dingle::Result again=Dingle::parse(Dingle::write(*r.animation));
    QVERIFY(again.ok());
    QCOMPARE(again.ignoredKeys,0);
    QVERIFY(Dingle::equal(*r.animation,*again.animation));
  }
  // a known type with extra keys of a later version: the type is used, the extra keys counted
  const Dingle::Result extra=Dingle::parse(withCurve("{\"type\":\"constant\",\"strength\":2}"));
  QVERIFY2(extra.ok(),qPrintable(extra.error));
  QCOMPARE(extra.ignoredKeys,1);
  QCOMPARE(extra.animation->joints[0].keys[1].curve,std::optional<Easing::Preset>(Easing::Preset::HoldThenSnap));
  // a curve given twice is a duplicate key like any other
  QVERIFY(!Dingle::parse(withCurve("{\"type\":\"constant\"},\"curve\":{\"type\":\"linear\"}")).ok());
  QVERIFY(!Dingle::parse(withCurve("{\"type\":\"constant\",\"type\":\"linear\"}")).ok());
}

// the frames in between follow the stored choice, exactly as playback computes them
void TestDingle::storedEasingShapesTheFramesInBetween()
{
  // Xrotation of the root: 20 at frame 5 to 0 at frame 10 (column 4)
  const Dingle::Result hold=Dingle::parse(withCurve("{\"type\":\"constant\"}"));
  QVERIFY(hold.ok());
  for(int frame=5;frame<10;frame++) QCOMPARE(hold.animation->value(frame,4),20.0f);
  QCOMPARE(hold.animation->value(10,4),0.0f);
  // the segment before the key is not changed: linear 0 to 20 over frames 0..5
  QCOMPARE(hold.animation->value(2,4),8.0f);

  const Dingle::Result overshoot=Dingle::parse(withCurve("{\"type\":\"ease-out-overshoot\"}"));
  QVERIFY(overshoot.ok());
  bool past=false;
  for(int frame=5;frame<=10;frame++)
  {
    const float v=overshoot.animation->value(frame,4);
    QCOMPARE(v,static_cast<float>(Easing::segmentValue(Easing::Preset::OvershootThenSettle,20,0,5,frame-5)));
    if(v<0) past=true;
  }
  QVERIFY(past);

  // the four old-style choices stored as a curve give what their switches give
  const Dingle::Result both=Dingle::parse(withCurve("{\"type\":\"ease-in-out\"}"));
  const Dingle::Result plain=Dingle::parse(sample());   // easeOut on frame 5, easeIn on frame 10
  for(int frame=0;frame<11;frame++) QCOMPARE(both.animation->value(frame,4),plain.animation->value(frame,4));
  const Dingle::Result slowFinish=Dingle::parse(withCurve("{\"type\":\"ease-out\"}"));
  for(int frame=5;frame<=10;frame++)
    QCOMPARE(slowFinish.animation->value(frame,4),static_cast<float>(Easing::segmentValue(Easing::Preset::SlowFinish,20,0,5,frame-5)));
}

// position keys carry the choice too; every joint with position channels must list the same one
void TestDingle::storedEasingOnPositionKeys()
{
  const QByteArray text=mutate(sample(),"{\"frame\":0,\"values\":[0,0,0],\"easeIn\":false,\"easeOut\":false},"
                                        "{\"frame\":10,\"values\":[10,20,30]",
                                        "{\"frame\":0,\"values\":[0,0,0],\"easeIn\":false,\"easeOut\":false,\"curve\":{\"type\":\"constant\"}},"
                                        "{\"frame\":10,\"values\":[10,20,30]");
  const Dingle::Result r=Dingle::parse(text);
  QVERIFY2(r.ok(),qPrintable(r.error));
  QCOMPARE(r.animation->positionKeys[0].curve,std::optional<Easing::Preset>(Easing::Preset::HoldThenSnap));
  QCOMPARE(r.animation->position(0,9),QVector3D(0,0,0));
  QCOMPARE(r.animation->position(0,10),QVector3D(10,20,30));
  const Dingle::Result again=Dingle::parse(Dingle::write(*r.animation));
  QVERIFY(again.ok());
  QVERIFY(Dingle::equal(*r.animation,*again.animation));
}

// ---------------------------------------------------------------- custom curve (issue #11)

// a custom curve is written and read back unchanged, byte for byte on the second save
void TestDingle::customCurveRoundTrip()
{
  const Dingle::Result first=Dingle::parse(withCurve("{\"type\":\"bezier\",\"points\":[0.25,1.2,0.5,-0.25]}"));
  QVERIFY2(first.ok(),qPrintable(first.error));
  QCOMPARE(first.ignoredKeys,0);
  const AnimFile::Key& key=first.animation->joints[0].keys[1];
  QVERIFY(key.customCurve.has_value());
  QVERIFY(!key.curve);
  QCOMPARE(*key.customCurve,(Easing::Bezier{0.25,1.2,0.5,-0.25}));
  QVERIFY(!first.animation->joints[0].keys[0].customCurve);
  QVERIFY(!first.animation->joints[0].keys[2].customCurve);

  const QByteArray written=Dingle::write(*first.animation,first.extensions,"PinglyMotion test");
  QCOMPARE(written.count("\"curve\""),1);
  QVERIFY2(written.contains("\"curve\": {\"type\": \"bezier\", \"points\": [0.25, 1.2, 0.5, -0.25]}"),written.constData());
  const Dingle::Result second=Dingle::parse(written);
  QVERIFY2(second.ok(),qPrintable(second.error));
  QCOMPARE(second.ignoredKeys,0);
  QVERIFY(Dingle::equal(*first.animation,*second.animation));
  QCOMPARE(Dingle::write(*second.animation,second.extensions,"PinglyMotion test"),written);

  // numbers that need all their digits come back exactly
  AnimFile::Animation model=*first.animation;
  model.joints[0].keys[1].customCurve=Easing::Bezier{1.0/3,0.1+0.2,2.0/3,0.7};
  const Dingle::Result third=Dingle::parse(Dingle::write(model));
  QVERIFY(third.ok());
  QCOMPARE(*third.animation->joints[0].keys[1].customCurve,*model.joints[0].keys[1].customCurve);

  // a different curve is a different animation
  const Dingle::Result other=Dingle::parse(withCurve("{\"type\":\"bezier\",\"points\":[0.25,1.2,0.5,-0.2]}"));
  QVERIFY(other.ok());
  QVERIFY(!Dingle::equal(*first.animation,*other.animation));
}

// the frames in between follow the custom curve, as playback computes them
void TestDingle::customCurveShapesTheFramesInBetween()
{
  const Easing::Bezier b{0.3,1.3,0.6,1};
  const Dingle::Result r=Dingle::parse(withCurve("{\"type\":\"bezier\",\"points\":[0.3,1.3,0.6,1]}"));
  QVERIFY2(r.ok(),qPrintable(r.error));
  // Xrotation of the root: 20 at frame 5 to 0 at frame 10 (column 4)
  for(int frame=5;frame<=10;frame++)
    QCOMPARE(r.animation->value(frame,4),static_cast<float>(Easing::customSegmentValue(b,20,0,5,frame-5)));
  // the segment before is not changed: linear 0 to 20 over frames 0..5
  QCOMPARE(r.animation->value(2,4),8.0f);
}

// a bezier this version cannot use never refuses the file: Even, counted as ignored
void TestDingle::badCustomCurveFallsBackToEven()
{
  const QList<QByteArray> bad={
    "{\"type\":\"bezier\"}", "{\"type\":\"bezier\",\"points\":[]}", "{\"type\":\"bezier\",\"points\":[0.2,0.1,0.3]}",
    "{\"type\":\"bezier\",\"points\":[0.2,0.1,0.3,1,5]}", "{\"type\":\"bezier\",\"points\":[1.5,0,0.5,1]}",
    "{\"type\":\"bezier\",\"points\":[0.5,0,-0.1,1]}", "{\"type\":\"bezier\",\"points\":[0.5,2,0.5,1]}",
    "{\"type\":\"bezier\",\"points\":[0.5,0,0.5,-0.6]}", "{\"type\":\"bezier\",\"points\":[\"0.5\",0,0.5,1]}",
    "{\"type\":\"bezier\",\"points\":[null,0,0.5,1]}", "{\"type\":\"bezier\",\"points\":{\"x1\":0}}"};
  for(const QByteArray& curve : bad)
  {
    const Dingle::Result r=Dingle::parse(withCurve(curve));
    QVERIFY2(r.ok(),qPrintable(curve+": "+r.error));
    QVERIFY2(r.ignoredKeys==1,qPrintable(curve));
    QVERIFY(!r.animation->joints[0].keys[1].customCurve);
    QCOMPARE(r.animation->joints[0].keys[1].curve,std::optional<Easing::Preset>(Easing::Preset::Even));
    QCOMPARE(r.animation->value(6,4),16.0f);
  }
  // a valid bezier with extra keys of a later version: used, the extra keys counted
  const Dingle::Result extra=Dingle::parse(withCurve("{\"type\":\"bezier\",\"points\":[0,0,1,1],\"tension\":2}"));
  QVERIFY2(extra.ok(),qPrintable(extra.error));
  QCOMPARE(extra.ignoredKeys,1);
  QVERIFY(extra.animation->joints[0].keys[1].customCurve.has_value());
}

// a key holding both (only possible in memory) is written with the custom curve, as playback uses it
void TestDingle::customCurveWinsOverNamedChoice()
{
  const Dingle::Result r=Dingle::parse(withCurve("{\"type\":\"constant\"}"));
  QVERIFY(r.ok());
  AnimFile::Animation model=*r.animation;
  model.joints[0].keys[1].customCurve=Easing::Bezier{0,0,1,1};
  const QByteArray written=Dingle::write(model);
  QCOMPARE(written.count("\"curve\""),1);
  QVERIFY(written.contains("\"type\": \"bezier\""));
  QVERIFY(!written.contains("\"constant\""));
}

// found by fuzz_dingle: a file that reads must read again after it is written,
// to an equal animation, and the second write must be byte for byte the same
void TestDingle::roundTripOfEdgeNumbersAndText_data()
{
  QTest::addColumn<QByteArray>("from");
  QTest::addColumn<QByteArray>("to");
  // FLT_MAX is written with 9 digits as 3.40282347e+38, a little above FLT_MAX as a double
  QTest::newRow("largest float") << QByteArray("\"values\":[1,2,3]") << QByteArray("\"values\":[3.4028234e38,-3.4028235e38,3]");
  // a character above U+FFFF is two UTF-16 units; written one by one they became replacement characters
  QTest::newRow("emoji in a name") << QByteArray("\"name\":\"lThigh\"") << QByteArray("\"name\":\"lThigh\xF0\x9F\x98\x80\"");
  QTest::newRow("escaped emoji in a name") << QByteArray("\"name\":\"lThigh\"") << QByteArray("\"name\":\"\\ud83d\\ude00\"");
  // a lone surrogate from a \u escape has no UTF-8 form; two of them became the same key
  QTest::newRow("lone surrogates") << QByteArray("\"name\":\"lThigh\"") << QByteArray("\"name\":\"a\\ud800b\\udc00\"");
  QTest::newRow("lone surrogate keys in extensions") << QByteArray("\"extensions\":{")
                                                    << QByteArray("\"extensions\":{\"\\ud800\":1,\"\\udc00\":2,");
}

void TestDingle::roundTripOfEdgeNumbersAndText()
{
  QFETCH(QByteArray,from);
  QFETCH(QByteArray,to);
  const Dingle::Result first=Dingle::parse(mutate(sample(),from,to));
  QVERIFY2(first.ok(),qPrintable(first.error));
  const QByteArray written=Dingle::write(*first.animation,first.extensions,"PinglyMotion",first.props);
  const Dingle::Result again=Dingle::parse(written);
  QVERIFY2(again.ok(),qPrintable(again.error));
  QVERIFY(Dingle::equal(*first.animation,*again.animation));
  QCOMPARE(again.extensions,first.extensions);
  QCOMPARE(Dingle::write(*again.animation,again.extensions,"PinglyMotion",again.props),written);
}

QTEST_APPLESS_MAIN(TestDingle)
#include "tst_dingle.moc"
