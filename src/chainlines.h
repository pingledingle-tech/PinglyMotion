/*
 * PinglyMotion - chain and ribbon lines in the 3D view (Script Lab, job A4, part 2)
 *
 * What the 3D view needs to draw a chain a script made between two props
 * (scriptlab/labchains.h): the pieces of the straight line on screen, its
 * colour and the word beside it. Locked: one solid line in the danger colour
 * and the word Locked. Free: a dashed line in the success colour and the word
 * Free. The word stands in a small tag in the middle of the line, with the
 * line's colour as text and border on the surface colour, so the meaning
 * never rests on colour alone (design charter P10). No physics: a straight
 * line between the props' centres.
 *
 * WP-07: a chain to a key outside the watched object (a wall ring, a post,
 * a leash holder) has no prop to end at, so it ends at an anchor point of
 * its own: 1 m in front of the figure's start place and 0.9 m above the
 * floor, one anchor per outside key, side by side 0.5 m apart. A small
 * square in the line's colour marks the anchor. The word is the same.
 *
 * Header only, so a test can check it without the 3D view.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef CHAINLINES_H
#define CHAINLINES_H

#include <cmath>

#include <QColor>
#include <QList>
#include <QPointF>
#include <QVector3D>
#include <QString>
#include <QStringList>
#include <QVector>

#include "scriptlab/labchains.h"
#include "theme.h"

namespace ChainLines
{
  struct Line
  {
    QString from;      // the prop the chain starts at
    QString to;        // the prop it goes to
    bool locked = false;
    QString word;      // "Locked" or "Free"
    bool outside = false;   // WP-07: the chain ends at an anchor point, not at the prop "to"
    QVector3D anchor;       // where, in scene units (inches; y up, +z in front of the figure)
  };

  // WP-07: the anchor of outside key number index of count (0 based), in scene units: 1 m (39.37 in) in front,
  // 0.9 m (35.43 in) above the floor, the anchors side by side 0.5 m (19.69 in) apart around the middle
  constexpr float AnchorAhead = 39.3701f;
  constexpr float AnchorHeight = 35.4331f;
  constexpr float AnchorSpacing = 19.6850f;
  inline QVector3D anchorPosition(int index, int count)
  {
    const float side = (float(index) - float(qMax(1, count) - 1) / 2.0f) * AnchorSpacing;
    return QVector3D(side, AnchorHeight, AnchorAhead);
  }

  // the half side of the anchor's square, in pixels at 100 percent
  constexpr double AnchorMark = 5.0;
  // the four sides of the square around the anchor on screen, as pairs of points
  inline QVector<QPointF> anchorSquare(const QPointF& at, double scale)
  {
    const double d = AnchorMark * scale;
    const QPointF a = at + QPointF(-d, -d), b = at + QPointF(d, -d), c = at + QPointF(d, d), e = at + QPointF(-d, d);
    return QVector<QPointF>{a, b, b, c, c, e, e, a};
  }

  // dashes of a free chain, in pixels at 100 percent (scaled with the text size)
  constexpr double DashOn = 8.0;
  constexpr double DashOff = 6.0;
  // the line's width in pixels at 100 percent
  constexpr double Width = 3.0;

  // the pieces of the line from a to b on screen, as pairs of points: one piece when locked,
  // dashes when free
  inline QVector<QPointF> pieces(const QPointF& a, const QPointF& b, bool locked, double scale)
  {
    QVector<QPointF> out;
    const double length = std::hypot(b.x() - a.x(), b.y() - a.y());
    if (locked || length <= 0.0)
    {
      out << a << b;
      return out;
    }
    const double on = DashOn * scale, off = DashOff * scale;
    for (double at = 0.0; at < length; at += on + off)
    {
      const double end = std::min(length, at + on);
      out << a + (b - a) * (at / length) << a + (b - a) * (end / length);
    }
    return out;
  }

  // the line's colour: danger when locked, success when free (theme tokens)
  inline QColor colour(bool locked, bool dark)
  {
    return Theme::color(locked ? Theme::Token::Danger : Theme::Token::Success, dark);
  }

  // the word's tag: the line's colour as text and border, on surface, radius.small
  inline QString tagStyle(bool locked, bool dark, int radius)
  {
    const QColor c = colour(locked, dark);
    return QStringLiteral("QLabel { background: %1; color: %2; border: 1px solid %2; border-radius: %3px; padding: 0px 4px; }")
      .arg(Theme::color(Theme::Token::Surface, dark).name(), c.name()).arg(radius);
  }

  // the lines for the chains of a run: an outside chain gets the anchor of its key (one anchor per key, in the
  // order the keys first come)
  inline QList<Line> fromChains(const QVector<LabChains::Chain>& chains)
  {
    QStringList keys;
    for (const LabChains::Chain& chain : chains)
      if (chain.outside && !keys.contains(chain.toKey)) keys << chain.toKey;
    QList<Line> lines;
    for (const LabChains::Chain& chain : chains)
    {
      Line line{chain.from, chain.to, chain.locked, chain.word()};
      if (chain.outside)
      {
        line.outside = true;
        line.anchor = anchorPosition(int(keys.indexOf(chain.toKey)), int(keys.size()));
      }
      lines.append(line);
    }
    return lines;
  }

  // where the word stands: the middle of the line
  inline QPointF middle(const QPointF& a, const QPointF& b) { return (a + b) / 2.0; }
}

#endif
