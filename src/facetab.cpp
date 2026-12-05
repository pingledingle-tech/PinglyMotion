/*
 * PinglyMotion - the Face tab of the Joints panel (see facetab.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "facetab.h"

#include <QEvent>
#include <QFocusEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "lucideicons.h"
#include "theme.h"

namespace
{
  QString tr2(const char* text)
  {
    return FaceSpec::tr2(text);
  }

  QFont weightOnly()
  {
    QFont font;
    font.setWeight(QFont::DemiBold);
    return font;
  }

  QFont semibold(const QFont& base)
  {
    QFont font = base;
    font.setWeight(QFont::DemiBold);
    return font;
  }

  // one point smaller than the text around it (as the Hands tab's captions)
  QFont captionFont(const QFont& base)
  {
    QFont font = base;
    if (font.pointSize() > 1) font.setPointSize(font.pointSize() - 1);
    else if (font.pointSizeF() > 1.0) font.setPointSizeF(font.pointSizeF() - 1.0);
    return font;
  }

  // a label that breaks its text into lines and asks only for its longest word's width
  class WrapLabel : public QLabel
  {
    public:
      WrapLabel(const QString& text, QWidget* parent) : QLabel(text, parent)
      {
        setWordWrap(true);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
      }

      QSize sizeHint() const override
      {
        int word = 0;
        const QFontMetrics metrics = fontMetrics();
        for (const QString& part : text().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts))
          word = std::max(word, metrics.horizontalAdvance(part));
        const QMargins m = contentsMargins();
        const int least = word + m.left() + m.right() + 2 * margin() + 1;
        return QSize(least, heightForWidth(std::max(width(), least)));
      }

      QSize minimumSizeHint() const override
      {
        const QMargins m = contentsMargins();
        return QSize(sizeHint().width(), fontMetrics().height() + m.top() + m.bottom() + 2 * margin());
      }
  };

  QFrame* headingBar(QWidget* parent)
  {
    QFrame* bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("sectionBar"));
    bar->setFixedWidth(3);
    bar->setAutoFillBackground(true);
    bar->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    return bar;
  }

  QLabel* sectionHeading(const QString& text, QWidget* parent, const QString& name)
  {
    QLabel* label = new QLabel(text, parent);
    label->setObjectName(name);
    label->setFont(weightOnly());
    return label;
  }

  int partIndex(FacePose::Part part)
  {
    return FacePose::allParts().indexOf(part);
  }

  // the biggest difference between the face and a set of writes, in degrees
  double distance(const QHash<QString, QVector3D>& face, const FacePose::Writes& writes)
  {
    double worst = 0.0;
    for (const FacePose::Write& w : writes)
    {
      const QVector3D d = face.value(w.joint) - w.angles;
      worst = std::max(worst, double(std::max({std::abs(d.x()), std::abs(d.y()), std::abs(d.z())})));
    }
    return worst;
  }

  constexpr int groupCount = 5;
}

namespace FaceSpec
{
  QString expressionName(int index)
  {
    const QVector<FacePose::Expression>& all = FacePose::expressions();
    if (index < 0 || index >= all.size()) return QString();
    return tr2(all[index].name.toUtf8().constData());
  }

  int groupOf(int index)
  {
    const QVector<FacePose::Expression>& all = FacePose::expressions();
    if (index < 0 || index >= all.size()) return -1;
    if (all[index].mood()) return 4;
    return partIndex(all[index].parts.first());
  }

  QString groupName(int group)
  {
    if (group >= 0 && group < FacePose::partCount) return tr2(partNames[group]);
    if (group == 4) return tr2(moodName);
    return QString();
  }

  bool isNeutral(int index)
  {
    const QVector<FacePose::Expression>& all = FacePose::expressions();
    return index >= 0 && index < all.size() && all[index].angles.isEmpty();
  }

  QStringList nowLines(const QHash<QString, QVector3D>& face)
  {
    auto valueOf = [](const FacePose::Reading& r, int part) {
      if (r.key == QLatin1String("neutral")) return tr2(neutralWords[part]);
      if (r.key == QLatin1String("own")) return tr2(own);
      const QString name = expressionName(FacePose::indexOf(r.key));
      return r.strength < 100 ? tr2(withStrength).arg(name).arg(r.strength) : name;
    };
    QStringList lines;
    const FacePose::Reading mood = FacePose::readMood(face);
    if (!mood.key.isEmpty())
    {
      const QString name = expressionName(FacePose::indexOf(mood.key));
      lines << tr2(partLine).arg(tr2(moodName), mood.strength < 100 ? tr2(withStrength).arg(name).arg(mood.strength) : name);
      const int look = partIndex(FacePose::Part::Look);
      lines << tr2(partLine).arg(tr2(partNames[look]), valueOf(FacePose::readPart(face, FacePose::Part::Look), look));
      return lines;
    }
    for (FacePose::Part part : FacePose::allParts())
    {
      const int p = partIndex(part);
      lines << tr2(partLine).arg(tr2(partNames[p]), valueOf(FacePose::readPart(face, part), p));
    }
    return lines;
  }
}

// ---------------------------------------------------------------------------
// FaceExpressionTiles

FaceExpressionTiles::FaceExpressionTiles(QWidget* parent) : QWidget(parent)
{
  setObjectName(QStringLiteral("faceExpressionTiles"));
  setFocusPolicy(Qt::StrongFocus);
  setAttribute(Qt::WA_Hover);
  setMouseTracking(true);
  setCursor(Qt::PointingHandCursor);
  QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  policy.setHeightForWidth(true);
  setSizePolicy(policy);
}

void FaceExpressionTiles::setChecked(const QList<int>& indexes)
{
  if (indexes == m_checked) return;
  m_checked = indexes;
  update();
}

void FaceExpressionTiles::setCurrent(int index)
{
  index = std::clamp(index, 0, count() - 1);
  if (index == m_current) return;
  m_current = index;
  setAccessibleDescription(FaceSpec::expressionName(m_current));
  update();
}

int FaceExpressionTiles::columns() const
{
  return columnsFor(width());
}

int FaceExpressionTiles::columnsFor(int width) const
{
  // three columns while the longest word fits a tile, else two (the mockup's narrow panel)
  const int gap = Theme::Size::spacingS;
  return (width - 2 * gap) / 3 >= widestWord() + 2 * Theme::Size::spacingS + 2 ? 3 : 2;
}

QFont FaceExpressionTiles::nameFont(bool picked) const
{
  return picked ? semibold(captionFont(font())) : captionFont(font());
}

int FaceExpressionTiles::widestWord() const
{
  const QFontMetrics metrics(nameFont(true));
  int widest = 0;
  for (int i = 0; i < count(); ++i)
    for (const QString& word : FaceSpec::expressionName(i).split(QLatin1Char(' '), Qt::SkipEmptyParts))
      widest = std::max(widest, metrics.horizontalAdvance(word));
  return widest;
}

FaceExpressionTiles::Layout FaceExpressionTiles::layoutFor(int width) const
{
  Layout layout;
  layout.tiles.resize(count());
  layout.groups.resize(groupCount);
  const int cols = columnsFor(width);
  const int gap = Theme::Size::spacingS;
  const int tileWidth = std::max(1, (width - (cols - 1) * gap) / cols);
  const QFontMetrics metrics(nameFont(true));
  const QFontMetrics groupMetrics(captionFont(font()));
  // every tile as tall as the tallest name needs (at least the default control height)
  const int textWidth = std::max(1, tileWidth - 2 * Theme::Size::spacingS);
  int lines = 1;
  for (int i = 0; i < count(); ++i)
  {
    const QRect r = metrics.boundingRect(QRect(0, 0, textWidth, 10000), Qt::AlignHCenter | Qt::TextWordWrap, FaceSpec::expressionName(i));
    lines = std::max(lines, (r.height() + metrics.height() - 1) / metrics.height());
  }
  const int tileHeight = std::max(Theme::Size::controlDefault, 2 * Theme::Size::spacingXs + lines * metrics.height());

  int y = 0;
  for (int group = 0; group < groupCount; ++group)
  {
    if (group > 0) y += Theme::Size::spacingS;
    layout.groups[group] = QRect(0, y, width, groupMetrics.height());
    y += groupMetrics.height() + Theme::Size::spacingXs;
    int column = 0;
    int rowTop = y;
    bool any = false;
    for (int i = 0; i < count(); ++i)
    {
      if (FaceSpec::groupOf(i) != group) continue;
      if (column == cols)
      {
        column = 0;
        rowTop += tileHeight + gap;
      }
      layout.tiles[i] = QRect(column * (tileWidth + gap), rowTop, tileWidth, tileHeight);
      ++column;
      any = true;
    }
    if (any) y = rowTop + tileHeight;
  }
  layout.height = y;
  return layout;
}

QRect FaceExpressionTiles::tileRect(int index) const
{
  if (index < 0 || index >= count()) return QRect();
  return layoutFor(width()).tiles[index];
}

QRect FaceExpressionTiles::groupRect(int group) const
{
  if (group < 0 || group >= groupCount) return QRect();
  return layoutFor(width()).groups[group];
}

int FaceExpressionTiles::heightForWidth(int width) const
{
  return layoutFor(width).height;
}

QSize FaceExpressionTiles::sizeHint() const
{
  // as narrow as two columns of the longest word: the tiles never make the Joints panel wider;
  // as tall as the width they have needs (the layout asks heightForWidth() anyway)
  return minimumSizeHint();
}

QSize FaceExpressionTiles::minimumSizeHint() const
{
  const int w = 2 * (widestWord() + 2 * Theme::Size::spacingS + 4) + Theme::Size::spacingS;
  return QSize(w, heightForWidth(std::max(width(), w)));
}

int FaceExpressionTiles::indexAt(const QPoint& pos) const
{
  const Layout layout = layoutFor(width());
  for (int i = 0; i < count(); ++i)
    if (layout.tiles[i].contains(pos)) return i;
  return -1;
}

void FaceExpressionTiles::paintEvent(QPaintEvent*)
{
  using Theme::Token;
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  const bool enabled = isEnabled();
  const QColor text = Theme::color(enabled ? Token::Text : Token::TextDisabled);
  const QColor raised = Theme::color(Token::SurfaceRaised);
  const QColor border = Theme::color(Token::Border);
  const QColor selection = Theme::color(Token::Selection);
  const QPoint mouse = mapFromGlobal(QCursor::pos());
  const int radius = Theme::Size::radiusControl;
  const Layout layout = layoutFor(width());

  // the group names, muted, as the mockup's .fgroup
  painter.setFont(captionFont(font()));
  painter.setPen(Theme::color(enabled ? Token::TextMuted : Token::TextDisabled));
  for (int group = 0; group < groupCount; ++group)
    painter.drawText(layout.groups[group], Qt::AlignLeft | Qt::AlignVCenter, FaceSpec::groupName(group));

  for (int i = 0; i < count(); ++i)
  {
    const QRect rect = layout.tiles[i];
    const bool on = m_checked.contains(i);
    const bool hover = enabled && underMouse() && rect.contains(mouse);
    QColor fill = on ? Theme::mix(raised, selection, 0.14) : raised;
    if (hover && !on) fill = Theme::mix(raised, Theme::color(Token::Text), 0.08);
    const int line = on ? 2 : Theme::Size::borderWidth;
    painter.setPen(QPen(on ? selection : border, line));
    painter.setBrush(fill);
    painter.drawRoundedRect(QRectF(rect).adjusted(line / 2.0, line / 2.0, -line / 2.0, -line / 2.0), radius, radius);
    painter.setFont(nameFont(on));
    painter.setPen(text);
    painter.drawText(rect.adjusted(Theme::Size::spacingS, Theme::Size::spacingXs, -Theme::Size::spacingS, -Theme::Size::spacingXs),
                     Qt::AlignCenter | Qt::TextWordWrap, FaceSpec::expressionName(i));
    // the keyboard focus ring (charter P8)
    if (hasFocus() && i == m_current)
    {
      painter.setBrush(Qt::NoBrush);
      painter.setPen(QPen(Theme::color(Token::FocusRing), Theme::Size::focusRingWidth));
      painter.drawRoundedRect(QRectF(rect).adjusted(1, 1, -1, -1), radius, radius);
    }
  }
}

void FaceExpressionTiles::keyPressEvent(QKeyEvent* event)
{
  const int n = count();
  int next = m_current;
  switch (event->key())
  {
    case Qt::Key_Left: next = std::max(0, m_current - 1); break;
    case Qt::Key_Right: next = std::min(n - 1, m_current + 1); break;
    case Qt::Key_Up:
    case Qt::Key_Down:
    {
      // the nearest tile in the row above or below, also across the groups
      const Layout layout = layoutFor(width());
      const QRect here = layout.tiles[m_current];
      const bool down = event->key() == Qt::Key_Down;
      int bestRow = down ? INT_MAX : INT_MIN;
      for (int i = 0; i < n; ++i)
      {
        const int top = layout.tiles[i].top();
        if (down && top > here.top()) bestRow = std::min(bestRow, top);
        if (!down && top < here.top()) bestRow = std::max(bestRow, top);
      }
      if (bestRow == INT_MAX || bestRow == INT_MIN) break;
      int bestDistance = INT_MAX;
      for (int i = 0; i < n; ++i)
      {
        if (layout.tiles[i].top() != bestRow) continue;
        const int d = std::abs(layout.tiles[i].left() - here.left());
        if (d < bestDistance)
        {
          bestDistance = d;
          next = i;
        }
      }
      break;
    }
    case Qt::Key_Home: next = 0; break;
    case Qt::Key_End: next = n - 1; break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Space:
      emit picked(m_current);
      return;
    default:
      QWidget::keyPressEvent(event);
      return;
  }
  setCurrent(next);
}

void FaceExpressionTiles::mousePressEvent(QMouseEvent* event)
{
  if (event->button() != Qt::LeftButton)
  {
    QWidget::mousePressEvent(event);
    return;
  }
  const int index = indexAt(event->position().toPoint());
  if (index < 0) return;
  setCurrent(index);
  emit picked(index);
}

void FaceExpressionTiles::focusInEvent(QFocusEvent* event)
{
  QWidget::focusInEvent(event);
  update();
}

void FaceExpressionTiles::focusOutEvent(QFocusEvent* event)
{
  QWidget::focusOutEvent(event);
  update();
}

bool FaceExpressionTiles::event(QEvent* event)
{
  if (event->type() == QEvent::HoverMove || event->type() == QEvent::HoverLeave || event->type() == QEvent::HoverEnter)
    update();
  return QWidget::event(event);
}

// ---------------------------------------------------------------------------
// FacePanel

FacePanel::FacePanel(QWidget* parent) : QWidget(parent)
{
  setObjectName(QStringLiteral("facePanel"));

  QVBoxLayout* column = new QVBoxLayout(this);
  column->setContentsMargins(0, Theme::Size::spacingS, 0, Theme::Size::spacingS);
  column->setSpacing(Theme::Size::spacingL);

  // "Face" and the caption
  QHBoxLayout* head = new QHBoxLayout;
  head->setSpacing(Theme::Size::spacingS);
  m_icon = new QLabel(this);
  m_title = new QLabel(tr2(FaceSpec::title), this);
  m_title->setObjectName(QStringLiteral("faceTitle"));
  m_title->setFont(weightOnly());
  m_caption = new WrapLabel(tr2(FaceSpec::bothSides), this);
  m_caption->setObjectName(QStringLiteral("faceCaption"));
  head->addWidget(m_icon);
  head->addWidget(m_title);
  head->addWidget(m_caption, 1);
  column->addLayout(head);

  // what the face shows now
  m_now = new WrapLabel(QString(), this);
  m_now->setObjectName(QStringLiteral("faceNow"));
  column->addWidget(m_now);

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
  m_hintRow = explainRow(m_hintIcon, m_hint, FaceSpec::hint, QStringLiteral("faceHint"));
  column->addWidget(m_hintRow);
  m_openRow = explainRow(m_openIcon, m_openLine, FaceSpec::openFirst, QStringLiteral("faceOpenFirst"));
  column->addWidget(m_openRow);

  auto sectionHead = [this](QVBoxLayout* into, QWidget* section, QLabel*& heading, const char* text, const QString& name, QLabel* count) {
    QHBoxLayout* row = new QHBoxLayout;
    row->setSpacing(Theme::Size::spacingS);
    heading = sectionHeading(tr2(text), section, name);
    m_headingBars << headingBar(section);
    row->addWidget(m_headingBars.last());
    row->addWidget(heading, 1);
    if (count) row->addWidget(count);
    into->addLayout(row);
  };

  // the ready-made expressions
  QWidget* tilesSection = new QWidget(this);
  QVBoxLayout* tilesColumn = new QVBoxLayout(tilesSection);
  tilesColumn->setContentsMargins(0, 0, 0, 0);
  tilesColumn->setSpacing(Theme::Size::spacingS);
  m_tilesCount = new QLabel(QString::number(FaceSpec::expressionCount), tilesSection);
  m_tilesCount->setObjectName(QStringLiteral("faceTilesCount"));
  sectionHead(tilesColumn, tilesSection, m_tilesHeading, FaceSpec::tilesHeading, QStringLiteral("faceTilesHeading"), m_tilesCount);
  m_tiles = new FaceExpressionTiles(tilesSection);
  m_tiles->setAccessibleName(tr2(FaceSpec::tilesHeading));
  m_tiles->setProperty("reasonName", tr2(FaceSpec::tilesHeading));
  tilesColumn->addWidget(m_tiles);
  column->addWidget(tilesSection);
  connect(m_tiles, &FaceExpressionTiles::picked, this, &FacePanel::pick);

  // Strength
  QWidget* strengthSection = new QWidget(this);
  QVBoxLayout* strengthColumn = new QVBoxLayout(strengthSection);
  strengthColumn->setContentsMargins(0, 0, 0, 0);
  strengthColumn->setSpacing(Theme::Size::spacingS);
  sectionHead(strengthColumn, strengthSection, m_strengthHeading, FaceSpec::strengthHeading, QStringLiteral("faceStrengthHeading"), nullptr);
  QGridLayout* strengthGrid = new QGridLayout;
  strengthGrid->setHorizontalSpacing(Theme::Size::spacingS);
  strengthGrid->setVerticalSpacing(Theme::Size::spacingXs);
  m_strength = new QSlider(Qt::Horizontal, strengthSection);
  m_strength->setObjectName(QStringLiteral("faceStrengthSlider"));
  m_strength->setRange(0, 100);
  m_strength->setValue(100);
  m_strength->setSingleStep(1);
  m_strength->setPageStep(10);
  m_strength->setFocusPolicy(Qt::StrongFocus);
  m_strength->setMinimumHeight(Theme::Size::controlCompact);
  m_strength->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  m_strength->setAccessibleName(tr2(FaceSpec::strengthName));
  m_strength->setProperty("reasonName", tr2(FaceSpec::strengthName));
  m_strengthHeading->setBuddy(m_strength);
  m_strengthValue = new QLabel(QStringLiteral("100%"), strengthSection);
  m_strengthValue->setObjectName(QStringLiteral("faceStrengthValue"));
  m_strengthValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_strengthValue->setMinimumWidth(m_strengthValue->fontMetrics().horizontalAdvance(QStringLiteral("100%")) + 2);
  strengthGrid->addWidget(m_strength, 0, 0);
  strengthGrid->addWidget(m_strengthValue, 0, 1);
  QHBoxLayout* scale = new QHBoxLayout;
  scale->setContentsMargins(0, 0, 0, 0);
  m_scaleNeutral = new QLabel(tr2(FaceSpec::scaleNeutral), strengthSection);
  m_scaleNeutral->setObjectName(QStringLiteral("faceScaleNeutral"));
  m_scaleFull = new QLabel(tr2(FaceSpec::scaleFull), strengthSection);
  m_scaleFull->setObjectName(QStringLiteral("faceScaleFull"));
  scale->addWidget(m_scaleNeutral);
  scale->addStretch(1);
  scale->addWidget(m_scaleFull);
  strengthGrid->addLayout(scale, 1, 0);
  strengthGrid->setColumnStretch(0, 1);
  strengthColumn->addLayout(strengthGrid);
  column->addWidget(strengthSection);
  connect(m_strength, &QSlider::valueChanged, this, [this](int value) {
    if (!m_refreshing) strengthMoved(value);
  });

  // the face over time
  QWidget* timeSection = new QWidget(this);
  QVBoxLayout* timeColumn = new QVBoxLayout(timeSection);
  timeColumn->setContentsMargins(0, 0, 0, 0);
  timeColumn->setSpacing(Theme::Size::spacingS);
  sectionHead(timeColumn, timeSection, m_timeHeading, FaceSpec::timeHeading, QStringLiteral("faceTimeHeading"), nullptr);
  m_range = new WrapLabel(QString(), timeSection);
  m_range->setObjectName(QStringLiteral("faceRange"));
  timeColumn->addWidget(m_range);
  auto button = [timeSection](const char* text, const QString& name) {
    QPushButton* b = new QPushButton(tr2(text), timeSection);
    b->setObjectName(name);
    b->setAutoDefault(false);
    b->setMinimumHeight(Theme::Size::controlCompact);
    b->setProperty("reasonName", tr2(text));
    return b;
  };
  m_blinkHere = button(FaceSpec::blinkHere, QStringLiteral("faceBlinkHereButton"));
  m_blinkRepeat = button(FaceSpec::blinkRepeat, QStringLiteral("faceBlinkRepeatButton"));
  m_look = button(FaceSpec::lookCamera, QStringLiteral("faceLookButton"));
  // one button per line: the texts are long, and a narrow panel must not cut them
  for (QPushButton* b : {m_blinkHere, m_blinkRepeat, m_look})
  {
    QHBoxLayout* row = new QHBoxLayout;
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(b);
    row->addStretch(1);
    timeColumn->addLayout(row);
  }
  column->addWidget(timeSection);
  connect(m_blinkHere, &QPushButton::clicked, this, [this]() { emit overTimeRequested(OverTime::BlinkHere); });
  connect(m_blinkRepeat, &QPushButton::clicked, this, [this]() { emit overTimeRequested(OverTime::BlinkRepeat); });
  connect(m_look, &QPushButton::clicked, this, [this]() { emit overTimeRequested(OverTime::LookAtCamera); });

  // Reset face
  QHBoxLayout* resetRow = new QHBoxLayout;
  resetRow->setContentsMargins(0, 0, 0, 0);
  m_reset = new QPushButton(tr2(FaceSpec::resetFace), this);
  m_reset->setObjectName(QStringLiteral("resetFaceButton"));
  m_reset->setAutoDefault(false);
  m_reset->setMinimumHeight(Theme::Size::controlCompact);
  m_reset->setProperty("reasonName", tr2(FaceSpec::resetFace));
  resetRow->addWidget(m_reset);
  resetRow->addStretch(1);
  column->addLayout(resetRow);
  connect(m_reset, &QPushButton::clicked, this, &FacePanel::resetFace);

  // a thin line between the face and the joint list below it (the mockup's border)
  m_rule = new QFrame(this);
  m_rule->setObjectName(QStringLiteral("faceRule"));
  m_rule->setFixedHeight(Theme::Size::borderWidth);
  m_rule->setAutoFillBackground(true);
  column->addWidget(m_rule);

  // the Tab order of the mockup: the tiles, Strength, the three time buttons, Reset face
  setTabOrder(m_tiles, m_strength);
  setTabOrder(m_strength, m_blinkHere);
  setTabOrder(m_blinkHere, m_blinkRepeat);
  setTabOrder(m_blinkRepeat, m_look);
  setTabOrder(m_look, m_reset);

  applyFonts();
  applyLook();
  refresh();
}

void FacePanel::applyFonts()
{
  const QFont small = captionFont(font());
  for (QLabel* label : {m_tilesCount, m_scaleNeutral, m_scaleFull, m_range})
    label->setFont(small);
}

void FacePanel::changeEvent(QEvent* event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::FontChange) applyFonts();
}

QSize FacePanel::sizeHint() const
{
  QSize hint = QWidget::sizeHint();
  if (layout() && layout()->hasHeightForWidth())
    hint.setHeight(std::max(hint.height(), layout()->totalHeightForWidth(hint.width())));
  return hint;
}

int FacePanel::strength() const
{
  return m_strength->value();
}

void FacePanel::forgetPick()
{
  m_lastPick = -1;
  refresh();
}

void FacePanel::setState(const State& state)
{
  m_state = state;
  if (!m_state.open && m_state.blocked.isEmpty()) m_state.blocked = tr2(FaceSpec::openWhy);
  refresh();
}

void FacePanel::setReason(QWidget* widget, bool enabled, const QString& tip, const QString& why)
{
  widget->setEnabled(enabled);
  // a greyed control says why in its tip and in the status line (charter P6, src/reasonline.h)
  widget->setToolTip(enabled ? tip : why);
  widget->setStatusTip(enabled ? QString() : why);
}

void FacePanel::refresh()
{
  if (m_refreshing) return;
  m_refreshing = true;
  const bool open = m_state.open;
  const QString why = m_state.blocked;
  const QString frameWhy = !why.isEmpty() ? why : m_state.frameBlocked;

  m_now->setText(open ? FaceSpec::nowLines(m_state.face).join(QLatin1Char('\n')) : QString());
  m_now->setVisible(open);
  m_hintRow->setVisible(m_state.hints && open);
  m_openRow->setVisible(!open);

  // the ticked tiles: the expression each part shows, or the mood
  QList<int> ticked;
  if (open)
  {
    const FacePose::Reading mood = FacePose::readMood(m_state.face);
    if (!mood.key.isEmpty()) ticked << FacePose::indexOf(mood.key);
    else
      for (FacePose::Part part : FacePose::allParts())
      {
        const FacePose::Reading r = FacePose::readPart(m_state.face, part);
        if (r.key != QLatin1String("neutral") && r.key != QLatin1String("own")) ticked << FacePose::indexOf(r.key);
      }
    const FacePose::Reading look = FacePose::readPart(m_state.face, FacePose::Part::Look);
    if (!mood.key.isEmpty() && look.key != QLatin1String("neutral") && look.key != QLatin1String("own")) ticked << FacePose::indexOf(look.key);
  }
  m_tiles->setChecked(ticked);
  setReason(m_tiles, frameWhy.isEmpty(), QStringLiteral("%1 (%2)\n%3").arg(tr2(FaceSpec::tileTip), tr2(FaceSpec::tileKey), tr2(FaceSpec::tilesKeys)), frameWhy);

  // Strength: the picked expression's strength while it still shows (the slider keeps its value otherwise)
  const int value = m_strength->value();
  m_strengthValue->setText(open ? QStringLiteral("%1%").arg(value) : QStringLiteral("–"));
  m_strength->setAccessibleDescription(tr2(FaceSpec::percent).arg(value));
  setReason(m_strength, frameWhy.isEmpty(), QStringLiteral("%1 (%2)").arg(tr2(FaceSpec::strengthTip), tr2(FaceSpec::strengthKeys)), frameWhy);

  // the face over time
  m_range->setText(open ? tr2(FaceSpec::rangeLine).arg(m_state.first + 1).arg(m_state.last + 1) : QString());
  m_range->setVisible(open);
  const FacePose::BlinkTiming timing = FacePose::blinkTiming(m_state.fps);
  QString hereWhy = frameWhy;
  if (hereWhy.isEmpty() && m_state.frame + timing.length() > m_state.frames - 1) hereWhy = tr2(FaceSpec::blinkHereWhy);
  setReason(m_blinkHere, hereWhy.isEmpty(), tr2(FaceSpec::blinkHereTip), hereWhy);
  QString repeatWhy = why;
  if (repeatWhy.isEmpty() && FacePose::blinkStarts(m_state.first, m_state.last, m_state.fps).isEmpty()) repeatWhy = tr2(FaceSpec::blinkRepeatWhy);
  setReason(m_blinkRepeat, repeatWhy.isEmpty(), tr2(FaceSpec::blinkRepeatTip), repeatWhy);
  setReason(m_look, why.isEmpty(), tr2(FaceSpec::lookCameraTip), why);

  // Reset face
  bool changed = false;
  for (auto it = m_state.face.constBegin(); it != m_state.face.constEnd() && !changed; ++it)
    changed = it.value().length() > 0.01f;
  const QString resetWhy = !frameWhy.isEmpty() ? frameWhy : (changed ? QString() : tr2(FaceSpec::resetWhy));
  setReason(m_reset, resetWhy.isEmpty(), tr2(FaceSpec::resetTip), resetWhy);
  m_refreshing = false;
}

void FacePanel::pick(int index)
{
  if (index < 0 || index >= FaceSpec::expressionCount || !m_state.blocked.isEmpty() || !m_state.frameBlocked.isEmpty()) return;
  const FacePose::Expression& e = FacePose::expressions().at(index);
  const QString name = FaceSpec::expressionName(index);
  if (FaceSpec::isNeutral(index))
  {
    m_lastPick = -1;
    emit changeRequested(FacePose::writes(e, 100), tr2(FaceSpec::pickedNeutral).arg(name));
    return;
  }
  m_lastPick = index;
  const int s = m_strength->value();
  emit changeRequested(FacePose::writes(e, s), tr2(FaceSpec::picked).arg(name).arg(s));
}

void FacePanel::strengthMoved(int value)
{
  m_strengthValue->setText(QStringLiteral("%1%").arg(value));
  m_strength->setAccessibleDescription(tr2(FaceSpec::percent).arg(value));
  if (m_lastPick < 0 || !m_state.blocked.isEmpty() || !m_state.frameBlocked.isEmpty()) return;
  // the picked expression changes only while its part still shows it at the strength before the move
  const FacePose::Expression& e = FacePose::expressions().at(m_lastPick);
  bool shown = false;
  for (int before = 0; before <= 100 && !shown; ++before)
    shown = distance(m_state.face, FacePose::writes(e, before)) <= 0.05;
  if (!shown)
  {
    m_lastPick = -1;
    return;
  }
  emit changeRequested(FacePose::writes(e, value), tr2(FaceSpec::picked).arg(FaceSpec::expressionName(m_lastPick)).arg(value));
}

void FacePanel::resetFace()
{
  if (!m_state.blocked.isEmpty() || !m_state.frameBlocked.isEmpty()) return;
  m_lastPick = -1;
  emit changeRequested(FacePose::resetWrites(FacePose::allParts()), tr2(FaceSpec::resetDone));
}

void FacePanel::applyLook()
{
  using Theme::Token;
  const QColor muted = Theme::color(Token::TextMuted);
  const QColor disabled = Theme::color(Token::TextDisabled);
  const QColor accentText = Theme::color(Token::AccentText);
  const QColor text = Theme::color(Token::Text);
  const int icon = Theme::Size::iconSmall;

  m_icon->setPixmap(LucideIcons::icon(QStringLiteral("smile"), Theme::color(Token::AreaFace), disabled).pixmap(20, 20));
  for (QLabel* info : {m_hintIcon, m_openIcon})
    info->setPixmap(LucideIcons::icon(QStringLiteral("info"), accentText, disabled).pixmap(icon, icon));
  for (QLabel* label : {m_caption, m_hint, m_openLine, m_tilesCount, m_scaleNeutral, m_scaleFull, m_range})
    label->setStyleSheet(QStringLiteral("color: %1;").arg(muted.name()));
  for (QFrame* bar : m_headingBars)
  {
    QPalette palette = bar->palette();
    palette.setColor(QPalette::Window, accentText);
    bar->setPalette(palette);
  }
  {
    QPalette palette = m_rule->palette();
    palette.setColor(QPalette::Window, Theme::color(Token::Border));
    m_rule->setPalette(palette);
  }
  m_blinkHere->setIcon(LucideIcons::icon(QStringLiteral("eye-off"), text, disabled));
  m_blinkRepeat->setIcon(LucideIcons::icon(QStringLiteral("eye"), text, disabled));
  m_look->setIcon(LucideIcons::icon(QStringLiteral("crosshair"), text, disabled));
  m_reset->setIcon(LucideIcons::icon(QStringLiteral("rotate-ccw"), text, disabled));

  // the slider as the Hands tab's: the accent colour, the focus ring on the handle
  const QColor border = Theme::color(Token::Border);
  const QString groove = QString::number(Theme::Size::spacingXs);
  m_strength->setStyleSheet(
    QStringLiteral("QSlider::groove:horizontal { height: %1px; background: %2; border-radius: %3px; }")
      .arg(groove, border.name(), QString::number(Theme::Size::spacingXs / 2)) +
    QStringLiteral("QSlider::sub-page:horizontal { background: %1; border-radius: %2px; }")
      .arg(Theme::color(Token::Accent).name(), QString::number(Theme::Size::spacingXs / 2)) +
    QStringLiteral("QSlider::handle:horizontal { background: %1; border: %2px solid %3; width: %4px; margin: -%5px 0px; border-radius: %6px; }")
      .arg(Theme::color(Token::SurfaceRaised).name(), QString::number(Theme::Size::focusRingWidth), Theme::color(Token::Accent).name(),
           QString::number(icon), QString::number((icon - Theme::Size::spacingXs) / 2), QString::number(icon / 2)) +
    QStringLiteral("QSlider::handle:horizontal:focus { border-color: %1; }").arg(Theme::color(Token::FocusRing).name()) +
    QStringLiteral("QSlider::sub-page:horizontal:disabled { background: %1; } QSlider::handle:horizontal:disabled { border-color: %1; }")
      .arg(disabled.name()));
  m_tiles->update();
}
