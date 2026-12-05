/*
 * PinglyMotion - Edit > Beat grid... (WP-23, src/beatgriddialog.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "beatgriddialog.h"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "dialogfit.h"
#include "lucideicons.h"
#include "textsize.h"
#include "theme.h"

using Token = Theme::Token;
namespace Size = Theme::Size;

QString BeatGridSpec::tr(const char* source)
{
  return QCoreApplication::translate(context, source);
}

QString BeatGridSpec::sizeLine(const BeatGrid::Grid& grid, int fps)
{
  const double step = BeatGrid::framesPerBeat(grid.bpm, fps);
  if (step <= 0.0) return QString();
  auto number = [](double v) { return QLocale().toString(v, 'f', v == std::floor(v) ? 0 : 1); };
  return tr(QT_TRANSLATE_NOOP("BeatGridSpec", "One beat is %1 frames at %2 frames a second. A bar is %3 frames."))
    .arg(number(std::round(step * 10.0) / 10.0)).arg(fps)
    .arg(number(std::round(step * std::max(1, grid.beatsPerBar) * 10.0) / 10.0));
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
      "QPushButton:focus { border: 2px solid %6; }"
      "QPushButton:disabled { color: %7; }")
      .arg(hex(Token::SurfaceRaised), hex(Token::Text), hex(Token::Border)).arg(Size::radiusControl).arg(Size::spacingM)
      .arg(focus, hex(Token::TextDisabled));
  }

  QLabel* mutedLine(const QString& text, QWidget* parent, const QString& name)
  {
    QLabel* label = new QLabel(text, parent);
    label->setObjectName(name);
    label->setWordWrap(true);
    label->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(hex(Token::TextMuted)));
    return label;
  }
}

BeatGridDialog::BeatGridDialog(const BeatGrid::Grid& grid, int fps, int frames, QWidget* parent)
  : QDialog(parent), m_fps(fps)
{
  m_clock.start();
  setObjectName(QStringLiteral("beatGridDialog"));
  setWindowTitle(BeatGridSpec::tr(BeatGridSpec::title));
  QVBoxLayout* layout = DialogFit::contentLayout(this);
  layout->setContentsMargins(Size::spacingXl, Size::spacingXl, Size::spacingXl, Size::spacingXl);
  layout->setSpacing(Size::spacingM);

  QHBoxLayout* titleRow = new QHBoxLayout;
  QLabel* icon = new QLabel(this);
  icon->setPixmap(LucideIcons::icon(QStringLiteral("gauge"), Theme::color(Token::Text), Theme::color(Token::TextDisabled))
                    .pixmap(Size::iconGrid, Size::iconGrid));
  QLabel* heading = new QLabel(BeatGridSpec::tr(BeatGridSpec::title), this);
  heading->setObjectName(QStringLiteral("beatGridTitle"));
  QFont titleFont = heading->font();
  titleFont.setWeight(QFont::DemiBold);
  titleFont.setPointSizeF(titleFont.pointSizeF() * 1.25);
  heading->setFont(titleFont);
  titleRow->addWidget(icon);
  titleRow->addWidget(heading, 1);
  layout->addLayout(titleRow);

  QLabel* lead = new QLabel(BeatGridSpec::tr(BeatGridSpec::line), this);
  lead->setObjectName(QStringLiteral("beatGridLine"));
  lead->setWordWrap(true);
  layout->addWidget(lead);

  const int height = TextSize::scaled(Size::controlDefault);
  m_show = new QCheckBox(BeatGridSpec::tr(BeatGridSpec::show), this);
  m_show->setObjectName(QStringLiteral("beatGridShow"));
  m_show->setToolTip(tr("Show a line on the timeline for each beat of the music."));
  m_show->setChecked(grid.on());
  layout->addWidget(m_show);

  QFormLayout* form = new QFormLayout;
  form->setSpacing(Size::spacingS);

  // the tempo and the tap button on one row, the tap hint under them
  QWidget* tempo = new QWidget(this);
  QVBoxLayout* tempoColumn = new QVBoxLayout(tempo);
  tempoColumn->setContentsMargins(0, 0, 0, 0);
  tempoColumn->setSpacing(Size::spacingXs);
  QHBoxLayout* tempoRow = new QHBoxLayout;
  tempoRow->setSpacing(Size::spacingS);
  m_bpm = new QDoubleSpinBox(tempo);
  m_bpm->setObjectName(QStringLiteral("beatGridBpm"));
  m_bpm->setToolTip(tr("How fast the music is, in beats per minute. Tap finds it for you."));
  m_bpm->setRange(BeatGrid::minBpm, BeatGrid::maxBpm);
  m_bpm->setDecimals(1);
  m_bpm->setSingleStep(1.0);
  m_bpm->setValue(grid.on() ? grid.bpm : BeatGrid::defaultBpm);
  m_bpm->setMinimumHeight(height);
  m_bpm->setAccessibleName(BeatGridSpec::tr(BeatGridSpec::bpm));
  m_tap = new QPushButton(BeatGridSpec::tr(BeatGridSpec::tap), tempo);
  m_tap->setObjectName(QStringLiteral("beatGridTap"));
  m_tap->setMinimumHeight(height);
  m_tap->setAutoDefault(false);
  m_tap->setStyleSheet(buttonStyle(false));
  m_tap->setToolTip(BeatGridSpec::tr(BeatGridSpec::tapLine));
  tempoRow->addWidget(m_bpm);
  tempoRow->addWidget(m_tap);
  tempoRow->addStretch(1);
  tempoColumn->addLayout(tempoRow);
  tempoColumn->addWidget(mutedLine(BeatGridSpec::tr(BeatGridSpec::tapLine), tempo, QStringLiteral("beatGridTapLine")));
  form->addRow(BeatGridSpec::tr(BeatGridSpec::bpm), tempo);

  m_beatsPerBar = new QSpinBox(this);
  m_beatsPerBar->setObjectName(QStringLiteral("beatGridBeatsPerBar"));
  m_beatsPerBar->setToolTip(tr("How many beats make one bar. Most dance music has 4."));
  m_beatsPerBar->setRange(1, BeatGrid::maxBeatsPerBar);
  m_beatsPerBar->setValue(std::clamp(grid.beatsPerBar, 1, BeatGrid::maxBeatsPerBar));
  m_beatsPerBar->setMinimumHeight(height);
  form->addRow(BeatGridSpec::tr(BeatGridSpec::beatsPerBar), m_beatsPerBar);

  // counted from 1 as the timeline counts: frame 1 on screen is frame 0 of the animation
  m_firstBeat = new QSpinBox(this);
  m_firstBeat->setObjectName(QStringLiteral("beatGridFirstBeat"));
  m_firstBeat->setToolTip(tr("The frame where the first beat falls."));
  m_firstBeat->setRange(1, std::max(2, frames));
  m_firstBeat->setValue(std::clamp(grid.firstBeat + 1, 1, std::max(2, frames)));
  m_firstBeat->setMinimumHeight(height);
  form->addRow(BeatGridSpec::tr(BeatGridSpec::firstBeat), m_firstBeat);
  layout->addLayout(form);

  m_snap = new QCheckBox(BeatGridSpec::tr(BeatGridSpec::snap), this);
  m_snap->setObjectName(QStringLiteral("beatGridSnap"));
  m_snap->setToolTip(tr("A key you move lands on the nearest beat."));
  m_snap->setChecked(grid.on() ? grid.snap : true);
  layout->addWidget(m_snap);
  QLabel* snapHint = mutedLine(BeatGridSpec::tr(BeatGridSpec::snapLine), this, QStringLiteral("beatGridSnapLine"));
  snapHint->setIndent(Size::spacingL);
  layout->addWidget(snapHint);

  m_size = new QLabel(this);
  m_size->setObjectName(QStringLiteral("beatGridSize"));
  m_size->setWordWrap(true);
  layout->addWidget(m_size);

  QHBoxLayout* actions = new QHBoxLayout;
  actions->addStretch(1);
  m_cancel = new QPushButton(BeatGridSpec::tr(BeatGridSpec::cancel), this);
  m_cancel->setObjectName(QStringLiteral("beatGridCancel"));
  m_cancel->setMinimumHeight(height);
  m_cancel->setAutoDefault(false);
  m_cancel->setStyleSheet(buttonStyle(false));
  m_use = new QPushButton(BeatGridSpec::tr(BeatGridSpec::use), this);
  m_use->setObjectName(QStringLiteral("beatGridUse"));
  m_use->setToolTip(tr("Keep these beat settings for this animation."));
  m_use->setMinimumHeight(height);
  m_use->setDefault(true);
  m_use->setStyleSheet(buttonStyle(true));
  actions->addWidget(m_cancel);
  actions->addWidget(m_use);
  DialogFit::finish(this, actions);

  setStyleSheet(QStringLiteral("QDialog#beatGridDialog, QDialog#beatGridDialog QWidget#dialogFitBody { background: %1; } QLabel { color: %2; }")
                  .arg(hex(Token::Surface), hex(Token::Text)));

  connect(m_show, &QCheckBox::toggled, this, &BeatGridDialog::updateState);
  connect(m_bpm, qOverload<double>(&QDoubleSpinBox::valueChanged), this, &BeatGridDialog::updateState);
  connect(m_beatsPerBar, qOverload<int>(&QSpinBox::valueChanged), this, &BeatGridDialog::updateState);
  connect(m_tap, &QPushButton::clicked, this, [this]() { tap(m_clock.elapsed()); });
  connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
  connect(m_use, &QPushButton::clicked, this, &QDialog::accept);
  updateState();
  m_show->setFocus();
}

void BeatGridDialog::tap(qint64 ms)
{
  if (!m_taps.isEmpty() && ms - m_taps.last() > BeatGrid::tapPauseMs) m_taps.clear();
  m_taps.append(ms);
  while (m_taps.size() > BeatGrid::maxTaps) m_taps.removeFirst();
  const double bpm = BeatGrid::bpmFromTaps(m_taps);
  if (bpm > 0.0)
  {
    m_show->setChecked(true);
    m_bpm->setValue(bpm);
  }
}

void BeatGridDialog::updateState()
{
  const bool on = m_show->isChecked();
  for (QWidget* w : {static_cast<QWidget*>(m_bpm), static_cast<QWidget*>(m_beatsPerBar), static_cast<QWidget*>(m_firstBeat),
                     static_cast<QWidget*>(m_snap)})
    w->setEnabled(on);
  // tapping turns the grid on, so the button stays usable
  m_size->setText(on ? BeatGridSpec::sizeLine(grid(), m_fps) : QString());
  m_size->setVisible(on);
}

BeatGrid::Grid BeatGridDialog::grid() const
{
  BeatGrid::Grid g;
  if (!m_show->isChecked()) return g;
  g.bpm = m_bpm->value();
  g.beatsPerBar = m_beatsPerBar->value();
  g.firstBeat = m_firstBeat->value() - 1;
  g.snap = m_snap->isChecked();
  return g;
}
