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

#include "constants.h"
#include "updatersettings.h"

#include "aboutcredits.h"
#include "aboutdialog.h"
#include "dialogfit.h"
#include "ui_aboutdialog.h"

AboutDialog::AboutDialog(QWidget* parent) :
  QDialog(parent,
          Qt::Window
          | Qt::CustomizeWindowHint
          | Qt::WindowTitleHint
          | Qt::WindowSystemMenuHint
          | Qt::WindowCloseButtonHint
          | Qt::WindowMaximizeButtonHint),
  ui(new Ui::AboutDialog)
{
  ui->setupUi(this);

  // the credits are in a scrollable text area, so nothing is cut off (issue 106)
  ui->creditBrowser->setHtml(AboutCredits::html());

  ui->versionLabel->setText(
        QString("%1 Version %2%3"
        ).arg(Constants::updateChannel()
        ).arg(Constants::buildLabel()
        // other builds have the build number in the label already
        ).arg(Constants::updateChannel() == QLatin1String("Release")
              ? QString(" (%1)").arg(Constants::buildNumber()) : QString()));
  ui->dateTimeLabel->setText(Constants::buildDateTime());
  setLastUpdateCheckLabel(UpdaterSettings::lastSuccessfulCheck());
  ui->autoUpdatesCheckBox->setChecked(UpdaterSettings::hasAutomaticUpdates());
  // a new version is always installed only after asking; this turns even the offer off (WP-03)
  ui->installUpdatesCheckBox->setChecked(UpdaterSettings::installUpdates());
  connect(ui->installUpdatesCheckBox, &QCheckBox::toggled, this, [](bool on)
  {
    UpdaterSettings::setInstallUpdates(on);
    UpdaterSettings::writeSettings();
  });
  DialogFit::install(this, ui->scrollArea, QSize(420, 520));
}

AboutDialog::~AboutDialog()
{
}

void AboutDialog::updateCheckFinished()
{
  setLastUpdateCheckLabel(UpdaterSettings::lastSuccessfulCheck());
  ui->checkUpdatesButton->setDisabled(false);
  ui->autoUpdatesCheckBox->setChecked(UpdaterSettings::hasAutomaticUpdates());
}

void AboutDialog::on_checkUpdatesButton_clicked()
{
  ui->checkUpdatesButton->setDisabled(true);
  ui->lastUpdateCheckLabel->setText(tr("Checking for updates..."));
  emit checkUpdates();
}

void AboutDialog::on_autoUpdatesCheckBox_stateChanged(int state)
{
  UpdaterSettings::setHasAutomaticUpdates(state == Qt::Checked);
}

void AboutDialog::setLastUpdateCheckLabel(const QString& lastChecked)
{
  ui->lastUpdateCheckLabel->setText(tr("Last Checked: %1").arg(lastChecked));
}
