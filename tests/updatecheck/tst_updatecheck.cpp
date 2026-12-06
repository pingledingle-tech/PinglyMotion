/*
 * PinglyMotion - tests of the update check (docs/SECURITY_PRIVACY.md, section 1)
 *
 * src/updatechecker.* asks a very small web server on 127.0.0.1 instead of GitHub (the test
 * constructor), so nothing goes to the internet. Checked: the request (address, User-Agent,
 * Accept, not the computer's language, nothing else of the user's), an answer over 1 MB is ignored, a failed check is tried
 * again at the next start, What's new comes before the check on the first start of a version,
 * no check when the switch is off, the check is off until the user turns it on (asked on the welcome
 * card) and the install offer is on by default.
 * The settings are written to a temporary folder.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QDialog>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include "constants.h"
#include "releaseinfo.h"
#include "updatechecker.h"
#include "updatersettings.h"

namespace
{
  // a very small web server on 127.0.0.1: keeps every request and gives the same answer to all
  class TinyServer : public QTcpServer
  {
    public:
      QList<QByteArray> requests;
      int status = 200;
      QByteArray body = "[]";
      bool withLength = true;

      TinyServer() { listen(QHostAddress::LocalHost); }

      // the real address of the update check with this server in place of api.github.com
      QString url() const
      {
        QUrl url(ReleaseInfo::apiUrl());
        url.setScheme("http");
        url.setHost("127.0.0.1");
        url.setPort(serverPort());
        return url.toString();
      }

    protected:
      void incomingConnection(qintptr handle) override
      {
        auto* socket = new QTcpSocket(this);
        socket->setSocketDescriptor(handle);
        auto* buffer = new QByteArray;
        connect(socket, &QTcpSocket::readyRead, socket, [this, socket, buffer]()
        {
          buffer->append(socket->readAll());
          if (!buffer->contains("\r\n\r\n")) return;
          requests << *buffer;
          buffer->clear();
          QByteArray answer = "HTTP/1.1 " + QByteArray::number(status) + (status == 200 ? " OK" : " Error") + "\r\n";
          if (withLength) answer += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
          answer += "Content-Type: application/json\r\nConnection: close\r\n\r\n" + body;
          socket->write(answer);
          socket->disconnectFromHost();
        });
        connect(socket, &QTcpSocket::disconnected, socket, [socket, buffer]()
        {
          delete buffer;
          socket->deleteLater();
        });
      }
  };

  // a GitHub answer with one old release (never newer than this program, so no update window)
  // whose release text makes the whole answer exactly `size` bytes
  QByteArray oldReleaseAnswer(int size)
  {
    const QByteArray head = R"([{"tag_name":"v0.0.1","prerelease":true,"body":")";
    const QByteArray tail = R"("}])";
    return head + QByteArray(size - head.size() - tail.size(), 'n') + tail;
  }

  // closes every window that waits with exec() and remembers which class it was
  class DialogCloser : public QObject
  {
    public:
      QStringList seen;

      DialogCloser()
      {
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]()
        {
          if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget()))
          {
            seen << dialog->metaObject()->className();
            dialog->reject();
          }
        });
        timer->start(20);
      }
  };

  bool writeFile(const QString& path, const QByteArray& data)
  {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
  }
}

class UpdateCheckTest : public QObject
{
  Q_OBJECT

  private slots:
    void initTestCase();
    void init();
    void checkIsOffUntilAskedAndInstallOfferIsOn();
    void requestSendsOnlyNameVersionAndJson();
    void answerOverOneMegabyteIsIgnored();
    void answerWithoutLengthOverOneMegabyteIsIgnored();
    void failedCheckIsTriedAgainAtTheNextStart();
    void whatsNewComesFirstAndThenTheCheck();
    void noCheckWhenTheSwitchIsOff();

  private:
    // runs one update check against the server and waits until it is done
    bool runCheck(UpdateChecker& checker);

    QTemporaryDir m_settingsDir;
    QTemporaryDir m_newsDir;
};

void UpdateCheckTest::initTestCase()
{
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_settingsDir.isValid());
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void UpdateCheckTest::init()
{
  // the first test reads the values a new program starts with, so nothing is set before it
  if (QLatin1String(QTest::currentTestFunction()) == QLatin1String("checkIsOffUntilAskedAndInstallOfferIsOn")) return;
  // what UpdateChecker reads and writes: start every test from the stored state "never checked"
  UpdaterSettings::setLastSuccessfulCheck("Never");
  UpdaterSettings::setHasAutomaticUpdates(true);
  UpdaterSettings::setInstallUpdates(true);
  UpdaterSettings::setGreatestInstalledVersion(Constants::versionNumberString());
  UpdaterSettings::writeSettings();
}

bool UpdateCheckTest::runCheck(UpdateChecker& checker)
{
  QSignalSpy finished(&checker, &UpdateChecker::updateCheckFinished);
  checker.checkUpdates();
  return finished.wait(10000);
}

// a program that never saved its settings does not check for updates until the user says so (the welcome
// card asks; old finding R2-02, 6 Dec 2026), and offers to install them when it does; an older settings
// file without the install switch also gets the offer, and one that had the check on keeps it on
void UpdateCheckTest::checkIsOffUntilAskedAndInstallOfferIsOn()
{
  // no settings file: a program that never saved its settings
  QFile::remove(m_settingsDir.filePath(Constants::organizationName() + "/" + Constants::applicationName() + ".ini"));
  QSettings fresh(QSettings::IniFormat, QSettings::UserScope, Constants::organizationName(), Constants::applicationName());
  fresh.clear();
  fresh.sync();
  // the defaults are the values a new program starts with: read them before anything sets them
  // (this test runs first in a program of its own, and init() skips it)
  QVERIFY(!UpdaterSettings::hasAutomaticUpdates());
  QVERIFY(UpdaterSettings::installUpdates());
  UpdaterSettings::readSettings();
  QVERIFY(!UpdaterSettings::hasAutomaticUpdates());
  QVERIFY(UpdaterSettings::installUpdates());

  // a settings file from before the install switch existed (WP-03)
  fresh.beginGroup("updater_settings");
  fresh.beginGroup("1.0");
  fresh.setValue("has_automatic_updates", true);
  fresh.setValue("last_successful_check", "Never");
  fresh.endGroup();
  fresh.endGroup();
  fresh.sync();
  UpdaterSettings::setInstallUpdates(false);
  UpdaterSettings::readSettings();
  QVERIFY(UpdaterSettings::installUpdates());
  QVERIFY(UpdaterSettings::hasAutomaticUpdates());   // the older file had the check on: it stays on
}

// the request goes to the releases list of this project, says only the program name and version
// (User-Agent) and that it wants JSON (Accept), and carries no cookie, no login and no other
// header of its own
void UpdateCheckTest::requestSendsOnlyNameVersionAndJson()
{
  TinyServer server;
  server.body = oldReleaseAnswer(200);
  UpdateChecker checker(nullptr, nullptr, server.url(), m_newsDir.filePath("NEWS"));
  QVERIFY(runCheck(checker));
  QCOMPARE(server.requests.size(), 1);

  const QList<QByteArray> lines = server.requests.first().split('\n');
  QCOMPARE(lines.first().trimmed(), QByteArray("GET /repos/pingledingle-tech/PinglyMotion/releases?per_page=10 HTTP/1.1"));
  QMap<QByteArray, QByteArray> headers;
  for (int i = 1; i < lines.size(); ++i)
  {
    const QByteArray line = lines[i].trimmed();
    const int colon = line.indexOf(':');
    if (colon > 0) headers.insert(line.left(colon).toLower(), line.mid(colon + 1).trimmed());
  }
  QCOMPARE(headers.value("user-agent"), ("PinglyMotion/" + Constants::versionNumberString()).toUtf8());
  QCOMPARE(headers.value("accept"), QByteArray("application/vnd.github+json"));
  QVERIFY(!headers.contains("cookie"));
  QVERIFY(!headers.contains("authorization"));
  QVERIFY(!headers.contains("referer"));
  QVERIFY(!headers.contains("x-github-api-version"));
  // not the language of the computer: "*" (any language), the same for everyone
  QCOMPARE(headers.value("accept-language"), QByteArray("*"));
  // the only other headers are the ones Qt adds to every request: the host, how the answer
  // may be compressed and the connection
  const QList<QByteArray> allowed = {"host", "user-agent", "accept", "accept-encoding", "accept-language", "connection"};
  for (auto it = headers.cbegin(); it != headers.cend(); ++it)
    QVERIFY2(allowed.contains(it.key()), it.key().constData());
  qInfo("Headers sent: %s", headers.keys().join(", ").constData());

  // a good answer counts as a successful check
  QVERIFY(UpdaterSettings::lastSuccessfulCheck() != "Never");
}

// "An answer over 1 MB is stopped and ignored": the same answer just under 1 MB is read, just
// over it is not (no successful check, so the next start asks again)
void UpdateCheckTest::answerOverOneMegabyteIsIgnored()
{
  TinyServer server;
  server.body = oldReleaseAnswer(1024 * 1024);
  UpdateChecker checker(nullptr, nullptr, server.url(), m_newsDir.filePath("NEWS"));
  QVERIFY(runCheck(checker));
  QVERIFY(UpdaterSettings::lastSuccessfulCheck() != "Never");

  UpdaterSettings::setLastSuccessfulCheck("Never");
  server.body = oldReleaseAnswer(1024 * 1024 + 1);
  QVERIFY(runCheck(checker));
  QCOMPARE(UpdaterSettings::lastSuccessfulCheck(), QString("Never"));

  server.body = oldReleaseAnswer(5 * 1024 * 1024);
  QVERIFY(runCheck(checker));
  QCOMPARE(UpdaterSettings::lastSuccessfulCheck(), QString("Never"));
}

// the same when the server does not say the length first (the answer ends when it closes)
void UpdateCheckTest::answerWithoutLengthOverOneMegabyteIsIgnored()
{
  TinyServer server;
  server.withLength = false;
  server.body = oldReleaseAnswer(3 * 1024 * 1024);
  UpdateChecker checker(nullptr, nullptr, server.url(), m_newsDir.filePath("NEWS"));
  QVERIFY(runCheck(checker));
  QCOMPARE(UpdaterSettings::lastSuccessfulCheck(), QString("Never"));
}

// "After a failed check it tries again at the next start": an error answer or no server leave
// the last successful check as it was, so the check is still due; the next start asks again
void UpdateCheckTest::failedCheckIsTriedAgainAtTheNextStart()
{
  const QString newsPath = m_newsDir.filePath("NEWS");
  QFile::remove(newsPath);
  TinyServer server;
  server.status = 500;
  server.body = oldReleaseAnswer(200);
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QVERIFY(runCheck(checker));
  }
  QCOMPARE(UpdaterSettings::lastSuccessfulCheck(), QString("Never"));

  // no server at that address at all
  {
    TinyServer gone;
    const QString url = gone.url();
    gone.close();
    UpdateChecker checker(nullptr, nullptr, url, newsPath);
    QVERIFY(runCheck(checker));
  }
  QCOMPARE(UpdaterSettings::lastSuccessfulCheck(), QString("Never"));
  QVERIFY(ReleaseInfo::checkIsDue(UpdaterSettings::lastSuccessfulCheck(), QDateTime::currentDateTime()));

  // the next start (same version, so no What's new) asks again by itself
  server.status = 200;
  server.requests.clear();
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QSignalSpy finished(&checker, &UpdateChecker::updateCheckFinished);
    checker.onStartup();
    QVERIFY(finished.wait(10000));
  }
  QCOMPARE(server.requests.size(), 1);
  QVERIFY(UpdaterSettings::lastSuccessfulCheck() != "Never");

  // and a start soon after a successful check does not ask
  server.requests.clear();
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    checker.onStartup();
    QTest::qWait(500);
  }
  QCOMPARE(server.requests.size(), 0);
}

// "On the first start of a new version, the What's new window is shown instead (when the NEWS
// file is next to the program) and there is no check": the window comes, nothing is asked;
// the next start of the same version checks
void UpdateCheckTest::whatsNewComesFirstAndThenTheCheck()
{
  const QString newsPath = m_newsDir.filePath("NEWS");
  QVERIFY(writeFile(newsPath, "New in this version: a test.\n"));
  TinyServer server;
  server.body = oldReleaseAnswer(200);
  DialogCloser closer;

  // the first start of this version: an older version was the newest one started before
  UpdaterSettings::setGreatestInstalledVersion("0.0.1");
  UpdaterSettings::writeSettings();
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QVERIFY(checker.hasNews());
    checker.onStartup();
    QTest::qWait(500);
  }
  QCOMPARE(closer.seen, QStringList() << "WhatsNewDialog");
  QCOMPARE(server.requests.size(), 0);
  QCOMPARE(UpdaterSettings::greatestInstalledVersion(), Constants::versionNumberString());

  // the next start of the same version: no window, the check runs
  closer.seen.clear();
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QSignalSpy finished(&checker, &UpdateChecker::updateCheckFinished);
    checker.onStartup();
    QVERIFY(finished.wait(10000));
  }
  QVERIFY(closer.seen.isEmpty());
  QCOMPARE(server.requests.size(), 1);

  // without a NEWS file the first start of a version checks at once
  QFile::remove(newsPath);
  UpdaterSettings::setGreatestInstalledVersion("0.0.1");
  UpdaterSettings::setLastSuccessfulCheck("Never");
  UpdaterSettings::writeSettings();
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QSignalSpy finished(&checker, &UpdateChecker::updateCheckFinished);
    checker.onStartup();
    QVERIFY(finished.wait(10000));
  }
  QVERIFY(closer.seen.isEmpty());
  QCOMPARE(server.requests.size(), 2);
}

// "You turn it off with Check for updates automatically": then a start never asks, also when the
// check is due
void UpdateCheckTest::noCheckWhenTheSwitchIsOff()
{
  const QString newsPath = m_newsDir.filePath("NEWS");
  QFile::remove(newsPath);
  UpdaterSettings::setHasAutomaticUpdates(false);
  UpdaterSettings::writeSettings();
  TinyServer server;
  {
    UpdateChecker checker(nullptr, nullptr, server.url(), newsPath);
    QVERIFY(!UpdaterSettings::hasAutomaticUpdates());
    checker.onStartup();
    QTest::qWait(500);
  }
  QCOMPARE(server.requests.size(), 0);
}

QTEST_MAIN(UpdateCheckTest)
#include "tst_updatecheck.moc"
