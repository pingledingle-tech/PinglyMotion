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

void TestMotion2Sl::badCommandLine()
{
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  QCOMPARE(runTool({}).code,2);
  QCOMPARE(runTool({dir.path(),dir.filePath("out"),"--no-such-option"}).code,2);
  QCOMPARE(runTool({dir.filePath("missing"),dir.filePath("out")}).code,2);
  QCOMPARE(runTool({dir.path(),dir.path()}).code,2);
}

QTEST_GUILESS_MAIN(TestMotion2Sl)
#include "tst_motion2sl.moc"
