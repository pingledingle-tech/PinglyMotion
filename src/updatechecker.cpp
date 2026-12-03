/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree                                          *
 *   Zi Ree @ SecondLife                                                   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#include <QCoreApplication>
#include <QDesktopServices>
#include <QFile>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressDialog>
#include <QPushButton>
#include <QScopedPointer>

#include "constants.h"
#include "releaseinfo.h"

#include "settings.h"
#include "updateinstall.h"
#include "updateinstaller.h"
#include "updatenotificationdialog.h"
#include "updatersettings.h"
#include "updateverify.h"
#include "versionnumber.h"

#include "updatechecker.h"
#include "whatsnewdialog.h"

namespace
{
  // the most of the release information that is read (GitHub's answer is a few KB)
  const qint64 MAX_REPLY_BYTES = 1024 * 1024;
}

UpdateCheckResults::UpdateCheckResults() :
  m_hasUpdates(false),
  m_hasSuccessfulUpdateCheck(false)
{
}

UpdateCheckResults::UpdateCheckResults(bool hasUpdates, bool hasSuccessfulUpdateCheck) :
  m_hasUpdates(hasUpdates),
  m_hasSuccessfulUpdateCheck(hasSuccessfulUpdateCheck)
{
}

UpdateCheckResults::~UpdateCheckResults()
{
}

bool UpdateCheckResults::hasUpdates()
{
  return m_hasUpdates;
}

void UpdateCheckResults::setHasUpdates(bool hasUpdates)
{
  m_hasUpdates = hasUpdates;
}

bool UpdateCheckResults::hasSuccessfulUpdateCheck()
{
  return m_hasSuccessfulUpdateCheck;
}

void UpdateCheckResults::setHasSuccessfulUpdateCheck(bool hasSuccessfulUpdateCheck)
{
  m_hasSuccessfulUpdateCheck = hasSuccessfulUpdateCheck;
}


UpdateChecker::UpdateChecker(QObject* parent, QWidget* parentWidget) :
  // next to the program, not in the current folder (AppImage, shortcuts)
  UpdateChecker(parent, parentWidget, ReleaseInfo::apiUrl(), QCoreApplication::applicationDirPath() + "/NEWS")
{
}

UpdateChecker::UpdateChecker(QObject* parent, QWidget* parentWidget, const QString& url, const QString& newsFilePath) :
  QObject(parent),
  m_networkAccessManager(new QNetworkAccessManager),
  m_parentWidget(parentWidget),
  m_news(""),
  m_url(url),
  m_newsFilePath(newsFilePath)
{
  UpdaterSettings::readSettings();
  readNews();

  connect(m_networkAccessManager.data(), &QNetworkAccessManager::finished, this, &UpdateChecker::replyFinished);

  // signed updates (WP-03): installed only after the user said yes, when the program quits
  m_installer = new UpdateInstaller(this);
  connect(m_installer, &UpdateInstaller::ready, this, &UpdateChecker::installerReady);
  connect(m_installer, &UpdateInstaller::failed, this, &UpdateChecker::installerFailed);
  connect(qApp, &QCoreApplication::aboutToQuit, m_installer, &UpdateInstaller::installPending);
}

UpdateChecker::~UpdateChecker()
{
  UpdaterSettings::writeSettings();
}

void UpdateChecker::onStartup()
{
  VersionNumber greatestInstalledVersion(UpdaterSettings::greatestInstalledVersion());

  bool wasNewsShown = false;
  // Check validity
  if (greatestInstalledVersion.isValid())
  {
    // If valid, compare with current version
    if (greatestInstalledVersion.compare(Constants::versionNumber()) < 0)
    {
      // If less, try to write the current version
      // then show news if successful
      if (tryWriteCurrentVersion())
      {
        wasNewsShown = showNews();
      }
    }
  }
  else
  {
    // If invalid, try to write the current version
    // then show news if successful
    if (tryWriteCurrentVersion())
    {
      wasNewsShown = showNews();
    }
  }

#ifdef Q_OS_WASM
  wasNewsShown = true;  // no update check in the web version (checkUpdates)
#endif
  if (!wasNewsShown && UpdaterSettings::hasAutomaticUpdates())
  {
    if (ReleaseInfo::checkIsDue(UpdaterSettings::lastSuccessfulCheck(), QDateTime::currentDateTime()))
    {
      checkUpdates();
    }
  }
}

bool UpdateChecker::hasNews()
{
  return !m_news.isEmpty();
}

void UpdateChecker::checkUpdates()
{
#ifdef Q_OS_WASM
  // the web version has no update check: the browser always loads the newest page
  // (and refuses the User-Agent header GitHub needs)
  emit updateCheckFinished();
  return;
#endif
  QNetworkRequest request{QUrl(m_url)};
  // GitHub refuses requests without a User-Agent
  request.setHeader(QNetworkRequest::UserAgentHeader,
                    ReleaseInfo::userAgent(Constants::versionNumberString()));
  request.setRawHeader("Accept", "application/vnd.github+json");
  // Qt would otherwise add the language of the computer; "*" (any language) is the same for everyone
  request.setRawHeader("Accept-Language", "*");
  QNetworkReply* reply = m_networkAccessManager->get(request);
  // the release information is a few KB; a far larger answer is stopped (issue 252)
  connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64)
  {
    if (received > MAX_REPLY_BYTES) reply->abort();
  });
}

bool UpdateChecker::showNews()
{
  bool canShowNews = hasNews();

  if (canShowNews)
  {
    execDialog(DialogType::WhatsNew);
  }

  return canShowNews;
}

void UpdateChecker::replyFinished(QNetworkReply* reply)
{
  // a failed or stopped request is not read: it is the same as no answer (issue 252)
  QByteArray answer;
  if (reply->error() == QNetworkReply::NoError) answer = reply->read(MAX_REPLY_BYTES + 1);
  if (answer.size() > MAX_REPLY_BYTES) answer.clear();
  UpdateCheckResults updateCheckResults = processUpdates(answer);
  if (updateCheckResults.hasUpdates())
  {
    execDialog(DialogType::UpdateNotification);
  }
  if (updateCheckResults.hasSuccessfulUpdateCheck())
  {
    UpdaterSettings::setLastSuccessfulCheck(QDateTime::currentDateTime().toString());
  }
  emit updateCheckFinished();
  reply->deleteLater();
}

UpdateCheckResults UpdateChecker::processUpdates(const QByteArray& updates)
{
  // GitHub's answer lists the newest releases, pre-releases included
  const std::optional<ReleaseInfo::Release> newest = ReleaseInfo::newestRelease(updates);

  UpdateCheckResults results;
  if (!newest)
  {
    qDebug("Update check: no usable release in the answer");
    return results;
  }

  results.setHasSuccessfulUpdateCheck(true);
  // the full release version ("0.3.0-beta.2"), so a newer beta of the same numbers is found
  const std::optional<ReleaseInfo::Release> newer = ReleaseInfo::newerRelease(updates, Constants::releaseVersion());
  if (newer)
  {
    results.setHasUpdates(true);
    m_newestRelease = *newer;
  }
  return results;
}

void UpdateChecker::readNews()
{
  QFile file(m_newsFilePath);
  if (file.exists()
      && file.open(QIODevice::ReadOnly
                 | QIODevice::Text))
  {
    m_news = static_cast<QString>(file.readAll());
  }
}

bool UpdateChecker::tryWriteCurrentVersion()
{
  bool isSuccessful = false;

  QString oldValue = UpdaterSettings::greatestInstalledVersion();

  UpdaterSettings::setGreatestInstalledVersion(Constants::versionNumberString());

  UpdaterSettings::writeSettings();
  UpdaterSettings::setGreatestInstalledVersion(oldValue);
  UpdaterSettings::readSettings();

  VersionNumber greatestInstalledVersion(UpdaterSettings::greatestInstalledVersion());
  if (greatestInstalledVersion.isValid()
      && greatestInstalledVersion.compare(Constants::versionNumber()) == 0)
  {
    isSuccessful = true;
  }

  return isSuccessful;
}

void UpdateChecker::startInstall(const UpdateInstall::Plan& plan, const UpdateInstall::Target& target)
{
  m_progress = new QProgressDialog(tr("Downloading version %1...").arg(m_newestRelease.version), tr("Stop"), 0, 100,
                                   m_parentWidget);
  m_progress->setWindowTitle(tr("Update"));
  m_progress->setAttribute(Qt::WA_DeleteOnClose);
  m_progress->setMinimumDuration(0);
  m_progress->setValue(0);
  connect(m_progress, &QProgressDialog::canceled, m_installer, &UpdateInstaller::cancel);
  connect(m_installer, &UpdateInstaller::progress, m_progress, [this](qint64 received, qint64 total)
  {
    if (m_progress && total > 0) m_progress->setValue(int(received * 100 / total));
  });
  m_installer->start(m_newestRelease, plan, target, UpdateVerify::builtInPublicKey(), Constants::releaseVersion());
}

void UpdateChecker::installerReady(const QString& version)
{
  if (m_progress) m_progress->close();
  QMessageBox box(QMessageBox::Information, tr("Update"),
                  tr("Version %1 is downloaded and its signature is checked.").arg(version), QMessageBox::NoButton,
                  m_parentWidget);
  box.setInformativeText(tr("It is installed when PinglyMotion closes. Your work is not changed."));
  QPushButton* now = box.addButton(tr("Close and update now"), QMessageBox::AcceptRole);
  now->setObjectName("closeAndUpdateButton");
  QPushButton* later = box.addButton(tr("When I close PinglyMotion"), QMessageBox::RejectRole);
  later->setObjectName("updateOnCloseButton");
  box.setDefaultButton(now);
  box.exec();
  const bool restart = box.clickedButton() == now;
  m_installer->setPending(restart);
  // the normal close: unsaved work is asked about first; if the user stays, it installs at the next close
  if (restart && m_parentWidget) m_parentWidget->window()->close();
}

void UpdateChecker::installerFailed(const QString& reason)
{
  if (m_progress) m_progress->close();
  QMessageBox::warning(m_parentWidget, tr("Update"),
                       tr("The update was not installed. Your PinglyMotion is unchanged.") + "\n\n" + reason);
}

bool UpdateChecker::execDialog(DialogType dialogType)
{
  QScopedPointer<QDialog> dialog;

  switch (dialogType)
  {
    case DialogType::UpdateNotification:
    {
      const UpdateInstall::Target target = UpdateInstall::currentTarget();
      const UpdateInstall::Plan plan = UpdateInstall::plan(m_newestRelease, target,
                                                           !UpdateVerify::builtInPublicKey().isEmpty(),
                                                           UpdaterSettings::installUpdates());
      auto* notification = new UpdateNotificationDialog(m_parentWidget);
      notification->setRelease(m_newestRelease.version, m_newestRelease.notes, m_newestRelease.pageUrl,
                               plan.canInstall && !m_installer->isRunning() && !m_installer->hasPending(), plan.reason);
      dialog.reset(notification);
      const bool result = dialog->exec();
      if (notification->updateChosen()) startInstall(plan, target);
      return result;
    }
    case DialogType::WhatsNew:
      dialog.reset(new WhatsNewDialog(m_news, m_parentWidget));
      break;
  }

  return dialog->exec();
}
