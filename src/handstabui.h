/*
 * PinglyMotion - small helpers that the Hands tab files share (handstab.cpp, handspanel.cpp)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_HANDSTABUI_H
#define PINGLYMOTION_HANDSTABUI_H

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

namespace
{
  QString tr2(const char* text)
  {
    return HandsSpec::tr2(text);
  }

  // semibold, nothing else set, so the size still follows the program's text size
  [[maybe_unused]] QFont weightOnly()
  {
    QFont font;
    font.setWeight(QFont::DemiBold);
    return font;
  }

  [[maybe_unused]] QFont semibold(const QFont& base)
  {
    QFont font = base;
    font.setWeight(QFont::DemiBold);
    return font;
  }

  // the caption size: one point smaller than the text around it (as the easing tiles)
  [[maybe_unused]] QFont caption(const QFont& base)
  {
    QFont font = base;
    if (font.pointSize() > 1) font.setPointSize(font.pointSize() - 1);
    else if (font.pointSizeF() > 1.0) font.setPointSizeF(font.pointSizeF() - 1.0);
    return font;
  }

  // A label that breaks its text into lines and asks only for the width of its
  // longest word (as in the Selected joint panel), so the controls set the width.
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

  [[maybe_unused]] QColor axisColour(int axis)
  {
    using Theme::Token;
    return Theme::color(axis == 0 ? Token::AxisX : (axis == 1 ? Token::AxisY : Token::AxisZ));
  }

  [[maybe_unused]] const char* axisLetter(int axis)
  {
    return axis == 0 ? "X" : (axis == 1 ? "Y" : "Z");
  }

  // a whole number of degrees for the grid; -0 shows as 0
  [[maybe_unused]] int wholeDegrees(double value)
  {
    const int whole = static_cast<int>(std::lround(value));
    return whole == 0 ? 0 : whole;
  }

  // the 3 pixel bar in accent_text on the left of a section heading, as the mockup's .sech
  [[maybe_unused]] QFrame* headingBar(QWidget* parent)
  {
    QFrame* bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("sectionBar"));
    bar->setFixedWidth(3);
    bar->setAutoFillBackground(true);
    bar->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    return bar;
  }

  // a section heading's text, semibold
  [[maybe_unused]] QLabel* sectionHeading(const QString& text, QWidget* parent, const QString& name)
  {
    QLabel* label = new QLabel(text, parent);
    label->setObjectName(name);
    label->setFont(weightOnly());
    return label;
  }
}

#endif
