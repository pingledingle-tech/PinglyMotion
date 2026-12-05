/*
 * PinglyMotion - tests of files in and out of the browser (WP-05 part 3, src/webfiles.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTest>

#include "webfiles.h"

class TestWebFiles : public QObject
{
  Q_OBJECT

  private slots:
    // the browser's memory file system is QDir::tempPath(); the folders made here go away at the end
    void cleanupTestCase()
    {
      QDir(WebFiles::uploadFolder()).removeRecursively();
      QDir(WebFiles::downloadFolder()).removeRecursively();
    }

    void safeName_data()
    {
      QTest::addColumn<QString>("picked");
      QTest::addColumn<QString>("expected");
      QTest::newRow("plain") << "jump.dingle" << "jump.dingle";
      QTest::newRow("folders cut off") << "/home/x/anims/jump.bvh" << "jump.bvh";
      QTest::newRow("windows folders") << "C:\\anims\\wave.anim" << "wave.anim";
      QTest::newRow("up a folder") << "../../etc/passwd" << "passwd";
      QTest::newRow("only dots") << ".." << "file";
      QTest::newRow("one dot") << "." << "file";
      QTest::newRow("empty") << "" << "file";
      QTest::newRow("ends in a slash") << "anims/" << "file";
      QTest::newRow("control characters") << QString("a\nb\tc\x7f.bvh") << "abc.bvh";
      QTest::newRow("spaces kept inside") << "  my walk.bvh " << "my walk.bvh";
      QTest::newRow("long") << QString(200,QLatin1Char('a'))+".bvh" << QString(116,QLatin1Char('a'))+".bvh";
    }

    void safeName()
    {
      QFETCH(QString,picked);
      QFETCH(QString,expected);
      QCOMPARE(WebFiles::safeName(picked),expected);
    }

    void folders()
    {
      QCOMPARE(WebFiles::uploadFolder(),QDir(QDir::tempPath()).filePath("pinglymotion-uploads"));
      QCOMPARE(WebFiles::downloadFolder(),QDir(QDir::tempPath()).filePath("pinglymotion-downloads"));
      QVERIFY(WebFiles::uploadFolder()!=WebFiles::downloadFolder());
    }

    void storeUpload()
    {
      const QByteArray bytes("HIERARCHY\nROOT hip\n");
      const WebFiles::Stored stored=WebFiles::storeUpload("../x/walk.bvh",bytes);
      QVERIFY2(stored.ok(),qPrintable(stored.error));
      QCOMPARE(stored.path,QDir(WebFiles::uploadFolder()).filePath("walk.bvh"));
      QFile file(stored.path);
      QVERIFY(file.open(QIODevice::ReadOnly));
      QCOMPARE(file.readAll(),bytes);
      file.close();

      // the same name again replaces the earlier upload
      const WebFiles::Stored again=WebFiles::storeUpload("walk.bvh",QByteArray("new"));
      QVERIFY(again.ok());
      QCOMPARE(again.path,stored.path);
      QVERIFY(file.open(QIODevice::ReadOnly));
      QCOMPARE(file.readAll(),QByteArray("new"));
      file.close();

      // an empty file is a file too
      QVERIFY(WebFiles::storeUpload("empty.prp",QByteArray()).ok());
    }

    void storeUploadTooBig()
    {
      QByteArray big;
      big.resize(WebFiles::MAX_UPLOAD_BYTES+1);
      const WebFiles::Stored stored=WebFiles::storeUpload("big.bvh",big);
      QVERIFY(!stored.ok());
      QVERIFY(stored.path.isEmpty());
      QCOMPARE(stored.error,QString("This file is too big to open in the browser."));
      QVERIFY(!QFileInfo::exists(QDir(WebFiles::uploadFolder()).filePath("big.bvh")));
    }

    void downloadPath()
    {
      QCOMPARE(WebFiles::downloadPath("/somewhere/else/jump.dingle"),QDir(WebFiles::downloadFolder()).filePath("jump.dingle"));
      QCOMPARE(WebFiles::downloadPath("Untitled.anim"),QDir(WebFiles::downloadFolder()).filePath("Untitled.anim"));
      QCOMPARE(WebFiles::downloadPath(""),QDir(WebFiles::downloadFolder()).filePath("file"));
      QVERIFY(QFileInfo(WebFiles::downloadFolder()).isDir());
    }

    void offerDownload()
    {
      const QString path=WebFiles::downloadPath("saved.dingle");
      QFile out(path);
      QVERIFY(out.open(QIODevice::WriteOnly));
      out.write("dingle");
      out.close();
      // on the desktop nothing is downloaded; a readable file is no problem
      QCOMPARE(WebFiles::offerDownload(path),QString());
      QVERIFY(!WebFiles::offerDownload(WebFiles::downloadPath("missing.dingle")).isEmpty());
    }

    // every file picker of the program (read from the source) is in a function that has a web-build
    // way (#ifdef / #ifndef Q_OS_WASM before the picker), or is one of the few named below
    void everyPickerHasAWebWay()
    {
      // function name -> why it needs no web way of its own
      const QHash<QString,QString> allowed={
        {"selectFileToOpen","its callers (fileOpen, addSecondFigure) use the browser's picker first"},
        {"chooseMeshFile","its caller on_newMeshPropButton_clicked uses the browser's picker first"},
        {"addReadFolder","the AI dialog does not open in the web build (showAiConnectDialog)"},
      };
      const QRegularExpression picker(QStringLiteral("QFileDialog::(getOpenFileName|getOpenFileNames|getSaveFileName|getExistingDirectory)\\s*\\("));
      const QRegularExpression function(QStringLiteral("^[A-Za-z][^;(]*::(~?\\w+)\\s*\\([^;]*$"));
      int pickers=0;
      QStringList missing;
      QDirIterator it(QStringLiteral(PINGLYMOTION_SOURCE_DIR "/src"),{QStringLiteral("*.cpp")},QDir::Files,QDirIterator::Subdirectories);
      while(it.hasNext())
      {
        const QString path=it.next();
        // the web page of Script Lab and the command-line tool have no file pickers of the program
        if(path.contains("/scriptweb/") || path.contains("/cli/") || path.endsWith("/webfiles.cpp")) continue;
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QStringList lines=QString::fromUtf8(file.readAll()).split('\n');
        QString current;
        int start=0;
        for(int i=0;i<lines.size();++i)
        {
          const QRegularExpressionMatch m=function.match(lines.at(i));
          if(m.hasMatch() && i+1<lines.size() && lines.at(i+1).startsWith('{'))
          {
            current=m.captured(1);
            start=i;
          }
          if(!picker.match(lines.at(i)).hasMatch()) continue;
          ++pickers;
          if(allowed.contains(current)) continue;
          bool web=false;
          for(int j=start;j<i && !web;++j)
            web=lines.at(j).contains("#ifdef Q_OS_WASM") || lines.at(j).contains("#ifndef Q_OS_WASM");
          if(!web) missing << QStringLiteral("%1:%2 (%3)").arg(QFileInfo(path).fileName()).arg(i+1).arg(current);
        }
      }
      QVERIFY2(pickers>=12,qPrintable(QStringLiteral("only %1 file pickers found: the source reader is broken").arg(pickers)));
      QVERIFY2(missing.isEmpty(),qPrintable(QStringLiteral("file pickers without a web way: ")+missing.join(", ")));
    }
};

QTEST_GUILESS_MAIN(TestWebFiles)
#include "tst_webfiles.moc"
