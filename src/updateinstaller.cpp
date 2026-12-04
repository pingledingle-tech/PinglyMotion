/*
 * PinglyMotion - downloads and checks a signed update, then installs it when the program closes (WP-03)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QDir>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>

#include "constants.h"
#include "logging.h"
#include "updateinstaller.h"
#include "updateverify.h"

UpdateInstaller::UpdateInstaller(QObject* parent) :
  QObject(parent)
{
  m_folder = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/update";
}

void UpdateInstaller::start(const ReleaseInfo::Release& release, const UpdateInstall::Plan& plan,
                            const UpdateInstall::Target& target, const QByteArray& publicKey,
                            const QString& installedVersion)
{
  if (isRunning()) return;
  m_release = release;
  m_plan = plan;
  m_target = target;
  m_publicKey = publicKey;
  m_installedVersion = installedVersion;
  m_manifest.clear();
  m_prepared = UpdateInstall::Prepared();
  m_pending = false;
  if (!plan.canInstall)
  {
    fail(plan.reason);
    return;
  }
  fetch(plan.manifestUrl, Step::Manifest);
}

void UpdateInstaller::cancel()
{
  if (m_reply) m_reply->abort();
}

void UpdateInstaller::fetch(const QString& url, Step step)
{
  m_step = step;
  m_buffer.clear();
  m_received = 0;
  switch (step)
  {
    case Step::Manifest: m_limit = UpdateVerify::MAX_MANIFEST_BYTES; break;
    case Step::Signature: m_limit = UpdateVerify::MAX_SIGNATURE_FILE_BYTES; break;
    case Step::File: m_limit = m_prepared.file->size; break;
    case Step::None: m_limit = 0; break;
  }
  if (step == Step::File)
  {
    if (!QDir().mkpath(m_folder))
    {
      fail(tr("The update could not be saved on this PC."));
      return;
    }
    m_download = QDir(m_folder).filePath(m_prepared.file->name);
    m_file.setFileName(m_download);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
      fail(tr("The update could not be saved on this PC."));
      return;
    }
  }
  QNetworkRequest request{QUrl(url)};
  request.setHeader(QNetworkRequest::UserAgentHeader,
                    QString("PinglyMotion/%1").arg(Constants::versionNumberString()));
  // Qt would otherwise add the language of the computer; "*" (any language) is the same for everyone
  request.setRawHeader("Accept-Language", "*");
  // GitHub's release files redirect to its download host; only https to https is followed
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
  m_reply = m_network.get(request);
  connect(m_reply, &QNetworkReply::readyRead, this, &UpdateInstaller::onReadyRead);
  connect(m_reply, &QNetworkReply::finished, this, &UpdateInstaller::onFinished);
  connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64)
  {
    if (m_step == Step::File) emit progress(received, m_limit);
  });
}

void UpdateInstaller::onReadyRead()
{
  if (!m_reply) return;
  if (m_limit < 0) return;
  const QByteArray chunk = m_reply->readAll();
  m_received += chunk.size();
  // never more than promised: a longer answer is stopped at once
  if (m_received > m_limit)
  {
    m_limit = -1;
    m_reply->abort();
    return;
  }
  if (m_step == Step::File)
  {
    if (m_file.write(chunk) != chunk.size())
    {
      m_limit = -2;
      m_reply->abort();
    }
  }
  else m_buffer.append(chunk);
}

void UpdateInstaller::onFinished()
{
  QNetworkReply* reply = m_reply;
  if (!reply) return;
  onReadyRead();
  const bool ok = reply->error() == QNetworkReply::NoError && m_limit >= 0;
  const bool cancelled = reply->error() == QNetworkReply::OperationCanceledError && m_limit >= 0;
  const Step step = m_step;
  const qint64 limit = m_limit;
  m_reply = nullptr;
  reply->deleteLater();
  if (step == Step::File) m_file.close();

  if (!ok)
  {
    if (step == Step::File) QFile::remove(m_download);
    if (limit == -1) fail(tr("The download was larger than the update description says."));
    else if (limit == -2) fail(tr("The update could not be saved on this PC."));
    else if (cancelled) fail(tr("The download was stopped."));
    else fail(tr("The update could not be downloaded. Check the internet connection and try again later."));
    return;
  }

  switch (step)
  {
    case Step::Manifest:
      m_manifest = m_buffer;
      fetch(m_plan.signatureUrl, Step::Signature);
      return;
    case Step::Signature:
      m_prepared = UpdateInstall::checkManifest(m_manifest, m_buffer, m_publicKey, m_installedVersion, m_release,
                                                m_target.platform);
      if (!m_prepared.ok())
      {
        fail(m_prepared.error);
        return;
      }
      fetch(m_prepared.url, Step::File);
      return;
    case Step::File:
    {
      const UpdateVerify::Check check = UpdateVerify::verifyFile(m_download, *m_prepared.file);
      if (!check.ok())
      {
        QFile::remove(m_download);
        fail(check.error);
        return;
      }
      m_step = Step::None;
      emit ready(m_release.version);
      return;
    }
    case Step::None:
      return;
  }
}

void UpdateInstaller::fail(QString reason)
{
  m_step = Step::None;
  m_pending = false;
  // nothing from a failed attempt can be installed later
  m_prepared = UpdateInstall::Prepared();
  m_download.clear();
  qCWarning(lcUpdate, "Update not installed: %s", qPrintable(reason));
  emit failed(reason);
}

void UpdateInstaller::setPending(bool restart)
{
  if (!m_prepared.ok() || m_download.isEmpty()) return;
  m_pending = true;
  m_restart = restart;
}

void UpdateInstaller::installPending()
{
  if (!m_pending) return;
  m_pending = false;
#ifdef Q_OS_WASM
  // the web build has no update to install (the browser always loads the newest page) and no QProcess
#else
  if (m_target.platform == "linux")
  {
    const UpdateVerify::Check check = UpdateInstall::replaceFile(m_download, *m_prepared.file, m_target.path);
    QFile::remove(m_download);
    if (!check.ok())
    {
      qCWarning(lcUpdate, "Update not installed: %s", qPrintable(check.error));
      return;
    }
    qCInfo(lcUpdate, "Updated to version %s", qPrintable(m_release.version));
    // only the file that was just checked twice is started
    if (m_restart) QProcess::startDetached(m_target.path, QStringList());
  }
  else if (m_target.platform == "windows")
  {
    const QString script = QDir(m_folder).filePath("pinglymotion-update.ps1");
    QFile file(script);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || file.write(UpdateInstall::windowsHelperScript().toLatin1()) < 0)
    {
      qCWarning(lcUpdate, "Update not installed: the helper could not be written");
      return;
    }
    file.close();
    const QString powershell = qEnvironmentVariable("SystemRoot", "C:\\Windows")
                               + "\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
    const QStringList arguments = UpdateInstall::windowsHelperArguments(
      script, m_download, m_prepared.file->sha256, m_target.path, QCoreApplication::applicationPid(), m_restart,
      QDir(m_folder).filePath("update.log"));
    if (!QProcess::startDetached(powershell, arguments))
    {
      qCWarning(lcUpdate, "Update not installed: the helper could not be started");
    }
  }
#endif
}
