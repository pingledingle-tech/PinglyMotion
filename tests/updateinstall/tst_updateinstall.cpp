/*
 * PinglyMotion - tests of installing a signed update (WP-03)
 *
 * src/updateinstall.* (plan, manifest for the release, AppImage swap, Windows helper),
 * src/updateinstaller.* (download through a small web server on 127.0.0.1, never the internet),
 * the update window and the Help > About switch. Keys are made inside the test.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCheckBox>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include "monocypher-ed25519.h"

#include "aboutdialog.h"
#include "updateinstall.h"
#include "updateinstaller.h"
#include "updatenotificationdialog.h"
#include "updatersettings.h"

namespace
{
  struct TestKey
  {
    QByteArray secret;
    QByteArray publicKey;
  };

  TestKey makeKey()
  {
    uint8_t seed[32];
    for (uint8_t& b : seed) b = static_cast<uint8_t>(QRandomGenerator::system()->bounded(256));
    uint8_t secret[64];
    uint8_t publicKey[32];
    crypto_ed25519_key_pair(secret, publicKey, seed);
    return {QByteArray(reinterpret_cast<const char*>(secret), 64), QByteArray(reinterpret_cast<const char*>(publicKey), 32)};
  }

  QByteArray signatureFile(const TestKey& key, const QByteArray& message)
  {
    uint8_t signature[64];
    crypto_ed25519_sign(signature, reinterpret_cast<const uint8_t*>(key.secret.constData()),
                        reinterpret_cast<const uint8_t*>(message.constData()), static_cast<size_t>(message.size()));
    return QByteArray(reinterpret_cast<const char*>(signature), 64).toBase64() + "\n";
  }

  const QByteArray NEW_PROGRAM = "#!/bin/sh\necho new version\n";

  QByteArray manifestFor(const QString& version, const QByteArray& linuxFile, const QByteArray& linuxName = "PinglyMotion-new.AppImage")
  {
    return "pinglymotion-update 1\nversion " + version.toLatin1() + "\nfile linux " + linuxName + " "
           + QByteArray::number(linuxFile.size()) + " "
           + QCryptographicHash::hash(linuxFile, QCryptographicHash::Sha256).toHex() + "\n";
  }

  ReleaseInfo::Release releaseFor(const QString& version, const QString& base)
  {
    ReleaseInfo::Release release;
    release.version = version;
    release.assets.insert("update-manifest.txt", base + "/update-manifest.txt");
    release.assets.insert("update-manifest.txt.sig", base + "/update-manifest.txt.sig");
    release.assets.insert("PinglyMotion-new.AppImage", base + "/PinglyMotion-new.AppImage");
    return release;
  }

  bool writeFile(const QString& path, const QByteArray& data)
  {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
  }

  QByteArray readFile(const QString& path)
  {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<missing>");
  }

  // a very small web server on 127.0.0.1 that answers GET /<name> from a map
  class TinyServer : public QTcpServer
  {
    public:
      QMap<QByteArray, QByteArray> files;
      // a body longer than its file, to test the size limit
      QByteArray extra;
      // every request as it arrived
      QList<QByteArray> requests;

      TinyServer() { listen(QHostAddress::LocalHost); }
      QString base() const { return QString("http://127.0.0.1:%1").arg(serverPort()); }

    protected:
      void incomingConnection(qintptr handle) override
      {
        auto* socket = new QTcpSocket(this);
        socket->setSocketDescriptor(handle);
        connect(socket, &QTcpSocket::readyRead, socket, [this, socket]()
        {
          const QByteArray request = socket->readAll();
          requests << request;
          const QByteArray path = request.split(' ').value(1).mid(1);
          QByteArray answer;
          if (files.contains(path))
          {
            const QByteArray body = files.value(path) + (path.endsWith(".AppImage") ? extra : QByteArray());
            answer = "HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size())
                     + "\r\nConnection: close\r\n\r\n" + body;
          }
          else answer = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
          socket->write(answer);
          socket->disconnectFromHost();
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
      }
  };
}

class UpdateInstallTest : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void planSaysWhy();
    void targets();
    void manifestMustMatchTheRelease();
    void appImageIsReplaced();
    void tamperedDownloadLeavesTheAppImage();
    void windowsHelperChecksBeforeSwapping();
    void windowsHelperRunsForReal();
    void downloadCheckAndInstall();
    void downloadTooLargeIsStopped();
    void downloadTamperedIsRefused();
    void updateWindowAsksFirst();
    void updateWindowWithoutInstall();
    void aboutHasTheInstallSwitch();
};

void UpdateInstallTest::initTestCase()
{
  QStandardPaths::setTestModeEnabled(true);
}

void UpdateInstallTest::planSaysWhy()
{
  QTemporaryDir dir;
  QVERIFY(writeFile(dir.filePath("PinglyMotion.AppImage"), "old"));
  const UpdateInstall::Target target = UpdateInstall::targetFor("linux", QString(), dir.filePath("PinglyMotion.AppImage"));
  QVERIFY2(target.ok(), qPrintable(target.error));
  const ReleaseInfo::Release release = releaseFor("0.9.0", "https://github.com/pingledingle-tech/PinglyMotion/releases/download/v0.9.0");

  UpdateInstall::Plan plan = UpdateInstall::plan(release, target, true, false);
  QVERIFY(!plan.canInstall);
  QCOMPARE(plan.reason, QString("Installing updates from PinglyMotion is turned off in Help, About."));

  plan = UpdateInstall::plan(release, target, false, true);
  QVERIFY(!plan.canInstall);
  QCOMPARE(plan.reason, QString("This build of PinglyMotion has no key to check updates with."));

  ReleaseInfo::Release unsigned_ = release;
  unsigned_.assets.remove("update-manifest.txt.sig");
  plan = UpdateInstall::plan(unsigned_, target, true, true);
  QVERIFY(!plan.canInstall);
  QCOMPARE(plan.reason, QString("This release is not signed, so it can only be downloaded by hand."));

  plan = UpdateInstall::plan(release, UpdateInstall::targetFor("", QString(), QString()), true, true);
  QVERIFY(!plan.canInstall);
  QCOMPARE(plan.reason, QString("This version of PinglyMotion cannot update itself."));

  plan = UpdateInstall::plan(release, target, true, true);
  QVERIFY(plan.canInstall);
  QVERIFY(plan.reason.isEmpty());
  QCOMPARE(plan.manifestUrl, release.assets.value("update-manifest.txt"));
  QCOMPARE(plan.signatureUrl, release.assets.value("update-manifest.txt.sig"));
}

void UpdateInstallTest::targets()
{
  QTemporaryDir dir;
  QVERIFY(QDir(dir.path()).mkdir("PinglyMotion-v0.3.0-windows"));
  const QString folder = dir.filePath("PinglyMotion-v0.3.0-windows");
  QCOMPARE(UpdateInstall::targetFor("windows", folder, QString()).error,
           QString("PinglyMotion is not in its own folder from the download, so it cannot update itself."));
  QVERIFY(writeFile(folder + "/PinglyMotion.exe", "old"));
  const UpdateInstall::Target windows = UpdateInstall::targetFor("windows", folder, QString());
  QVERIFY2(windows.ok(), qPrintable(windows.error));
  QCOMPARE(windows.path, QDir(folder).absolutePath());
  QCOMPARE(UpdateInstall::targetFor("linux", QString(), dir.filePath("missing.AppImage")).error,
           QString("Only the AppImage of PinglyMotion can update itself."));
  QCOMPARE(UpdateInstall::targetFor("linux", QString(), QString()).error,
           QString("Only the AppImage of PinglyMotion can update itself."));
  QVERIFY(!UpdateInstall::targetFor("mac", QString(), QString()).ok());
#ifdef Q_OS_WASM
  QVERIFY(UpdateInstall::currentPlatform().isEmpty());
#endif
}

void UpdateInstallTest::manifestMustMatchTheRelease()
{
  const TestKey key = makeKey();
  const ReleaseInfo::Release release = releaseFor("0.9.0", "https://github.com/pingledingle-tech/PinglyMotion/releases/download/v0.9.0");
  const QByteArray manifest = manifestFor("0.9.0", NEW_PROGRAM);
  UpdateInstall::Prepared prepared =
    UpdateInstall::checkManifest(manifest, signatureFile(key, manifest), key.publicKey, "0.3.0", release, "linux");
  QVERIFY2(prepared.ok(), qPrintable(prepared.error));
  QCOMPARE(prepared.url, release.assets.value("PinglyMotion-new.AppImage"));
  QCOMPARE(prepared.file->size, qint64(NEW_PROGRAM.size()));

  // an older signed manifest put under a newer release
  const QByteArray older = manifestFor("0.8.0", NEW_PROGRAM);
  prepared = UpdateInstall::checkManifest(older, signatureFile(key, older), key.publicKey, "0.3.0", release, "linux");
  QCOMPARE(prepared.error, QString("The update description is for version 0.8.0, not for version 0.9.0."));

  prepared = UpdateInstall::checkManifest(manifest, signatureFile(key, manifest), key.publicKey, "0.3.0", release, "windows");
  QCOMPARE(prepared.error, QString("This update has no file for your system."));

  ReleaseInfo::Release missing = release;
  missing.assets.remove("PinglyMotion-new.AppImage");
  prepared = UpdateInstall::checkManifest(manifest, signatureFile(key, manifest), key.publicKey, "0.3.0", missing, "linux");
  QCOMPARE(prepared.error, QString("The release does not have the file the update description names."));

  prepared = UpdateInstall::checkManifest(manifest, signatureFile(makeKey(), manifest), key.publicKey, "0.3.0", release, "linux");
  QCOMPARE(prepared.error, QString("The update's signature is not valid. It may have been changed on the way."));
  QVERIFY(!prepared.file.has_value());

  // a downgrade is refused here too
  prepared = UpdateInstall::checkManifest(manifest, signatureFile(key, manifest), key.publicKey, "0.9.0", release, "linux");
  QVERIFY(!prepared.ok());
}

void UpdateInstallTest::appImageIsReplaced()
{
#ifdef Q_OS_WIN
  QSKIP("the AppImage swap is for Linux");
#endif
  QTemporaryDir dir;
  const QString target = dir.filePath("PinglyMotion.AppImage");
  const QString download = dir.filePath("download.bin");
  QVERIFY(writeFile(target, "old program"));
  QVERIFY(writeFile(download, NEW_PROGRAM));
  UpdateVerify::FileEntry entry;
  entry.size = NEW_PROGRAM.size();
  entry.sha256 = QCryptographicHash::hash(NEW_PROGRAM, QCryptographicHash::Sha256);
  const UpdateVerify::Check check = UpdateInstall::replaceFile(download, entry, target);
  QVERIFY2(check.ok(), qPrintable(check.error));
  QCOMPARE(readFile(target), NEW_PROGRAM);
  QVERIFY(QFileInfo(target).permissions() & QFile::ExeOwner);
  // no copy left behind
  QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
}

void UpdateInstallTest::tamperedDownloadLeavesTheAppImage()
{
#ifdef Q_OS_WIN
  QSKIP("the AppImage swap is for Linux");
#endif
  QTemporaryDir dir;
  const QString target = dir.filePath("PinglyMotion.AppImage");
  const QString download = dir.filePath("download.bin");
  QVERIFY(writeFile(target, "old program"));
  QByteArray tampered = NEW_PROGRAM;
  tampered[12] = 'X';
  QVERIFY(writeFile(download, tampered));
  UpdateVerify::FileEntry entry;
  entry.size = NEW_PROGRAM.size();
  entry.sha256 = QCryptographicHash::hash(NEW_PROGRAM, QCryptographicHash::Sha256);
  QCOMPARE(UpdateInstall::replaceFile(download, entry, target).error,
           QString("The downloaded file's checksum does not match. It may be damaged or changed."));
  QCOMPARE(readFile(target), QByteArray("old program"));
  QCOMPARE(QDir(dir.path()).entryList(QDir::Files | QDir::Hidden).size(), 2);
  // a missing target is never created
  QCOMPARE(UpdateInstall::replaceFile(download, entry, dir.filePath("gone.AppImage")).error,
           QString("The file to replace is missing."));
}

void UpdateInstallTest::windowsHelperChecksBeforeSwapping()
{
  const QString script = UpdateInstall::windowsHelperScript();
  const int hash = script.indexOf("Get-FileHash");
  const int compare = script.indexOf("if ($hash -ne $Sha256.ToLowerInvariant()) { throw");
  const int expand = script.indexOf("Expand-Archive");
  const int swap = script.indexOf("Rename-Item -LiteralPath $Target");
  const int restart = script.indexOf("Start-Process");
  QVERIFY(hash > 0 && compare > hash);
  QVERIFY(expand > compare);
  QVERIFY(swap > expand);
  QVERIFY(restart > swap);
  // ASCII only: Windows PowerShell 5 reads a file without a byte order mark as ANSI
  for (const QChar c : script) QVERIFY(c.unicode() < 128);

  const QStringList arguments = UpdateInstall::windowsHelperArguments(
    "C:/cache/helper.ps1", "C:/cache/x.zip", QByteArray(32, '\x01'), "C:/apps/PinglyMotion", 42, true, "C:/cache/update.log");
  const QStringList start7 = {"-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-WindowStyle", "Hidden", "-File"};
  QCOMPARE(arguments.mid(0, 7), start7);
  QVERIFY(arguments.contains("-Sha256"));
  QCOMPARE(arguments.at(arguments.indexOf("-Sha256") + 1), QString::fromLatin1(QByteArray(32, '\x01').toHex()));
  QCOMPARE(arguments.at(arguments.indexOf("-WaitPid") + 1), QString("42"));
  QVERIFY(arguments.contains("-Restart"));
  QVERIFY(!UpdateInstall::windowsHelperArguments("a", "b", QByteArray(32, 0), "c", 1, false, QString()).contains("-Restart"));
}

void UpdateInstallTest::windowsHelperRunsForReal()
{
#ifndef Q_OS_WIN
  QSKIP("the helper script runs on Windows only");
#else
  const QString powershell = qEnvironmentVariable("SystemRoot", "C:\\Windows") + "\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
  QTemporaryDir dir;
  const QString root = dir.path();
  const QString script = root + "/helper.ps1";
  QVERIFY(writeFile(script, UpdateInstall::windowsHelperScript().toLatin1()));
  auto run = [&](const QStringList& arguments) -> int
  {
    QProcess process;
    process.start(powershell, arguments);
    if (!process.waitForFinished(120000)) return -100;
    qInfo("%s", process.readAllStandardError().constData());
    return process.exitCode();
  };
  // the new program, packed as the release zip is: one folder with the program
  QVERIFY(QDir(root).mkpath("src/PinglyMotion-v9.0.0-windows/data"));
  QVERIFY(writeFile(root + "/src/PinglyMotion-v9.0.0-windows/PinglyMotion.exe", "new exe"));
  QVERIFY(writeFile(root + "/src/PinglyMotion-v9.0.0-windows/data/a.txt", "new data"));
  const QString zip = root + "/new.zip";
  QCOMPARE(run({"-NoProfile", "-NonInteractive", "-Command",
                QString("Compress-Archive -LiteralPath '%1' -DestinationPath '%2'")
                .arg(QDir::toNativeSeparators(root + "/src/PinglyMotion-v9.0.0-windows"), QDir::toNativeSeparators(zip))}), 0);
  QFile zipFile(zip);
  QVERIFY(zipFile.open(QIODevice::ReadOnly));
  const QByteArray sha = QCryptographicHash::hash(zipFile.readAll(), QCryptographicHash::Sha256);
  zipFile.close();

  // the old program
  const QString target = root + "/PinglyMotion";
  QVERIFY(QDir(root).mkpath("PinglyMotion"));
  QVERIFY(writeFile(target + "/PinglyMotion.exe", "old exe"));

  // a wrong checksum: nothing changes, the zip stays
  QByteArray wrong = sha;
  wrong[0] = char(wrong[0] ^ 1);
  QCOMPARE(run(UpdateInstall::windowsHelperArguments(script, zip, wrong, target, 0, false, root + "/log.txt")), 1);
  QCOMPARE(readFile(target + "/PinglyMotion.exe"), QByteArray("old exe"));
  QVERIFY(QFile::exists(zip));
  QVERIFY(!QFile::exists(target + "-previous"));
  QVERIFY(readFile(root + "/log.txt").contains("not updated: the checksum of the update does not match"));

  // the right checksum: the folder is swapped, the old one kept beside it
  QCOMPARE(run(UpdateInstall::windowsHelperArguments(script, zip, sha, target, 0, false, root + "/log.txt")), 0);
  QCOMPARE(readFile(target + "/PinglyMotion.exe"), QByteArray("new exe"));
  QCOMPARE(readFile(target + "/data/a.txt"), QByteArray("new data"));
  QCOMPARE(readFile(target + "-previous/PinglyMotion.exe"), QByteArray("old exe"));
  QVERIFY(!QFile::exists(zip));
#endif
}

void UpdateInstallTest::downloadCheckAndInstall()
{
  const TestKey key = makeKey();
  TinyServer server;
  QVERIFY(server.isListening());
  const QByteArray manifest = manifestFor("0.9.0", NEW_PROGRAM);
  server.files.insert("update-manifest.txt", manifest);
  server.files.insert("update-manifest.txt.sig", signatureFile(key, manifest));
  server.files.insert("PinglyMotion-new.AppImage", NEW_PROGRAM);

  QTemporaryDir dir;
  QVERIFY(writeFile(dir.filePath("PinglyMotion.AppImage"), "old program"));
  const UpdateInstall::Target target = UpdateInstall::targetFor("linux", QString(), dir.filePath("PinglyMotion.AppImage"));
  const ReleaseInfo::Release release = releaseFor("0.9.0", server.base());
  const UpdateInstall::Plan plan = UpdateInstall::plan(release, target, true, true);
  QVERIFY(plan.canInstall);

  UpdateInstaller installer;
  installer.setDownloadFolder(dir.filePath("cache"));
  QSignalSpy ready(&installer, &UpdateInstaller::ready);
  QSignalSpy failed(&installer, &UpdateInstaller::failed);
  installer.start(release, plan, target, key.publicKey, "0.3.0");
  QVERIFY(ready.wait(10000) || !failed.isEmpty());
  QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));
  QCOMPARE(ready.first().first().toString(), QString("0.9.0"));
  // the downloads do not tell the language of the computer: "*" (any language) for everyone
  QVERIFY(!server.requests.isEmpty());
  for (const QByteArray& request : server.requests)
  {
    const QByteArray lower = request.toLower();
    QVERIFY2(lower.contains("\r\naccept-language: *\r\n"), request.constData());
  }
  // nothing is replaced before the program closes
  QCOMPARE(readFile(dir.filePath("PinglyMotion.AppImage")), QByteArray("old program"));
  QCOMPARE(readFile(dir.filePath("cache/PinglyMotion-new.AppImage")), NEW_PROGRAM);
#ifndef Q_OS_WIN
  installer.setPending(false);
  QVERIFY(installer.hasPending());
  installer.installPending();
  QCOMPARE(readFile(dir.filePath("PinglyMotion.AppImage")), NEW_PROGRAM);
  QVERIFY(!QFile::exists(dir.filePath("cache/PinglyMotion-new.AppImage")));
#endif
}

void UpdateInstallTest::downloadTooLargeIsStopped()
{
  const TestKey key = makeKey();
  TinyServer server;
  const QByteArray manifest = manifestFor("0.9.0", NEW_PROGRAM);
  server.files.insert("update-manifest.txt", manifest);
  server.files.insert("update-manifest.txt.sig", signatureFile(key, manifest));
  server.files.insert("PinglyMotion-new.AppImage", NEW_PROGRAM);
  server.extra = QByteArray(100000, 'x');

  QTemporaryDir dir;
  QVERIFY(writeFile(dir.filePath("PinglyMotion.AppImage"), "old program"));
  const UpdateInstall::Target target = UpdateInstall::targetFor("linux", QString(), dir.filePath("PinglyMotion.AppImage"));
  const ReleaseInfo::Release release = releaseFor("0.9.0", server.base());
  UpdateInstaller installer;
  installer.setDownloadFolder(dir.filePath("cache"));
  QSignalSpy failed(&installer, &UpdateInstaller::failed);
  installer.start(release, UpdateInstall::plan(release, target, true, true), target, key.publicKey, "0.3.0");
  QVERIFY(failed.wait(10000));
  QCOMPARE(failed.first().first().toString(), QString("The download was larger than the update description says."));
  QVERIFY(!QFile::exists(dir.filePath("cache/PinglyMotion-new.AppImage")));
  installer.installPending();
  QCOMPARE(readFile(dir.filePath("PinglyMotion.AppImage")), QByteArray("old program"));
}

void UpdateInstallTest::downloadTamperedIsRefused()
{
  const TestKey key = makeKey();
  TinyServer server;
  const QByteArray manifest = manifestFor("0.9.0", NEW_PROGRAM);
  server.files.insert("update-manifest.txt", manifest);
  server.files.insert("update-manifest.txt.sig", signatureFile(key, manifest));
  QByteArray tampered = NEW_PROGRAM;
  tampered[5] = '?';
  server.files.insert("PinglyMotion-new.AppImage", tampered);

  QTemporaryDir dir;
  QVERIFY(writeFile(dir.filePath("PinglyMotion.AppImage"), "old program"));
  const UpdateInstall::Target target = UpdateInstall::targetFor("linux", QString(), dir.filePath("PinglyMotion.AppImage"));
  const ReleaseInfo::Release release = releaseFor("0.9.0", server.base());
  UpdateInstaller installer;
  installer.setDownloadFolder(dir.filePath("cache"));
  QSignalSpy failed(&installer, &UpdateInstaller::failed);
  installer.start(release, UpdateInstall::plan(release, target, true, true), target, key.publicKey, "0.3.0");
  QVERIFY(failed.wait(10000));
  QCOMPARE(failed.first().first().toString(), QString("The downloaded file's checksum does not match. It may be damaged or changed."));
  QVERIFY(!QFile::exists(dir.filePath("cache/PinglyMotion-new.AppImage")));
  installer.setPending(true);
  QVERIFY(!installer.hasPending());
  QCOMPARE(readFile(dir.filePath("PinglyMotion.AppImage")), QByteArray("old program"));

  // a manifest signed with another key never starts the file download
  TinyServer other;
  other.files = server.files;
  other.files.insert("update-manifest.txt.sig", signatureFile(makeKey(), manifest));
  const ReleaseInfo::Release otherRelease = releaseFor("0.9.0", other.base());
  QSignalSpy failed2(&installer, &UpdateInstaller::failed);
  installer.start(otherRelease, UpdateInstall::plan(otherRelease, target, true, true), target, key.publicKey, "0.3.0");
  QVERIFY(failed2.wait(10000));
  QCOMPARE(failed2.first().first().toString(), QString("The update's signature is not valid. It may have been changed on the way."));
}

void UpdateInstallTest::updateWindowAsksFirst()
{
  UpdateNotificationDialog dialog;
  dialog.setRelease("0.9.0", "New: a button.\n", "https://github.com/pingledingle-tech/PinglyMotion/releases/tag/v0.9.0",
                    true, QString());
  dialog.show();
  auto* label = dialog.findChild<QLabel*>("updateNotificationLabel");
  QVERIFY(label->text().contains("Version 0.9.0 is available."));
  QVERIFY(label->text().contains("href=\"https://github.com/pingledingle-tech/PinglyMotion/releases/tag/v0.9.0\""));
  auto* notes = dialog.findChild<QPlainTextEdit*>("notesView");
  QVERIFY(notes->isVisible());
  QVERIFY(notes->isReadOnly());
  QCOMPARE(notes->toPlainText(), QString("New: a button."));
  QVERIFY(dialog.findChild<QLabel*>("notesTitleLabel")->isVisible());
  auto* reason = dialog.findChild<QLabel*>("reasonLabel");
  QVERIFY(reason->isVisible());
  QCOMPARE(reason->text(), QString("PinglyMotion downloads the new version, checks its signature, and installs it when PinglyMotion closes."));
  auto* update = dialog.findChild<QPushButton*>("updateNowButton");
  auto* later = dialog.findChild<QPushButton*>("laterButton");
  QVERIFY(update && later);
  QCOMPARE(update->text(), QString("Update now"));
  QCOMPARE(later->text(), QString("Later"));
  QVERIFY(update->isDefault());
  QCOMPARE(dialog.findChild<QDialogButtonBox*>("okButtonBox")->buttons().size(), 2);

  // Later: nothing is downloaded
  later->click();
  QCOMPARE(dialog.result(), int(QDialog::Rejected));
  QVERIFY(!dialog.updateChosen());

  UpdateNotificationDialog again;
  again.setRelease("0.9.0", QString(), QString(), true, QString());
  again.show();
  QVERIFY(!again.findChild<QPlainTextEdit*>("notesView")->isVisible());
  QVERIFY(again.findChild<QLabel*>("updateNotificationLabel")->text().contains("href=\"https://github.com/pingledingle-tech/PinglyMotion/releases\""));
  again.findChild<QPushButton*>("updateNowButton")->click();
  QCOMPARE(again.result(), int(QDialog::Accepted));
  QVERIFY(again.updateChosen());
}

void UpdateInstallTest::updateWindowWithoutInstall()
{
  UpdateNotificationDialog dialog;
  dialog.setRelease("0.9.0", "Notes", QString(), false, "This build of PinglyMotion has no key to check updates with.");
  dialog.show();
  QVERIFY(!dialog.findChild<QPushButton*>("updateNowButton"));
  const QList<QAbstractButton*> buttons = dialog.findChild<QDialogButtonBox*>("okButtonBox")->buttons();
  QCOMPARE(buttons.size(), 1);
  QCOMPARE(dialog.findChild<QDialogButtonBox*>("okButtonBox")->standardButton(buttons.first()), QDialogButtonBox::Ok);
  QCOMPARE(dialog.findChild<QLabel*>("reasonLabel")->text(), QString("This build of PinglyMotion has no key to check updates with."));
  QVERIFY(dialog.findChild<QLabel*>("reasonLabel")->isVisible());
  buttons.first()->click();
  QVERIFY(!dialog.updateChosen());

  // without setRelease the window is as before (the old link)
  UpdateNotificationDialog plain;
  QVERIFY(plain.findChild<QLabel*>("updateNotificationLabel")->text().contains("A new version is available."));
  QVERIFY(!plain.findChild<QPushButton*>("updateNowButton"));
}

void UpdateInstallTest::aboutHasTheInstallSwitch()
{
  UpdaterSettings::setInstallUpdates(true);
  AboutDialog dialog;
  auto* box = dialog.findChild<QCheckBox*>("installUpdatesCheckBox");
  QVERIFY(box);
  QCOMPARE(box->text(), QString("Offer to download and install updates"));
  QVERIFY(box->isChecked());
  box->click();
  QVERIFY(!UpdaterSettings::installUpdates());
  // saved at once, and read back
  UpdaterSettings::setInstallUpdates(true);
  UpdaterSettings::readSettings();
  QVERIFY(!UpdaterSettings::installUpdates());
  box->click();
  QVERIFY(UpdaterSettings::installUpdates());
  UpdaterSettings::readSettings();
  QVERIFY(UpdaterSettings::installUpdates());
  // the check switch is still there, separate
  QVERIFY(dialog.findChild<QCheckBox*>("autoUpdatesCheckBox"));
}

QTEST_MAIN(UpdateInstallTest)
#include "tst_updateinstall.moc"
