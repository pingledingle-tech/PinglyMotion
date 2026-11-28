/*
 * PinglyMotion - deleting a prop, with a question first when a script uses it (see propdelete.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "propdelete.h"

#include <QAbstractButton>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedPointer>

#include "theme.h"

namespace
{
  using Theme::Token;
  namespace Size = Theme::Size;

  QString hex(Token token) { return Theme::color(token).name(QColor::HexRgb); }
}

QMessageBox* PropDelete::box(QWidget* parent, const QString& propName)
{
  QMessageBox* box = new QMessageBox(QMessageBox::Warning, tr(title).arg(propName), tr(title).arg(propName),
                                     QMessageBox::NoButton, parent);
  box->setObjectName(QStringLiteral("propDeleteBox"));
  box->setInformativeText(tr(scriptLine).arg(propName));
  QPushButton* no = box->addButton(tr(cancel), QMessageBox::RejectRole);
  no->setObjectName(QStringLiteral("propDeleteCancel"));
  QPushButton* yes = box->addButton(tr(confirm), QMessageBox::DestructiveRole);
  yes->setObjectName(QStringLiteral("propDeleteConfirm"));
  // a danger button: danger_fill with on_accent text and words that say what it does (P10)
  const QString focus = hex(Token::FocusRing);
  yes->setStyleSheet(QStringLiteral(
    "QPushButton { background: %1; color: %2; border: 1px solid %1; border-radius: %3px; padding: 0 %4px; min-height: %5px; }"
    "QPushButton:focus { border: 2px solid %6; }")
    .arg(hex(Token::DangerFill), hex(Token::OnAccent)).arg(Size::radiusControl).arg(Size::spacingM)
    .arg(Size::controlDefault).arg(focus));
  no->setStyleSheet(QStringLiteral(
    "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: 0 %5px; min-height: %6px; }"
    "QPushButton:focus { border: 2px solid %7; }")
    .arg(hex(Token::SurfaceRaised), hex(Token::Text), hex(Token::Border)).arg(Size::radiusControl).arg(Size::spacingM)
    .arg(Size::controlDefault).arg(focus));
  // nothing is deleted by Enter or Esc alone
  box->setDefaultButton(no);
  box->setEscapeButton(no);
  return box;
}

bool PropDelete::confirmed(const QMessageBox* box)
{
  const QAbstractButton* clicked = box ? box->clickedButton() : nullptr;
  return clicked && clicked->objectName() == QLatin1String("propDeleteConfirm");
}

bool PropDelete::mayDelete(QWidget* parent, const QString& propName, bool usedByScript, const Shower& show, bool* asked)
{
  if (asked) *asked = usedByScript;
  if (!usedByScript) return true;
  QScopedPointer<QMessageBox> question(box(parent, propName));
  if (show) show(question.data());
  else question->exec();
  return confirmed(question.data());
}
