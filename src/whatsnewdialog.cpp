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

#include "whatsnewdialog.h"
#include "dialogfit.h"
#include "ui_whatsnewdialog.h"

WhatsNewDialog::WhatsNewDialog(QString news, QWidget* parent) :
  QDialog(parent,
          Qt::Dialog
          | Qt::CustomizeWindowHint
          | Qt::WindowTitleHint
          | Qt::WindowSystemMenuHint
          | Qt::WindowCloseButtonHint),
  ui(new Ui::WhatsNewDialog)
{
  ui->setupUi(this);

  ui->plainTextEdit->setPlainText(news);
  ui->plainTextEdit->setAccessibleName(windowTitle());   // a name for a screen reader (charter P8)
  DialogFit::install(this, ui->scrollArea);
}

WhatsNewDialog::~WhatsNewDialog()
{
}
