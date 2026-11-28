/*
 * PinglyMotion - downloads and checks a signed update, then installs it when the program closes (WP-03)
 *
 * Runs only after the user said yes in the update window. Steps:
 *   1. download the release's update manifest and its signature (small, size-limited)
 *   2. UpdateInstall::checkManifest: signature, newer version, same version as the release
 *   3. download the file for this system into the cache folder, never more bytes than the manifest names
 *   4. UpdateVerify::verifyFile: exact size and SHA-256
 *   5. ready(): the window asks when to install; installPending() runs when the program quits
 *      (Linux: UpdateInstall::replaceFile; Windows: the helper script, which checks the SHA-256 again)
 * Any failure: failed() with a plain reason; nothing is replaced and nothing downloaded is run.
 *
 * Desktop-only part (docs/DEV.md, web-ready rule 3).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UPDATEINSTALLER_H
#define UPDATEINSTALLER_H

#include <QFile>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>

#include "releaseinfo.h"
#include "updateinstall.h"

#include <QNetworkReply>

class UpdateInstaller : public QObject
{
  Q_OBJECT

  public:
    explicit UpdateInstaller(QObject* parent = nullptr);

    // starts the download; plan must have canInstall
    void start(const ReleaseInfo::Release& release, const UpdateInstall::Plan& plan, const UpdateInstall::Target& target,
               const QByteArray& publicKey, const QString& installedVersion);
    void cancel();
    bool isRunning() const { return m_reply != nullptr; }

    // after ready(): install when the program quits; restart starts the new version afterwards
    void setPending(bool restart);
    bool hasPending() const { return m_pending; }
    // called when the program quits (QCoreApplication::aboutToQuit)
    void installPending();

    // the folder the update is downloaded to (overridable for tests)
    void setDownloadFolder(const QString& folder) { m_folder = folder; }

  signals:
    void progress(qint64 received, qint64 total);
    void ready(const QString& version);
    void failed(const QString& reason);

  private:
    enum class Step { None, Manifest, Signature, File };

    void fetch(const QString& url, Step step);
    void onReadyRead();
    void onFinished();
    void fail(QString reason);  // by value: callers pass members that fail() clears

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_reply;
    Step m_step = Step::None;
    qint64 m_limit = 0;
    qint64 m_received = 0;
    QByteArray m_buffer;
    QFile m_file;

    ReleaseInfo::Release m_release;
    UpdateInstall::Plan m_plan;
    UpdateInstall::Target m_target;
    QByteArray m_publicKey;
    QString m_installedVersion;
    QByteArray m_manifest;
    UpdateInstall::Prepared m_prepared;
    QString m_folder;
    QString m_download;

    bool m_pending = false;
    bool m_restart = false;
};

#endif
