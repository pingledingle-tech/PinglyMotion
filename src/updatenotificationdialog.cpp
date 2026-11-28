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

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QPushButton>

#include "updatersettings.h"

#include "updatenotificationdialog.h"
#include "dialogfit.h"
#include "ui_updatenotificationdialog.h"

UpdateNotificationDialog::UpdateNotificationDialog(QWidget *parent) :
  QDialog(parent,
          Qt::Window
          | Qt::CustomizeWindowHint
          | Qt::WindowTitleHint
          | Qt::WindowSystemMenuHint
          | Qt::WindowCloseButtonHint),
  ui(new Ui::UpdateNotificationDialog)
{
  ui->setupUi(this);

  ui->autoUpdatesCheckBox->setChecked(UpdaterSettings::hasAutomaticUpdates());
  // shown by setRelease()
  ui->notesTitleLabel->hide();
  ui->notesView->hide();
  ui->reasonLabel->hide();
  DialogFit::install(this, ui->scrollArea);
}

UpdateNotificationDialog::~UpdateNotificationDialog()
{
}

void UpdateNotificationDialog::setRelease(const QString& version, const QString& notes, const QString& pageUrl,
                                          bool canInstall, const QString& reason)
{
  const QString page = pageUrl.isEmpty()
                       ? QStringLiteral("https://github.com/pingledingle-tech/PinglyMotion/releases") : pageUrl;
  ui->updateNotificationLabel->setText(
    QString("<p align=\"center\"><b>%1</b></p><p align=\"center\"><a href=\"%2\">%3</a></p>")
    .arg(tr("Version %1 is available.").arg(version.toHtmlEscaped()), page.toHtmlEscaped(),
         tr("Open the download page")));
  // the release text as plain text: nothing in it is run or loaded
  const bool hasNotes = !notes.trimmed().isEmpty();
  ui->notesTitleLabel->setVisible(hasNotes);
  ui->notesView->setVisible(hasNotes);
  ui->notesView->setPlainText(notes.trimmed());

  ui->okButtonBox->clear();
  if (canInstall)
  {
    ui->reasonLabel->setText(tr("PinglyMotion downloads the new version, checks its signature, "
                                "and installs it when PinglyMotion closes."));
    QPushButton* update = ui->okButtonBox->addButton(tr("Update now"), QDialogButtonBox::AcceptRole);
    update->setObjectName("updateNowButton");
    update->setProperty("main", true);
    update->setDefault(true);
    QPushButton* later = ui->okButtonBox->addButton(tr("Later"), QDialogButtonBox::RejectRole);
    later->setObjectName("laterButton");
    connect(update, &QPushButton::clicked, this, [this]() { m_updateChosen = true; });
  }
  else
  {
    ui->reasonLabel->setText(reason);
    QPushButton* ok = ui->okButtonBox->addButton(QDialogButtonBox::Ok);
    ok->setDefault(true);
  }
  ui->reasonLabel->setVisible(!ui->reasonLabel->text().isEmpty());
}

void UpdateNotificationDialog::on_autoUpdatesCheckBox_stateChanged(int state)
{
  UpdaterSettings::setHasAutomaticUpdates(state == Qt::Checked);
}
