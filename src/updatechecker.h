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

#ifndef UPDATECHECKER_H
#define UPDATECHECKER_H

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>

#include "releaseinfo.h"
#include "updateinstall.h"

class QProgressDialog;
class UpdateInstaller;

#include "releaseinfo.h"

class UpdateCheckResults
{
  public:
    UpdateCheckResults();
    UpdateCheckResults(bool hasUpdates, bool hasSuccessfulUpdateCheck);
    ~UpdateCheckResults();

    bool hasUpdates();
    void setHasUpdates(bool hasUpdates);
    bool hasSuccessfulUpdateCheck();
    void setHasSuccessfulUpdateCheck(bool hasSuccessfulUpdateCheck);

  private:
    bool m_hasUpdates;
    bool m_hasSuccessfulUpdateCheck;
};

class UpdateChecker : public QObject
{
  Q_OBJECT

  public:
    UpdateChecker(QObject* parent = nullptr,
                  QWidget* parentWidget = nullptr);
    // for the tests only: ask another address (a server on 127.0.0.1) and read another NEWS file
    UpdateChecker(QObject* parent, QWidget* parentWidget, const QString& url, const QString& newsFilePath);
    ~UpdateChecker();

    void onStartup();

    bool hasNews();

    // the newest release the last check found newer than this program (version empty if none)
    const ReleaseInfo::Release& newestRelease() const { return m_newestRelease; }

  signals:
    void updateCheckFinished();

  public slots:
    void checkUpdates();
    bool showNews();

  private slots:
    void replyFinished(QNetworkReply* reply);
    void installerReady(const QString& version);
    void installerFailed(const QString& reason);

  private:
    UpdateCheckResults processUpdates(const QByteArray& updates);

    enum class DialogType
    {
      UpdateNotification = 1,
      WhatsNew = 2
    };

    void readNews();
    bool tryWriteCurrentVersion();

    bool execDialog(DialogType dialogType);
    void startInstall(const UpdateInstall::Plan& plan, const UpdateInstall::Target& target);

    UpdateInstaller* m_installer = nullptr;
    QPointer<QProgressDialog> m_progress;

    QScopedPointer<QNetworkAccessManager> m_networkAccessManager;

    QWidget* m_parentWidget;

    QString m_news;
    ReleaseInfo::Release m_newestRelease;

    const QString m_url;
    const QString m_newsFilePath;
};

#endif
