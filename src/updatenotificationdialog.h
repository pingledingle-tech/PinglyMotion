/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree   *
 *   Zi Ree @ SecondLife   *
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

#ifndef UPDATENOTIFICATIONDIALOG_H
#define UPDATENOTIFICATIONDIALOG_H

#include <QDialog>
#include <QScopedPointer>

namespace Ui {
class UpdateNotificationDialog;
}

class UpdateNotificationDialog : public QDialog
{
  Q_OBJECT

  public:
    explicit UpdateNotificationDialog(QWidget* parent = nullptr);
    ~UpdateNotificationDialog();

    // Shows the new version, its release text and either an "Update now" button
    // (canInstall) or the reason why only the download page is offered.
    void setRelease(const QString& version, const QString& notes, const QString& pageUrl,
                    bool canInstall, const QString& reason);
    // true when the user chose "Update now"
    bool updateChosen() const { return m_updateChosen; }

  private slots:
    void on_autoUpdatesCheckBox_stateChanged(int state);

  private:
    QScopedPointer<Ui::UpdateNotificationDialog> ui;
    bool m_updateChosen = false;
};

#endif
