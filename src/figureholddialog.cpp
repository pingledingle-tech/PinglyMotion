/*
 * PinglyMotion - Edit > Hold a hand on the other figure... (WP-19 task 2,
 * see figureholddialog.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "figureholddialog.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>

#include "dialogfit.h"
#include "figures.h"
#include "lucideicons.h"
#include "menuspec.h"
#include "textsize.h"
#include "theme.h"

using Token = Theme::Token;
namespace Size = Theme::Size;

QString FigureHoldSpec::tr(const char* source)
{
  return QCoreApplication::translate(context, source);
}

QString FigureHoldSpec::blocked(bool animationOpen, int figures, bool playing)
{
  if (!animationOpen) return QCoreApplication::translate("MenuSpec", MenuSpec::openFirst);
  if (figures < 2) return tr(needTwo);
  if (playing) return QCoreApplication::translate("MenuSpec", MenuSpec::setKeyStopPlaying);
  return QString();
}

namespace
{
  QString hex(Token token) { return Theme::color(token).name(); }

  // the main and the normal button of docs/DESIGN_SYSTEM.md
  QString buttonStyle(bool main)
  {
    const QString focus = hex(Token::FocusRing);
    if (main)
      return QStringLiteral(
        "QPushButton { background: %1; color: %2; border: 1px solid %1; border-radius: %3px; padding: 0 %4px; }"
        "QPushButton:focus { border: 2px solid %5; }")
        .arg(hex(Token::Accent), hex(Token::OnAccent)).arg(Size::radiusControl).arg(Size::spacingM).arg(focus);
    return QStringLiteral(
      "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: 0 %5px; }"
      "QPushButton:focus { border: 2px solid %6; }")
      .arg(hex(Token::SurfaceRaised), hex(Token::Text), hex(Token::Border)).arg(Size::radiusControl).arg(Size::spacingM)
      .arg(focus);
  }
}

FigureHoldDialog::FigureHoldDialog(int frames, int currentFrame, QWidget* parent)
  : QDialog(parent), m_frames(std::max(frames, 2)), m_currentFrame(std::clamp(currentFrame, 0, std::max(frames, 2) - 1))
{
  using namespace FigureHoldSpec;
  setObjectName(QStringLiteral("figureHoldDialog"));
  setWindowTitle(FigureHoldSpec::tr(title));
  QVBoxLayout* layout = DialogFit::contentLayout(this);
  layout->setContentsMargins(Size::spacingXl, Size::spacingXl, Size::spacingXl, Size::spacingXl);
  layout->setSpacing(Size::spacingM);

  QHBoxLayout* titleRow = new QHBoxLayout;
  QLabel* icon = new QLabel(this);
  icon->setPixmap(LucideIcons::icon(QStringLiteral("hand"), Theme::color(Token::Text), Theme::color(Token::TextDisabled))
                    .pixmap(Size::iconGrid, Size::iconGrid));
  m_title = new QLabel(FigureHoldSpec::tr(title), this);
  m_title->setObjectName(QStringLiteral("figureHoldTitle"));
  QFont titleFont = m_title->font();
  titleFont.setWeight(QFont::DemiBold);
  titleFont.setPointSizeF(titleFont.pointSizeF() * 1.25);
  m_title->setFont(titleFont);
  titleRow->addWidget(icon);
  titleRow->addWidget(m_title, 1);
  layout->addLayout(titleRow);

  QLabel* lead = new QLabel(FigureHoldSpec::tr(line), this);
  lead->setObjectName(QStringLiteral("figureHoldLine"));
  lead->setWordWrap(true);
  layout->addWidget(lead);

  QFormLayout* form = new QFormLayout;
  form->setSpacing(Size::spacingS);
  const int height = TextSize::scaled(Size::controlDefault);

  m_hand = new QComboBox(this);
  m_hand->setObjectName(QStringLiteral("figureHoldHand"));
  m_hand->addItem(FigureHoldSpec::tr(rightHand), int(FigureHold::Hand::Right));
  m_hand->addItem(FigureHoldSpec::tr(leftHand), int(FigureHold::Hand::Left));
  m_hand->setMinimumHeight(height);
  form->addRow(FigureHoldSpec::tr(handLabel), m_hand);

  m_target = new QComboBox(this);
  m_target->setObjectName(QStringLiteral("figureHoldTarget"));
  for (const Target& target : targets) m_target->addItem(FigureHoldSpec::tr(target.label), QString::fromLatin1(target.joint));
  m_target->setMinimumHeight(height);
  form->addRow(FigureHoldSpec::tr(targetLabel), m_target);

  // where: where the hand is now (first, the usual choice for a hug) or on the joint itself
  QWidget* where = new QWidget(this);
  QVBoxLayout* whereColumn = new QVBoxLayout(where);
  whereColumn->setContentsMargins(0, 0, 0, 0);
  whereColumn->setSpacing(Size::spacingXs);
  m_whereItIs = new QRadioButton(FigureHoldSpec::tr(whereItIs), where);
  m_whereItIs->setObjectName(QStringLiteral("figureHoldWhereItIs"));
  QLabel* whereLine = new QLabel(FigureHoldSpec::tr(whereItIsLine), where);
  whereLine->setObjectName(QStringLiteral("figureHoldWhereItIsLine"));
  // one short line, not wrapped: a wrapped label in a form row was measured one line high while it
  // needed two, and the radio buttons around it were squeezed (WP-29, seen with the fonts of CI)
  whereLine->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(hex(Token::TextMuted)));
  whereLine->setIndent(Size::spacingL);
  m_onJoint = new QRadioButton(FigureHoldSpec::tr(onJoint), where);
  m_onJoint->setObjectName(QStringLiteral("figureHoldOnJoint"));
  whereColumn->addWidget(m_whereItIs);
  whereColumn->addWidget(whereLine);
  whereColumn->addWidget(m_onJoint);
  QButtonGroup* whereGroup = new QButtonGroup(this);
  whereGroup->addButton(m_whereItIs);
  whereGroup->addButton(m_onJoint);
  m_whereItIs->setChecked(true);
  form->addRow(FigureHoldSpec::tr(whereLabel), where);

  // frames, counted from 1 as the timeline counts; frame 1 is the start pose and is never held
  QWidget* range = new QWidget(this);
  QVBoxLayout* rangeColumn = new QVBoxLayout(range);
  rangeColumn->setContentsMargins(0, 0, 0, 0);
  rangeColumn->setSpacing(Size::spacingXs);
  m_all = new QRadioButton(FigureHoldSpec::tr(allFrames), range);
  m_all->setObjectName(QStringLiteral("figureHoldAllFrames"));
  QHBoxLayout* someRow = new QHBoxLayout;
  someRow->setSpacing(Size::spacingS);
  m_some = new QRadioButton(FigureHoldSpec::tr(someFrames), range);
  m_some->setObjectName(QStringLiteral("figureHoldSomeFrames"));
  m_from = new QSpinBox(range);
  m_from->setObjectName(QStringLiteral("figureHoldFrom"));
  m_from->setRange(2, m_frames);
  m_from->setValue(std::max(2, m_currentFrame + 1));
  m_from->setAccessibleName(FigureHoldSpec::tr(someFrames));
  QLabel* to = new QLabel(FigureHoldSpec::tr(toFrame), range);
  m_to = new QSpinBox(range);
  m_to->setObjectName(QStringLiteral("figureHoldTo"));
  m_to->setRange(2, m_frames);
  m_to->setValue(m_frames);
  m_to->setAccessibleName(FigureHoldSpec::tr(toFrame));
  to->setBuddy(m_to);
  someRow->addWidget(m_some);
  someRow->addWidget(m_from);
  someRow->addWidget(to);
  someRow->addWidget(m_to);
  someRow->addStretch(1);
  rangeColumn->addWidget(m_all);
  rangeColumn->addLayout(someRow);
  QButtonGroup* rangeGroup = new QButtonGroup(this);
  rangeGroup->addButton(m_all);
  rangeGroup->addButton(m_some);
  m_all->setChecked(true);
  form->addRow(FigureHoldSpec::tr(framesLabel), range);
  layout->addLayout(form);

  QHBoxLayout* actions = new QHBoxLayout;
  actions->addStretch(1);
  m_cancel = new QPushButton(FigureHoldSpec::tr(cancel), this);
  m_cancel->setObjectName(QStringLiteral("figureHoldCancel"));
  m_cancel->setMinimumHeight(height);
  m_cancel->setAutoDefault(false);
  m_cancel->setStyleSheet(buttonStyle(false));
  m_hold = new QPushButton(FigureHoldSpec::tr(hold), this);
  m_hold->setObjectName(QStringLiteral("figureHoldRun"));
  m_hold->setMinimumHeight(height);
  m_hold->setDefault(true);
  m_hold->setStyleSheet(buttonStyle(true));
  actions->addWidget(m_cancel);
  actions->addWidget(m_hold);
  DialogFit::finish(this, actions);

  setStyleSheet(QStringLiteral("QDialog#figureHoldDialog, QDialog#figureHoldDialog QWidget#dialogFitBody { background: %1; } QLabel { color: %2; }")
                  .arg(hex(Token::Surface), hex(Token::Text)));

  connect(m_all, &QRadioButton::toggled, this, &FigureHoldDialog::updateFrames);
  connect(m_from, qOverload<int>(&QSpinBox::valueChanged), this, [this](int value) { if (m_to->value() < value) m_to->setValue(value); });
  connect(m_to, qOverload<int>(&QSpinBox::valueChanged), this, [this](int value) { if (m_from->value() > value) m_from->setValue(value); });
  connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
  connect(m_hold, &QPushButton::clicked, this, &QDialog::accept);
  updateFrames();
  m_hand->setFocus();
}

void FigureHoldDialog::updateFrames()
{
  const bool some = !m_all->isChecked();
  m_from->setEnabled(some);
  m_to->setEnabled(some);
}

FigureHold::Options FigureHoldDialog::options() const
{
  FigureHold::Options o;
  o.hand = FigureHold::Hand(m_hand->currentData().toInt());
  o.target = m_target->currentData().toString();
  o.spot = m_whereItIs->isChecked() ? FigureHold::Spot::WhereItIs : FigureHold::Spot::OnJoint;
  o.spotFrame = m_currentFrame;
  if (m_all->isChecked())
  {
    o.firstFrame = 1;
    o.lastFrame = m_frames - 1;
  }
  else
  {
    o.firstFrame = m_from->value() - 1;
    o.lastFrame = m_to->value() - 1;
  }
  return o;
}
