/*
 * PinglyMotion - the Hands tab of the Joints panel: the panel itself (see handstab.h)
 *
 * handstab.cpp has the preset tiles and the joint grid.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "handstab.h"
#include <QEvent>
#include <QFrame>
#include <QFocusEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include "lucideicons.h"
#include "theme.h"
#include "textroom.h"
#include "handstabui.h"

// ---------------------------------------------------------------------------
// HandsPanel

HandsPanel::HandsPanel(const QVector<HandPose::Preset>& presets, QWidget* parent) : QWidget(parent), m_presets(presets)
{
  setObjectName(QStringLiteral("handsPanel"));
  m_closed = HandPose::presetIndex(m_presets, QLatin1String(HandPose::closedPreset));

  QVBoxLayout* column = new QVBoxLayout(this);
  column->setContentsMargins(0, Theme::Size::spacingS, 0, Theme::Size::spacingS);
  column->setSpacing(Theme::Size::spacingL);

  // which hand, and whether the other copies it
  QWidget* head = new QWidget(this);
  QVBoxLayout* headColumn = new QVBoxLayout(head);
  headColumn->setContentsMargins(0, 0, 0, 0);
  headColumn->setSpacing(Theme::Size::spacingXs);
  QHBoxLayout* nameRow = new QHBoxLayout;
  nameRow->setSpacing(Theme::Size::spacingS);
  m_handIcon = new QLabel(head);
  m_handName = new QLabel(head);
  m_handName->setObjectName(QStringLiteral("handName"));
  m_handName->setFont(weightOnly());
  m_handCaption = new WrapLabel(QString(), head);
  m_handCaption->setObjectName(QStringLiteral("handCaption"));
  nameRow->addWidget(m_handIcon);
  nameRow->addWidget(m_handName);
  nameRow->addWidget(m_handCaption, 1);
  headColumn->addLayout(nameRow);
  // the hand's state as a chip
  m_chip = new QLabel(head);
  m_chip->setObjectName(QStringLiteral("handStateChip"));
  QHBoxLayout* chipRow = new QHBoxLayout;
  chipRow->setContentsMargins(0, 0, 0, 0);
  chipRow->addWidget(m_chip);
  chipRow->addStretch(1);
  headColumn->addLayout(chipRow);
  column->addWidget(head);

  // the hint line and the no-animation line, each with the info icon
  auto explainRow = [this](QLabel*& icon, QLabel*& label, const char* text, const QString& name) {
    QWidget* row = new QWidget(this);
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(Theme::Size::spacingS);
    icon = new QLabel(row);
    icon->setAlignment(Qt::AlignTop);
    label = new WrapLabel(tr2(text), row);
    label->setObjectName(name);
    layout->addWidget(icon, 0, Qt::AlignTop);
    layout->addWidget(label, 1);
    return row;
  };
  m_hintRow = explainRow(m_hintIcon, m_hint, HandsSpec::hint, QStringLiteral("handsHint"));
  column->addWidget(m_hintRow);
  m_openRow = explainRow(m_openIcon, m_openLine, HandsSpec::openFirst, QStringLiteral("handsOpenFirst"));
  column->addWidget(m_openRow);

  // the ready-made finger poses
  QWidget* presetSection = new QWidget(this);
  QVBoxLayout* presetColumn = new QVBoxLayout(presetSection);
  presetColumn->setContentsMargins(0, 0, 0, 0);
  presetColumn->setSpacing(Theme::Size::spacingS);
  QHBoxLayout* presetHead = new QHBoxLayout;
  m_presetsHeading = sectionHeading(tr2(HandsSpec::presetsHeading), presetSection, QStringLiteral("presetsHeading"));
  m_headingBars << headingBar(presetSection);
  m_presetsCount = new QLabel(QString::number(m_presets.count()), presetSection);
  m_presetsCount->setObjectName(QStringLiteral("presetsCount"));
  presetHead->setSpacing(Theme::Size::spacingS);
  presetHead->addWidget(m_headingBars.last());
  presetHead->addWidget(m_presetsHeading, 1);
  presetHead->addWidget(m_presetsCount);
  presetColumn->addLayout(presetHead);
  m_tiles = new HandPresetTiles(presetSection);
  m_tiles->setPresets(m_presets);
  m_tiles->setAccessibleName(tr2(HandsSpec::presetsHeading));
  m_tiles->setProperty("reasonName", tr2(HandsSpec::presetsHeading));
  presetColumn->addWidget(m_tiles);
  column->addWidget(presetSection);
  connect(m_tiles, &HandPresetTiles::picked, this, &HandsPanel::pickPreset);

  // Bend each finger
  QWidget* bendSection = new QWidget(this);
  QVBoxLayout* bendColumn = new QVBoxLayout(bendSection);
  bendColumn->setContentsMargins(0, 0, 0, 0);
  bendColumn->setSpacing(Theme::Size::spacingS);
  m_bendHeading = sectionHeading(tr2(HandsSpec::bendHeading), bendSection, QStringLiteral("bendHeading"));
  {
    QHBoxLayout* head = new QHBoxLayout;
    head->setSpacing(Theme::Size::spacingS);
    m_headingBars << headingBar(bendSection);
    head->addWidget(m_headingBars.last());
    head->addWidget(m_bendHeading, 1);
    bendColumn->addLayout(head);
  }
  QGridLayout* fingers = new QGridLayout;
  fingers->setHorizontalSpacing(Theme::Size::spacingS);
  fingers->setVerticalSpacing(Theme::Size::spacingXs);
  for (int f = 0; f < HandPose::fingerCount; ++f)
  {
    m_names[f] = new QLabel(tr2(HandsSpec::fingerNames[f]), bendSection);
    m_names[f]->setObjectName(QStringLiteral("fingerName%1").arg(f));
    m_names[f]->setFont(weightOnly());
    m_sliders[f] = new QSlider(Qt::Horizontal, bendSection);
    m_sliders[f]->setObjectName(QStringLiteral("fingerSlider%1").arg(f));
    m_sliders[f]->setRange(0, 100);
    m_sliders[f]->setSingleStep(1);
    m_sliders[f]->setPageStep(10);
    m_sliders[f]->setFocusPolicy(Qt::StrongFocus);
    TextRoom::minimumHeight(m_sliders[f],Theme::Size::controlCompact);
    m_sliders[f]->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const QString name = tr2(HandsSpec::sliderName).arg(tr2(HandsSpec::fingerNames[f]));
    m_sliders[f]->setAccessibleName(name);
    m_sliders[f]->setProperty("reasonName", name);
    m_names[f]->setBuddy(m_sliders[f]);
    m_values[f] = new QLabel(bendSection);
    m_values[f]->setObjectName(QStringLiteral("fingerValue%1").arg(f));
    m_values[f]->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_values[f]->setMinimumWidth(m_values[f]->fontMetrics().horizontalAdvance(QStringLiteral("100%")) + 2);
    fingers->addWidget(m_names[f], f, 0);
    fingers->addWidget(m_sliders[f], f, 1);
    fingers->addWidget(m_values[f], f, 2);
    const int finger = f;
    connect(m_sliders[f], &QSlider::valueChanged, this, [this, finger](int value) {
      if (!m_refreshing) bendFinger(finger, value);
    });
  }
  QHBoxLayout* scale = new QHBoxLayout;
  scale->setContentsMargins(0, 0, 0, 0);
  m_scaleOpen = new QLabel(tr2(HandsSpec::open), bendSection);
  m_scaleOpen->setObjectName(QStringLiteral("scaleOpen"));
  m_scaleClosed = new QLabel(tr2(HandsSpec::closed), bendSection);
  m_scaleClosed->setObjectName(QStringLiteral("scaleClosed"));
  scale->addWidget(m_scaleOpen);
  scale->addStretch(1);
  scale->addWidget(m_scaleClosed);
  fingers->addLayout(scale, HandPose::fingerCount, 1);
  fingers->setColumnStretch(1, 1);
  bendColumn->addLayout(fingers);
  column->addWidget(bendSection);

  // Spread the fingers: one slider in degrees, from Together to Wide
  QWidget* spreadSection = new QWidget(this);
  QVBoxLayout* spreadColumn = new QVBoxLayout(spreadSection);
  spreadColumn->setContentsMargins(0, 0, 0, 0);
  spreadColumn->setSpacing(Theme::Size::spacingS);
  m_spreadHeading = sectionHeading(tr2(HandsSpec::spreadHeading), spreadSection, QStringLiteral("spreadHeading"));
  {
    QHBoxLayout* head = new QHBoxLayout;
    head->setSpacing(Theme::Size::spacingS);
    m_headingBars << headingBar(spreadSection);
    head->addWidget(m_headingBars.last());
    head->addWidget(m_spreadHeading, 1);
    spreadColumn->addLayout(head);
  }
  QGridLayout* spreadGrid = new QGridLayout;
  spreadGrid->setHorizontalSpacing(Theme::Size::spacingS);
  spreadGrid->setVerticalSpacing(Theme::Size::spacingXs);
  m_spreadName = new QLabel(tr2(HandsSpec::spreadLabel), spreadSection);
  m_spreadName->setObjectName(QStringLiteral("spreadName"));
  m_spreadName->setFont(weightOnly());
  m_spread = new QSlider(Qt::Horizontal, spreadSection);
  m_spread->setObjectName(QStringLiteral("spreadSlider"));
  m_spread->setRange(HandPose::spreadMin, HandPose::spreadMax);
  m_spread->setSingleStep(1);
  m_spread->setPageStep(5);
  m_spread->setFocusPolicy(Qt::StrongFocus);
  TextRoom::minimumHeight(m_spread, Theme::Size::controlCompact);
  m_spread->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_spread->setAccessibleName(tr2(HandsSpec::spreadName));
  m_spread->setProperty("reasonName", tr2(HandsSpec::spreadName));
  m_spreadName->setBuddy(m_spread);
  m_spreadValue = new QLabel(spreadSection);
  m_spreadValue->setObjectName(QStringLiteral("spreadValue"));
  m_spreadValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_spreadValue->setMinimumWidth(m_spreadValue->fontMetrics().horizontalAdvance(QStringLiteral("-15\u00b0")) + 2);
  spreadGrid->addWidget(m_spreadName, 0, 0);
  spreadGrid->addWidget(m_spread, 0, 1);
  spreadGrid->addWidget(m_spreadValue, 0, 2);
  connect(m_spread, &QSlider::valueChanged, this, [this](int value) {
    if (!m_refreshing) spreadFingers(value);
  });
  QHBoxLayout* spreadScale = new QHBoxLayout;
  spreadScale->setContentsMargins(0, 0, 0, 0);
  m_scaleTogether = new QLabel(tr2(HandsSpec::together), spreadSection);
  m_scaleTogether->setObjectName(QStringLiteral("scaleTogether"));
  m_scaleWide = new QLabel(tr2(HandsSpec::spreadWide), spreadSection);
  m_scaleWide->setObjectName(QStringLiteral("scaleWide"));
  spreadScale->addWidget(m_scaleTogether);
  spreadScale->addStretch(1);
  spreadScale->addWidget(m_scaleWide);
  spreadGrid->addLayout(spreadScale, 1, 1);
  spreadGrid->setColumnStretch(1, 1);
  spreadColumn->addLayout(spreadGrid);
  column->addWidget(spreadSection);

  // Reset hand
  QHBoxLayout* resetRow = new QHBoxLayout;
  resetRow->setContentsMargins(0, 0, 0, 0);
  m_reset = new QPushButton(this);
  m_reset->setObjectName(QStringLiteral("resetHandButton"));
  m_reset->setAutoDefault(false);
  TextRoom::minimumHeight(m_reset,Theme::Size::controlCompact);
  resetRow->addWidget(m_reset);
  resetRow->addStretch(1);
  column->addLayout(resetRow);
  // Copy to the other hand, on its own row under Reset hand (side by side they
  // would make the panel wider than the narrow Joints panel)
  QHBoxLayout* copyRow = new QHBoxLayout;
  copyRow->setContentsMargins(0, 0, 0, 0);
  m_copy = new QPushButton(this);
  m_copy->setObjectName(QStringLiteral("copyHandButton"));
  m_copy->setAutoDefault(false);
  TextRoom::minimumHeight(m_copy, Theme::Size::controlCompact);
  copyRow->addWidget(m_copy);
  copyRow->addStretch(1);
  column->addLayout(copyRow);
  // Make the fingers move, on its own row: the whole animation, both hands (src/handmotion.h)
  QHBoxLayout* livingRow = new QHBoxLayout;
  livingRow->setContentsMargins(0, 0, 0, 0);
  m_living = new QPushButton(this);
  m_living->setObjectName(QStringLiteral("livingHandsButton"));
  m_living->setAutoDefault(false);
  TextRoom::minimumHeight(m_living, Theme::Size::controlCompact);
  livingRow->addWidget(m_living);
  livingRow->addStretch(1);
  column->addLayout(livingRow);
  connect(m_reset, &QPushButton::clicked, this, &HandsPanel::resetHand);
  connect(m_copy, &QPushButton::clicked, this, &HandsPanel::copyHand);
  connect(m_living, &QPushButton::clicked, this, [this]() { if (m_state.open && m_state.wholeBlocked.isEmpty()) emit livingHandsRequested(); });

  // the joint grid (Expert mode), under the sliders so switching modes moves nothing (charter P12)
  m_gridSection = new QWidget(this);
  m_gridSection->setObjectName(QStringLiteral("handGridSection"));
  QVBoxLayout* gridColumn = new QVBoxLayout(m_gridSection);
  gridColumn->setContentsMargins(0, 0, 0, 0);
  gridColumn->setSpacing(Theme::Size::spacingS);
  m_gridHeading = sectionHeading(tr2(HandsSpec::gridHeading), m_gridSection, QStringLiteral("gridHeading"));
  {
    QHBoxLayout* head = new QHBoxLayout;
    head->setSpacing(Theme::Size::spacingS);
    m_headingBars << headingBar(m_gridSection);
    head->addWidget(m_headingBars.last());
    head->addWidget(m_gridHeading, 1);
    gridColumn->addLayout(head);
  }
  m_grid = new HandJointGrid(m_gridSection);
  m_grid->setAccessibleName(tr2(HandsSpec::gridName));
  m_grid->setProperty("reasonName", tr2(HandsSpec::gridName));
  gridColumn->addWidget(m_grid);
  m_gridHint = new WrapLabel(tr2(HandsSpec::gridHint), m_gridSection);
  m_gridHint->setObjectName(QStringLiteral("gridHint"));
  gridColumn->addWidget(m_gridHint);
  column->addWidget(m_gridSection);
  connect(m_grid, &HandJointGrid::cellChanged, this, &HandsPanel::setCell);
  connect(m_grid, &HandJointGrid::rowPicked, this, [this](int row) {
    emit jointPicked(HandPose::jointName(shownSide(), row));
  });
  connect(m_grid, &HandJointGrid::invalidNumber, this, [this]() { emit statusMessage(tr2(HandsSpec::notANumber)); });

  m_expertLine = new WrapLabel(tr2(HandsSpec::expertLine), this);
  m_expertLine->setObjectName(QStringLiteral("handsExpertLine"));
  column->addWidget(m_expertLine);
  column->addStretch(1);

  // the Tab order of the mockup: the poses, the five sliders, Spread, Reset hand, Copy, Make the fingers move, the grid
  setTabOrder(m_tiles, m_sliders[0]);
  for (int f = 1; f < HandPose::fingerCount; ++f) setTabOrder(m_sliders[f - 1], m_sliders[f]);
  setTabOrder(m_sliders[HandPose::fingerCount - 1], m_spread);
  setTabOrder(m_spread, m_reset);
  setTabOrder(m_reset, m_copy);
  setTabOrder(m_copy, m_living);
  setTabOrder(m_living, m_grid);

  applyFonts();
  applyLook();
  refresh();
}

// the caption labels are one point smaller than the panel's text; set again when
// the program's text size changes (a font set on a label does not follow by itself)
void HandsPanel::applyFonts()
{
  const QFont small = caption(font());
  for (QLabel* label : {m_chip, m_presetsCount, m_scaleOpen, m_scaleClosed, m_scaleTogether, m_scaleWide, m_gridHint, m_expertLine})
    label->setFont(small);
}

void HandsPanel::changeEvent(QEvent* event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::FontChange) applyFonts();
}

QSize HandsPanel::sizeHint() const
{
  QSize hint = QWidget::sizeHint();
  if (layout() && layout()->hasHeightForWidth())
    hint.setHeight(std::max(hint.height(), layout()->totalHeightForWidth(hint.width())));
  return hint;
}

HandPose::Side HandsPanel::shownSide() const
{
  if (m_state.sideMode == QLatin1Char('L')) return HandPose::Side::Left;
  if (m_state.sideMode == QLatin1Char('R')) return HandPose::Side::Right;
  HandPose::Side side = HandPose::Side::Right;
  if (HandPose::indexOf(m_state.pickedJoint, &side) >= 0) return side;
  return HandPose::Side::Right;
}

void HandsPanel::setState(const State& state)
{
  m_state = state;
  if (!m_state.open && m_state.blocked.isEmpty()) m_state.blocked = tr2(HandsSpec::openWhy);
  refresh();
}

void HandsPanel::forgetPicks()
{
  m_lastPick[0].clear();
  m_lastPick[1].clear();
  refresh();
}

QString HandsPanel::blockedReason() const
{
  return m_state.blocked;
}

void HandsPanel::setReason(QWidget* widget, bool enabled, const QString& tip, const QString& why)
{
  widget->setEnabled(enabled);
  // a greyed control says why in its tip and in the status line (charter P6, src/reasonline.h)
  widget->setToolTip(enabled ? tip : why);
  widget->setStatusTip(enabled ? QString() : why);
}

void HandsPanel::refresh()
{
  if (m_refreshing) return;
  m_refreshing = true;
  const HandPose::Side side = shownSide();
  const bool left = side == HandPose::Side::Left;
  const bool mirror = m_state.sideMode.isNull();
  const HandPose::Hand& hand = left ? m_state.left : m_state.right;
  const HandPose::Hand& otherHand = left ? m_state.right : m_state.left;
  const QString why = blockedReason();
  const bool open = m_state.open;

  m_handName->setText(tr2(left ? HandsSpec::leftHand : HandsSpec::rightHand));
  m_handCaption->setText(tr2(mirror ? HandsSpec::copies : HandsSpec::onlyThis));

  // the state chip
  const QString match = open ? HandPose::match(hand, m_presets, side) : QString();
  const bool changed = open && HandPose::changed(hand);
  QString chip;
  if (open)
  {
    const QString& last = m_lastPick[left ? 0 : 1];
    if (!match.isEmpty()) chip = tr2(HandsSpec::poseIs).arg(match);
    else if (!changed) chip = tr2(HandsSpec::poseOpen);
    else if (!last.isEmpty()) chip = tr2(HandsSpec::poseChangedFrom).arg(last);
    else chip = tr2(HandsSpec::poseOwn);
  }
  m_chip->setText(chip);
  m_chip->setVisible(open);
  if (m_chip->property("ok").toBool() != !match.isEmpty())
  {
    m_chip->setProperty("ok", !match.isEmpty());
    styleChip();
  }

  m_hintRow->setVisible(m_state.hints && open);
  m_openRow->setVisible(!open);

  // the tiles
  const int matchIndex = HandPose::presetIndex(m_presets, match);
  m_tiles->setChecked(matchIndex);
  if (matchIndex >= 0 && !m_tiles->hasFocus()) m_tiles->setCurrent(matchIndex);
  const char* tip = mirror ? HandsSpec::presetTipBoth : (left ? HandsSpec::presetTipLeft : HandsSpec::presetTipRight);
  setReason(m_tiles, why.isEmpty(), QStringLiteral("%1 (%2)\n%3").arg(tr2(tip), tr2(HandsSpec::presetKey), tr2(HandsSpec::presetsKeys)), why);

  // the sliders
  for (int f = 0; f < HandPose::fingerCount; ++f)
  {
    const int value = (open && m_closed >= 0) ? HandPose::bend(hand, m_presets[m_closed].hand(side), f) : 0;
    {
      QSignalBlocker block(m_sliders[f]);
      m_sliders[f]->setValue(value);
    }
    m_sliders[f]->setAccessibleDescription(tr2(HandsSpec::percentClosed).arg(value));
    m_values[f]->setText(open ? QStringLiteral("%1%").arg(value) : QStringLiteral("–"));
    setReason(m_sliders[f], why.isEmpty() && m_closed >= 0,
              QStringLiteral("%1 (%2)").arg(m_sliders[f]->accessibleName(), tr2(HandsSpec::sliderKeys)), why);
  }

  // Reset hand
  m_reset->setText(tr2(mirror ? HandsSpec::resetBoth : HandsSpec::resetHand));
  const QString resetName = tr2(mirror ? HandsSpec::resetBoth : (left ? HandsSpec::resetLeftName : HandsSpec::resetRightName));
  m_reset->setAccessibleName(resetName);
  m_reset->setProperty("reasonName", resetName);
  const bool anything = changed || (mirror && open && HandPose::changed(otherHand));
  const QString resetWhy = !why.isEmpty() ? why : (anything ? QString() : tr2(HandsSpec::resetWhy));
  setReason(m_reset, resetWhy.isEmpty(), tr2(HandsSpec::resetTip), resetWhy);

  // Spread the fingers
  const HandPose::SpreadAxes& axes = left ? m_state.leftSpread : m_state.rightSpread;
  const bool canSpread = HandPose::knows(axes);
  const int spread = (open && canSpread) ? std::clamp(int(std::lround(HandPose::spread(hand, axes))), HandPose::spreadMin, HandPose::spreadMax) : 0;
  {
    QSignalBlocker block(m_spread);
    m_spread->setValue(spread);
  }
  m_spread->setAccessibleDescription(tr2(HandsSpec::spreadDegrees).arg(spread));
  m_spreadValue->setText((open && canSpread) ? QStringLiteral("%1\u00b0").arg(spread) : QStringLiteral("–"));
  const QString spreadWhy = !why.isEmpty() ? why : (canSpread ? QString() : tr2(HandsSpec::spreadNoAxes));
  setReason(m_spread, spreadWhy.isEmpty(), QStringLiteral("%1 (%2)").arg(tr2(HandsSpec::spreadName), tr2(HandsSpec::sliderKeys)), spreadWhy);

  // Copy to the other hand
  const QString copyText = tr2(left ? HandsSpec::copyToRight : HandsSpec::copyToLeft);
  m_copy->setText(copyText);
  m_copy->setAccessibleName(copyText);
  m_copy->setProperty("reasonName", copyText);
  const bool differs = open && !HandPose::same(otherHand, HandPose::copiedTo(hand));
  const QString copyWhy = !why.isEmpty() ? why : (differs ? QString() : tr2(HandsSpec::copyWhy));
  setReason(m_copy, copyWhy.isEmpty(), tr2(HandsSpec::copyTip), copyWhy);

  // Make the fingers move: always both hands, the whole animation
  const QString livingText = tr2(HandsSpec::livingHands);
  m_living->setText(livingText);
  m_living->setAccessibleName(livingText);
  m_living->setProperty("reasonName", livingText);
  // frame 1 being locked does not matter here: frame 1 keeps its pose
  const QString livingWhy = !open ? tr2(HandsSpec::openWhy) : m_state.wholeBlocked;
  setReason(m_living, livingWhy.isEmpty(), tr2(HandsSpec::livingTip), livingWhy);

  // the grid (Expert mode)
  m_gridSection->setVisible(m_state.expert);
  m_gridHint->setVisible(m_state.expert && m_state.hints);
  m_expertLine->setVisible(!m_state.expert && m_state.hints);
  m_grid->setHand(hand, open);
  HandPose::Side pickedSide;
  const int pickedRow = HandPose::indexOf(m_state.pickedJoint, &pickedSide);
  m_grid->setSelectedRow(pickedRow >= 0 && pickedSide == side ? pickedRow : -1);
  setReason(m_grid, why.isEmpty(), tr2(HandsSpec::gridKeys), why);
  m_refreshing = false;
}

void HandsPanel::pickPreset(int index)
{
  if (index < 0 || index >= m_presets.count() || !blockedReason().isEmpty()) return;
  const bool mirror = m_state.sideMode.isNull();
  const HandPose::Side side = shownSide();
  const bool left = mirror || side == HandPose::Side::Left;
  const bool right = mirror || side == HandPose::Side::Right;
  const HandPose::Preset& preset = m_presets[index];
  if (left) m_lastPick[0] = preset.name;
  if (right) m_lastPick[1] = preset.name;
  const char* text = mirror ? HandsSpec::pickedBoth : (side == HandPose::Side::Left ? HandsSpec::pickedLeft : HandsSpec::pickedRight);
  emit changeRequested(HandPose::presetWrites(preset, left, right), tr2(text).arg(preset.name));
}

void HandsPanel::bendFinger(int finger, int percent)
{
  if (m_closed < 0 || !blockedReason().isEmpty()) return;
  const HandPose::Side side = shownSide();
  const HandPose::Hand& hand = side == HandPose::Side::Left ? m_state.left : m_state.right;
  const HandPose::Hand bentHand = HandPose::withBend(hand, m_presets[m_closed].hand(side), finger, percent);
  QList<int> rows;
  for (int part = 0; part < HandPose::partCount; ++part) rows << finger * HandPose::partCount + part;
  m_values[finger]->setText(QStringLiteral("%1%").arg(percent));
  emit changeRequested(HandPose::handWrites(side, bentHand, rows, m_state.sideMode.isNull()),
                       tr2(HandsSpec::bent).arg(tr2(HandsSpec::fingerNames[finger])).arg(percent));
}

void HandsPanel::setCell(int row, int axis, double value)
{
  if (row < 0 || row >= HandPose::jointCount || axis < 0 || axis > 2 || !blockedReason().isEmpty()) return;
  const HandPose::Side side = shownSide();
  HandPose::Hand hand = side == HandPose::Side::Left ? m_state.left : m_state.right;
  value = std::clamp(value, -180.0, 180.0);
  hand[row][axis] = static_cast<float>(value);
  emit changeRequested(HandPose::handWrites(side, hand, {row}, m_state.sideMode.isNull()),
                       tr2(HandsSpec::cellSet).arg(HandsSpec::jointLabel(row), QLatin1String(axisLetter(axis))).arg(wholeDegrees(value)));
}

void HandsPanel::resetHand()
{
  if (!blockedReason().isEmpty()) return;
  const bool mirror = m_state.sideMode.isNull();
  const HandPose::Side side = shownSide();
  const bool left = mirror || side == HandPose::Side::Left;
  const bool right = mirror || side == HandPose::Side::Right;
  if (left) m_lastPick[0].clear();
  if (right) m_lastPick[1].clear();
  const char* text = mirror ? HandsSpec::resetDoneBoth : (side == HandPose::Side::Left ? HandsSpec::resetDoneLeft : HandsSpec::resetDoneRight);
  emit changeRequested(HandPose::resetWrites(left, right), tr2(text));
}

void HandsPanel::spreadFingers(int degrees)
{
  if (!blockedReason().isEmpty()) return;
  const HandPose::Side side = shownSide();
  const bool left = side == HandPose::Side::Left;
  const HandPose::SpreadAxes& axes = left ? m_state.leftSpread : m_state.rightSpread;
  if (!HandPose::knows(axes)) return;
  degrees = std::clamp(degrees, HandPose::spreadMin, HandPose::spreadMax);
  const HandPose::Hand& hand = left ? m_state.left : m_state.right;
  m_spreadValue->setText(QStringLiteral("%1\u00b0").arg(degrees));
  emit changeRequested(HandPose::handWrites(side, HandPose::withSpread(hand, axes, degrees), HandPose::spreadRows(), m_state.sideMode.isNull()),
                       tr2(HandsSpec::spreadSet).arg(degrees));
}

void HandsPanel::copyHand()
{
  if (!blockedReason().isEmpty()) return;
  const HandPose::Side side = shownSide();
  const bool left = side == HandPose::Side::Left;
  const HandPose::Hand& hand = left ? m_state.left : m_state.right;
  QList<int> rows;
  for (int row = 0; row < HandPose::jointCount; ++row) rows << row;
  // the other hand now has the same pose: it is named after the same pick
  m_lastPick[left ? 1 : 0] = m_lastPick[left ? 0 : 1];
  emit changeRequested(HandPose::handWrites(HandPose::other(side), HandPose::copiedTo(hand), rows, false),
                       tr2(left ? HandsSpec::copiedToRight : HandsSpec::copiedToLeft));
}

void HandsPanel::styleChip()
{
  using Theme::Token;
  // the state chip: round, the success colour when the hand matches a preset (the mockup's .chip.ok)
  const QColor chipColour = Theme::color(m_chip->property("ok").toBool() ? Token::Success : Token::Border);
  m_chip->setStyleSheet(QStringLiteral("QLabel { border: %1px solid %2; border-radius: 10px; padding: 0px %3px; min-height: 18px; color: %4; background: %5; }")
                          .arg(Theme::Size::borderWidth)
                          .arg(chipColour.name())
                          .arg(Theme::Size::spacingS)
                          .arg(Theme::color(Token::Text).name(), Theme::mix(Theme::color(Token::Surface), chipColour, 0.14).name()));
}

void HandsPanel::applyLook()
{
  using Theme::Token;
  const QColor muted = Theme::color(Token::TextMuted);
  const QColor disabled = Theme::color(Token::TextDisabled);
  const QColor accentText = Theme::color(Token::AccentText);
  const int icon = Theme::Size::iconSmall;

  m_handIcon->setPixmap(LucideIcons::icon(QStringLiteral("hand"), Theme::color(Token::AreaHands), disabled).pixmap(20, 20));
  for (QLabel* info : {m_hintIcon, m_openIcon})
    info->setPixmap(LucideIcons::icon(QStringLiteral("info"), accentText, disabled).pixmap(icon, icon));
  for (QLabel* label : {m_handCaption, m_hint, m_openLine, m_presetsCount, m_scaleOpen, m_scaleClosed, m_scaleTogether, m_scaleWide, m_gridHint, m_expertLine})
    label->setStyleSheet(QStringLiteral("color: %1;").arg(muted.name()));
  // the section headings' bar in accent_text (the mockup's .sech)
  for (QFrame* bar : m_headingBars)
  {
    QPalette palette = bar->palette();
    palette.setColor(QPalette::Window, accentText);
    bar->setPalette(palette);
  }
  styleChip();
  m_reset->setIcon(LucideIcons::icon(QStringLiteral("rotate-ccw"), Theme::color(Token::Text), disabled));
  m_copy->setIcon(LucideIcons::icon(QStringLiteral("flip-horizontal-2"), Theme::color(Token::Text), disabled));
  m_living->setIcon(LucideIcons::icon(QStringLiteral("sparkles"), Theme::color(Token::Text), disabled));

  // the finger sliders in the accent colour, the focus ring on the handle (as the Selected joint panel)
  const QColor border = Theme::color(Token::Border);
  const QString groove = QString::number(Theme::Size::spacingXs);
  const QString slider =
    QStringLiteral("QSlider::groove:horizontal { height: %1px; background: %2; border-radius: %3px; }")
      .arg(groove, border.name(), QString::number(Theme::Size::spacingXs / 2)) +
    QStringLiteral("QSlider::sub-page:horizontal { background: %1; border-radius: %2px; }")
      .arg(Theme::color(Token::Accent).name(), QString::number(Theme::Size::spacingXs / 2)) +
    QStringLiteral("QSlider::handle:horizontal { background: %1; border: %2px solid %3; width: %4px; margin: -%5px 0px; border-radius: %6px; }")
      .arg(Theme::color(Token::SurfaceRaised).name(), QString::number(Theme::Size::focusRingWidth), Theme::color(Token::Accent).name(),
           QString::number(icon), QString::number((icon - Theme::Size::spacingXs) / 2), QString::number(icon / 2)) +
    QStringLiteral("QSlider::handle:horizontal:focus { border-color: %1; }").arg(Theme::color(Token::FocusRing).name()) +
    QStringLiteral("QSlider::sub-page:horizontal:disabled { background: %1; } QSlider::handle:horizontal:disabled { border-color: %1; }")
      .arg(disabled.name());
  for (QSlider* s : m_sliders) s->setStyleSheet(slider);
  m_spread->setStyleSheet(slider);
  m_tiles->update();
  m_grid->update();
}
