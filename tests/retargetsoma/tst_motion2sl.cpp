/*
 * PinglyMotion – test of the folder converter tools/motion2sl_bvh.cpp
 * (issue #18): a folder of Kimodo SOMA 77 BVH files to Second Life BVH files.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#include "animfile.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <cmath>

namespace
{
  QByteArray readFile(const QString& path)
  {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) return QByteArray();
    return file.readAll();
  }

  bool writeFile(const QString& path,const QByteArray& bytes)
  {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size();
  }

  struct Run { int code; QString out; };

  Run runTool(const QStringList& args)
  {
    QProcess tool;
    tool.start(QStringLiteral(PINGLYMOTION_MOTION2SL_BVH),args);
    if(!tool.waitForFinished(120000)) return {-1,QString()};
    return {tool.exitCode(),QString::fromUtf8(tool.readAllStandardOutput())};
  }
}

class TestMotion2Sl : public QObject
{
  Q_OBJECT

  private slots:
    void convertsFolder();
    void reportAndFloorOnly();
    void handsReportAndPlantOnly();
    void feetReportAndFeetOnly();
    void badCommandLine();
};

void TestMotion2Sl::convertsFolder()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString in=dir.filePath("in");
  const QString outDir=dir.filePath("out");
  QVERIFY(QDir().mkpath(in+"/sub"));
  const QByteArray soma=readFile(QStringLiteral(PINGLYMOTION_SOMA_FIXTURE));
  QVERIFY(!soma.isEmpty());
  QVERIFY(writeFile(in+"/0001_wave.bvh",soma));
  QVERIFY(writeFile(in+"/sub/0002_walk.bvh",soma));
  QVERIFY(writeFile(in+"/0003_broken.bvh","HIERARCHY\nnot a skeleton\n"));
  QVERIFY(writeFile(in+"/notes.txt","not a motion"));

  // one broken file fails, the others are made
  const Run first=runTool({in,outDir});
  QCOMPARE(first.code,1);
  QVERIFY2(first.out.contains("made 0001_wave.bvh (SOMA"),qPrintable(first.out));
  QVERIFY2(first.out.contains("made sub/0002_walk.bvh"),qPrintable(first.out));
  QVERIFY2(first.out.contains("FAILED 0003_broken.bvh"),qPrintable(first.out));
  QVERIFY2(first.out.contains("Finished: 2 made, 0 skipped, 1 failed"),qPrintable(first.out));
  QVERIFY(!QFile::exists(outDir+"/0003_broken.bvh"));
  QVERIFY(!QFile::exists(outDir+"/notes.txt"));
  QVERIFY(!QFile::exists(outDir+"/0001_wave.bvh.part"));

  // the result is a Second Life BVH file on the program's skeleton
  for(const QString& name : {QStringLiteral("0001_wave.bvh"),QStringLiteral("sub/0002_walk.bvh")})
  {
    const AnimFile::Result r=AnimFile::parseBvh(readFile(outDir+"/"+name));
    QVERIFY2(r.ok(),qPrintable(name+": "+r.error));
    QVERIFY(r.animation->frames>1);
    bool hasPelvis=false,hasSomaName=false;
    for(const AnimFile::Joint& j : r.animation->joints)
    {
      if(j.name=="hip" || j.name=="mPelvis") hasPelvis=true;
      if(j.name=="Hips" || j.name=="LeftArm") hasSomaName=true;
    }
    QVERIFY(hasPelvis);
    QVERIFY(!hasSomaName);
  }

  // a second run makes nothing again
  QVERIFY(QFile::remove(in+"/0003_broken.bvh"));
  const Run second=runTool({in,outDir});
  QCOMPARE(second.code,0);
  QVERIFY2(second.out.contains("Finished: 0 made, 2 skipped, 0 failed"),qPrintable(second.out));
}

void TestMotion2Sl::reportAndFloorOnly()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString in=dir.filePath("in");
  QVERIFY(QDir().mkpath(in));
  QVERIFY(writeFile(in+"/0001_wave.bvh",readFile(QStringLiteral(PINGLYMOTION_SOMA_FIXTURE))));
  // the conversion puts the body on the floor
  const QString sl=dir.filePath("sl");
  QCOMPARE(runTool({in,sl}).code,0);
  const QByteArray onFloor=readFile(sl+"/0001_wave.bvh");
  const AnimFile::Result parsed=AnimFile::parseBvh(onFloor);
  QVERIFY(parsed.ok());

  // a copy whose played frames are 10 inches too high, and one 4 inches too low
  auto moved=[&](float by)
  {
    AnimFile::Animation a=*parsed.animation;
    int y=-1;
    for(int c=0;c<a.joints[0].channels.size();c++)
      if(a.joints[0].channels[c]==AnimFile::Channel::YPosition) y=a.joints[0].firstValue+c;
    for(int f=1;f<a.frames;f++) a.values[size_t(f)*size_t(a.valuesPerFrame)+size_t(y)]+=by;
    return AnimFile::write(a);
  };
  QVERIFY(writeFile(sl+"/0002_high.bvh",moved(10.0f)));
  QVERIFY(writeFile(sl+"/0003_low.bvh",moved(-4.0f)));

  const Run report=runTool({"--report",sl});
  QCOMPARE(report.code,0);
  QVERIFY2(report.out.contains("on the floor 0001_wave.bvh"),qPrintable(report.out));
  QVERIFY2(report.out.contains("floats 0002_high.bvh: 10.0 inches above the floor"),qPrintable(report.out));
  QVERIFY2(report.out.contains("sinks 0003_low.bvh: 4.0 inches under the floor"),qPrintable(report.out));
  QVERIFY2(report.out.contains("Finished: 1 float, 1 sink, 1 on the floor, 0 failed"),qPrintable(report.out));
  QVERIFY(!QFile::exists(sl+"/0001_wave.bvh.part"));

  const QString fixed=dir.filePath("fixed");
  const Run fix=runTool({"--floor-only",sl,fixed});
  QCOMPARE(fix.code,0);
  QVERIFY2(fix.out.contains("made 0001_wave.bvh (already on the floor, copied)"),qPrintable(fix.out));
  QVERIFY2(fix.out.contains("made 0002_high.bvh (hip moved down 10.0 inches)"),qPrintable(fix.out));
  QVERIFY2(fix.out.contains("made 0003_low.bvh (hip moved up 4.0 inches)"),qPrintable(fix.out));
  QCOMPARE(readFile(fixed+"/0001_wave.bvh"),onFloor);
  const Run again=runTool({"--report",fixed});
  QVERIFY2(again.out.contains("Finished: 0 float, 0 sink, 3 on the floor, 0 failed"),qPrintable(again.out));
  // the fixed files are the original within the rounding of the file
  const AnimFile::Result high=AnimFile::parseBvh(readFile(fixed+"/0002_high.bvh"));
  QVERIFY(high.ok());
  QCOMPARE(high.animation->frames,parsed.animation->frames);
  for(size_t i=0;i<high.animation->values.size();i++)
    QVERIFY(std::fabs(high.animation->values[i]-parsed.animation->values[i])<1e-3f);
}

void TestMotion2Sl::feetReportAndFeetOnly()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString in=dir.filePath("in");
  QVERIFY(QDir().mkpath(in));
  QVERIFY(writeFile(in+"/0001_wave.bvh",readFile(QStringLiteral(PINGLYMOTION_SOMA_FIXTURE))));
  const QString sl=dir.filePath("sl");
  QCOMPARE(runTool({in,sl}).code,0);
  const AnimFile::Result parsed=AnimFile::parseBvh(readFile(sl+"/0001_wave.bvh"));
  QVERIFY(parsed.ok());
  QVERIFY(parsed.animation->frames>=20);

  // a copy whose hip moves 6 inches sideways from frame 8 to 14 with the legs
  // as they were: both feet glide flat along the floor
  AnimFile::Animation glide=*parsed.animation;
  int x=-1;
  for(int c=0;c<glide.joints[0].channels.size();c++)
    if(glide.joints[0].channels[c]==AnimFile::Channel::XPosition) x=glide.joints[0].firstValue+c;
  QVERIFY(x>=0);
  for(int f=1;f<glide.frames;f++) glide.values[size_t(f)*size_t(glide.valuesPerFrame)+size_t(x)]+=float(std::clamp(f-8,0,6));
  QVERIFY(writeFile(sl+"/0002_glide.bvh",AnimFile::write(glide)));

  const Run report=runTool({"--feet-report",sl});
  QCOMPARE(report.code,0);
  QVERIFY2(report.out.contains("feet stay put 0001_wave.bvh"),qPrintable(report.out));
  QVERIFY2(report.out.contains("feet slide 0002_glide.bvh: 2 glides along the floor, longest 6.0 inches"),qPrintable(report.out));
  QVERIFY2(report.out.contains("Finished: 0 with a planted foot that strays, 1 with a gliding foot, 1 with feet that stay put, 0 failed"),
           qPrintable(report.out));

  const QString fixed=dir.filePath("fixed");
  const Run fix=runTool({"--feet-only",sl,fixed});
  QCOMPARE(fix.code,0);
  QVERIFY2(fix.out.contains("made 0002_glide.bvh (") && fix.out.contains("2 glides lifted)"),qPrintable(fix.out));
  const Run again=runTool({"--feet-report",fixed});
  QVERIFY2(again.out.contains("Finished: 0 with a planted foot that strays, 0 with a gliding foot, 2 with feet that stay put, 0 failed"),
           qPrintable(again.out));
  // frame 1, the start pose, and the hip are kept; the body stays on the floor
  const AnimFile::Result out=AnimFile::parseBvh(readFile(fixed+"/0002_glide.bvh"));
  QVERIFY(out.ok());
  QCOMPARE(out.animation->frames,glide.frames);
  for(int i=0;i<glide.valuesPerFrame;i++) QVERIFY(std::fabs(out.animation->value(0,i)-glide.value(0,i))<1e-3f);
  for(int f=0;f<glide.frames;f++)
    for(int c=0;c<glide.joints[0].channels.size();c++)
      QVERIFY(std::fabs(out.animation->value(f,glide.joints[0].firstValue+c)-glide.value(f,glide.joints[0].firstValue+c))<1e-3f);
  QVERIFY2(runTool({"--report",fixed}).out.contains("0 float, 0 sink"),"the fixed files are on the floor");
}

void TestMotion2Sl::handsReportAndPlantOnly()
{
  // the Kimodo test clip waves while standing: never on all fours, so the
  // hands step leaves it alone and says so (src/handplant.h; the crawl itself
  // is tested in tests/handplant)
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const QString in=dir.filePath("in");
  QVERIFY(QDir().mkpath(in));
  QVERIFY(writeFile(in+"/0001_wave.bvh",readFile(QStringLiteral(PINGLYMOTION_SOMA_FIXTURE))));
  const QString sl=dir.filePath("sl");
  QCOMPARE(runTool({in,sl}).code,0);
  const Run report=runTool({"--hands-report",sl});
  QCOMPARE(report.code,0);
  QVERIFY2(report.out.contains("Finished: 0 on all fours (0 with the hands in the air), 1 never on all fours, 0 failed"),qPrintable(report.out));
  const QString planted=dir.filePath("planted");
  const Run plant=runTool({"--plant-hands-only",sl,planted});
  QCOMPARE(plant.code,0);
  QVERIFY2(plant.out.contains("made 0001_wave.bvh (hands not in the air on all fours, copied)"),qPrintable(plant.out));
  QCOMPARE(readFile(planted+"/0001_wave.bvh"),readFile(sl+"/0001_wave.bvh"));
  // without the step the conversion is the same for a clip that is never on all fours
  const QString without=dir.filePath("without");
  QCOMPARE(runTool({in,without,"--no-plant-hands"}).code,0);
  QCOMPARE(readFile(without+"/0001_wave.bvh"),readFile(sl+"/0001_wave.bvh"));
}

void TestMotion2Sl::badCommandLine()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QCOMPARE(runTool({}).code,2);
  QCOMPARE(runTool({dir.path(),dir.filePath("out"),"--no-such-option"}).code,2);
  QCOMPARE(runTool({dir.filePath("missing"),dir.filePath("out")}).code,2);
  QCOMPARE(runTool({dir.path(),dir.path()}).code,2);
  QCOMPARE(runTool({"--report"}).code,2);
  QCOMPARE(runTool({"--report",dir.path(),dir.filePath("out")}).code,2);
  QCOMPARE(runTool({"--report",dir.filePath("missing")}).code,2);
  QCOMPARE(runTool({"--hands-report"}).code,2);
  QCOMPARE(runTool({"--hands-report",dir.filePath("missing")}).code,2);
  QCOMPARE(runTool({"--floor-only","--plant-hands-only",dir.path(),dir.filePath("out")}).code,2);
  QCOMPARE(runTool({"--feet-report"}).code,2);
  QCOMPARE(runTool({"--feet-report",dir.filePath("missing")}).code,2);
  QCOMPARE(runTool({"--feet-only","--floor-only",dir.path(),dir.filePath("out")}).code,2);
  QCOMPARE(runTool({"--report","--feet-report",dir.path()}).code,2);
  QCOMPARE(runTool({"--feet-only","--plant-hands-only",dir.path(),dir.filePath("out")}).code,2);
}

QTEST_GUILESS_MAIN(TestMotion2Sl)
#include "tst_motion2sl.moc"
