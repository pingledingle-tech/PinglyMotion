/*
 * PinglyMotion - tests of keeping unsaved work in case the program stops (src/recovery.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>
#include <cstdio>

#include "animation.h"
#include "bvh.h"
#include "dingle.h"
#include "recovery.h"

namespace
{
  bool writeFile(const QString& path, const QByteArray& bytes)
  {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
  }

  QByteArray readFile(const QString& path)
  {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  // the second process: keeps one animation's copy, says "ready", then waits to be killed
  int runChild(const QString& root)
  {
    Recovery recovery(root);
    if (!recovery.start()) return 2;
    const QString copy = recovery.copyPath(0);
    if (!writeFile(copy, "kept by the child")) return 3;
    if (!recovery.keep({{QStringLiteral("/somewhere/walk.dingle"), copy}}).isEmpty()) return 4;
    std::printf("ready\n");
    std::fflush(stdout);
    for (;;) QThread::sleep(1);
  }

  // the other second process: saves the same animation over the same file again and again, as fast
  // as it can, says "saving" after the first save, and goes on until it is killed
  int runSaver(const QString& source, const QString& target)
  {
    BVH bvh;
    Animation animation(&bvh, source);
    // a save may now and then fail on Windows when a virus scanner or the indexer holds the new file for
    // a moment; only many failures in a row mean the saver is broken
    int failures = 0;
    bool said = false;
    for (;;)
    {
      if (!animation.saveBVH(target).ok())
      {
        if (++failures > 50) return 5;
        continue;
      }
      failures = 0;
      if (!said)
      {
        std::printf("saving\n");
        std::fflush(stdout);
        said = true;
      }
    }
  }
}

class TestRecovery : public QObject
{
  Q_OBJECT

  private slots:
    void keepsCopiesAndANormalCloseRemovesThem();
    void aProgramThatStillRunsIsNeverOffered();
    void aKilledProgramLeavesItsWorkForTheNextStart();
    void notNowKeepsItForTheNextStart();
    void theIndexCannotPointOutsideItsFolder();
    void emptyFoldersLeftBehindAreRemoved();
    void killedWhileSavingLeavesAWholeFile();
};

void TestRecovery::keepsCopiesAndANormalCloseRemovesThem()
{
  QTemporaryDir root;
  Recovery recovery(root.path());
  QVERIFY(recovery.start());
  const QDir folder(recovery.folder());
  QVERIFY(folder.exists("lock"));
  QVERIFY(writeFile(recovery.copyPath(0), "first"));
  QVERIFY(writeFile(recovery.copyPath(1), "second"));
  QCOMPARE(recovery.keep({{QStringLiteral("/a/one.dingle"), recovery.copyPath(0)}, {QString(), recovery.copyPath(1)}}), QString());
  QVERIFY(folder.exists("index.json"));
  // the first one was saved: only the second copy stays
  QCOMPARE(recovery.keep({{QString(), recovery.copyPath(1)}}), QString());
  QVERIFY(!folder.exists("copy-0.dingle"));
  QVERIFY(folder.exists("copy-1.dingle"));
  // nothing unsaved: no copies, no index
  QCOMPARE(recovery.keep({}), QString());
  QVERIFY(!folder.exists("copy-1.dingle"));
  QVERIFY(!folder.exists("index.json"));
  recovery.finish();
  QVERIFY(!recovery.started());
  QVERIFY(!QFileInfo::exists(folder.path()));
  QVERIFY(QDir(root.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
}

void TestRecovery::aProgramThatStillRunsIsNeverOffered()
{
  QTemporaryDir root;
  Recovery running(root.path());
  QVERIFY(running.start());
  QVERIFY(writeFile(running.copyPath(0), "still working"));
  QCOMPARE(running.keep({{QString(), running.copyPath(0)}}), QString());
  Recovery second(root.path());
  QVERIFY(second.start());
  QVERIFY(second.leftBehind().isEmpty());
  // and its folder was not touched
  QVERIFY(QFileInfo::exists(running.copyPath(0)));
}

void TestRecovery::aKilledProgramLeavesItsWorkForTheNextStart()
{
  QTemporaryDir root;
  QProcess child;
  child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--child"), root.path()});
  QVERIFY(child.waitForStarted(10000));
  QVERIFY2(child.waitForReadyRead(10000), qPrintable(QString::fromUtf8(child.readAllStandardError())));
  QCOMPARE(child.readAllStandardOutput().trimmed(), QByteArray("ready"));
  // the program stops without closing
  child.kill();
  QVERIFY(child.waitForFinished(10000));

  Recovery next(root.path());
  QVERIFY(next.start());
  const QList<Recovery::Session> sessions = next.leftBehind();
  QCOMPARE(sessions.count(), 1);
  QVERIFY(sessions.first().saved.isValid());
  QCOMPARE(sessions.first().entries.count(), 1);
  QCOMPARE(sessions.first().entries.first().name, QStringLiteral("/somewhere/walk.dingle"));
  QCOMPARE(readFile(sessions.first().entries.first().copy), QByteArray("kept by the child"));
  // opened again or thrown away: the folder goes
  QVERIFY(Recovery::discard(sessions.first()));
  QVERIFY(next.leftBehind().isEmpty());
}

void TestRecovery::notNowKeepsItForTheNextStart()
{
  QTemporaryDir root;
  const QString left = QDir(root.path()).filePath(QStringLiteral("session-left"));
  QVERIFY(QDir().mkpath(left));
  QVERIFY(writeFile(QDir(left).filePath("copy-3.dingle"), "work"));
  QVERIFY(writeFile(QDir(left).filePath("index.json"),
                    R"({"version":1,"saved":"2026-12-18T02:00:00Z","entries":[{"name":"","copy":"copy-3.dingle"}]})"));
  Recovery recovery(root.path());
  QVERIFY(recovery.start());
  QCOMPARE(recovery.leftBehind().count(), 1);
  // asked again: still there, nothing was removed by looking
  QCOMPARE(recovery.leftBehind().count(), 1);
  QVERIFY(QFileInfo::exists(QDir(left).filePath("copy-3.dingle")));
}

void TestRecovery::theIndexCannotPointOutsideItsFolder()
{
  QTemporaryDir root;
  QVERIFY(writeFile(QDir(root.path()).filePath("copy-0.dingle"), "outside"));
  const QString left = QDir(root.path()).filePath(QStringLiteral("session-bad"));
  QVERIFY(QDir().mkpath(left));
  QVERIFY(writeFile(QDir(left).filePath("copy-1.dingle"), "inside"));
  QVERIFY(writeFile(QDir(left).filePath("index.json"),
                    R"({"version":1,"entries":[{"name":"a","copy":"../copy-0.dingle"},)"
                    R"({"name":"b","copy":"/etc/passwd"},{"name":"c","copy":"notes.txt"},)"
                    R"({"name":"d","copy":"copy-9.dingle"},{"name":"e","copy":"copy-1.dingle"}]})"));
  Recovery recovery(root.path());
  QVERIFY(recovery.start());
  const QList<Recovery::Session> sessions = recovery.leftBehind();
  QCOMPARE(sessions.count(), 1);
  QCOMPARE(sessions.first().entries.count(), 1);
  QCOMPARE(sessions.first().entries.first().name, QStringLiteral("e"));
  // and keep() takes only copies in its own folder
  QCOMPARE(recovery.keep({{QStringLiteral("x"), QDir(root.path()).filePath("copy-0.dingle")}}), QString());
  QVERIFY(!QDir(recovery.folder()).exists("index.json"));
  QVERIFY(QFileInfo::exists(QDir(root.path()).filePath("copy-0.dingle")));
}

void TestRecovery::emptyFoldersLeftBehindAreRemoved()
{
  QTemporaryDir root;
  const QString empty = QDir(root.path()).filePath(QStringLiteral("session-empty"));
  const QString broken = QDir(root.path()).filePath(QStringLiteral("session-broken"));
  QVERIFY(QDir().mkpath(empty));
  QVERIFY(QDir().mkpath(broken));
  QVERIFY(writeFile(QDir(broken).filePath("index.json"), "not json"));
  Recovery recovery(root.path());
  QVERIFY(recovery.start());
  QVERIFY(recovery.leftBehind().isEmpty());
  QVERIFY(!QFileInfo::exists(empty));
  QVERIFY(!QFileInfo::exists(broken));
}

// audit 18 Dec 2026, data integrity: a program that stops in the middle of a save (a crash, the power,
// the task manager) leaves the file either as it was or whole, never half-written: saves go to a
// temporary file that only replaces the real one when everything is written (BVH::animWrite, QSaveFile).
// A second process saves without a pause and is killed at a random moment, twenty times
void TestRecovery::killedWhileSavingLeavesAWholeFile()
{
  const QString source = QStringLiteral(PINGLYMOTION_SOURCE_DIR "/examples/jump.dingle");
  QTemporaryDir dir;
  QVERIFY(dir.isValid());
  // the file every save writes, made here in the same way, so the test never reads while the child writes
  const QString reference = dir.filePath("reference.dingle");
  {
    BVH bvh;
    Animation animation(&bvh, source);
    QVERIFY(animation.saveBVH(reference).ok());
  }
  const QByteArray whole = readFile(reference);
  QVERIFY(Dingle::parse(whole).ok());

  const QString target = dir.filePath("work.dingle");
  for (int round = 0; round < 20; round++)
  {
    QProcess child;
    child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--saver"), source, target});
    QVERIFY(child.waitForStarted(10000));
    QVERIFY2(child.waitForReadyRead(10000), qPrintable(QString::fromUtf8(child.readAllStandardError())));
    QCOMPARE(child.readAllStandardOutput().trimmed(), QByteArray("saving"));
    QThread::msleep(QRandomGenerator::global()->bounded(1, 40));
    QCOMPARE(child.state(), QProcess::Running);   // still saving: it did not stop with an error
    child.kill();
    QVERIFY(child.waitForFinished(10000));
    QVERIFY2(readFile(target) == whole, qPrintable(QStringLiteral("round %1: the file is not whole").arg(round)));
  }
}

int main(int argc, char** argv)
{
  if (argc >= 4 && qstrcmp(argv[1], "--saver") == 0)
  {
    QCoreApplication app(argc, argv);
    return runSaver(QString::fromLocal8Bit(argv[2]), QString::fromLocal8Bit(argv[3]));
  }
  if (argc >= 3 && qstrcmp(argv[1], "--child") == 0)
  {
    QCoreApplication app(argc, argv);
    return runChild(QString::fromLocal8Bit(argv[2]));
  }
  QCoreApplication app(argc, argv);
  TestRecovery test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_recovery.moc"
