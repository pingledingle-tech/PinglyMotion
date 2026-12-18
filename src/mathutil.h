/*
 * PinglyMotion
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

/***************************************************************************
 *   One place for the small maths helpers that many files need: the       *
 *   angle between two rotations, rounding to a number of decimals and     *
 *   "is this vector finite". Before, each file had its own copy, and the  *
 *   copies did not all compute the same (degrees or radians, normalised  *
 *   or not, acos or atan2). Tests: tests/mathutil.                        *
 ***************************************************************************/

#ifndef MATHUTIL_H
#define MATHUTIL_H

#include <QQuaternion>
#include <QVector3D>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace MathUtil
{
  // The angle in radians (0 to pi) of the one rotation that takes a to b.
  // Both are normalised first, q and -q are the same rotation, and atan2 keeps
  // small angles exact where acos of the dot product does not. In double.
  inline double angleRadians(double ax, double ay, double az, double aw,
                             double bx, double by, double bz, double bw)
  {
    const double la = std::sqrt(ax * ax + ay * ay + az * az + aw * aw);
    const double lb = std::sqrt(bx * bx + by * by + bz * bz + bw * bw);
    if (!(la > 0.0) || !(lb > 0.0) || !std::isfinite(la) || !std::isfinite(lb)) return 0.0;
    ax /= la; ay /= la; az /= la; aw /= la;
    bx /= lb; by /= lb; bz /= lb; bw /= lb;
    // r = conjugate(a) * b
    const double rw = aw * bw + ax * bx + ay * by + az * bz;
    const double rx = aw * bx - ax * bw - ay * bz + az * by;
    const double ry = aw * by + ax * bz - ay * bw - az * bx;
    const double rz = aw * bz - ax * by + ay * bx - az * bw;
    const double v = std::sqrt(rx * rx + ry * ry + rz * rz);
    return 2.0 * std::atan2(v, std::fabs(rw));
  }

  inline double angleRadians(const QQuaternion& a, const QQuaternion& b)
  {
    return angleRadians(a.x(), a.y(), a.z(), a.scalar(), b.x(), b.y(), b.z(), b.scalar());
  }

  // the same in degrees (0 to 180)
  inline double angleDegrees(const QQuaternion& a, const QQuaternion& b)
  {
    return angleRadians(a, b) * (180.0 / 3.14159265358979323846);
  }

  // v rounded to 1/scale (scale 10 = one decimal). Not finite becomes 0, and
  // huge values are capped at +-1e12 first so the product never overflows.
  inline double rounded(double v, double scale)
  {
    if (!std::isfinite(v)) return 0.0;
    v = std::clamp(v, -1e12, 1e12);
    return std::round(v * scale) / scale;
  }
  inline double round1(double v) { return rounded(v, 10.0); }
  inline double round2(double v) { return rounded(v, 100.0); }
  inline double round3(double v) { return rounded(v, 1000.0); }

  // v cut to 0 to 1; NaN gives 0
  inline double clamp01(double v)
  {
    if (!(v > 0.0)) return 0.0;
    return v > 1.0 ? 1.0 : v;
  }

  // all three parts are finite (no NaN, no infinity)
  inline bool finite(const QVector3D& v)
  {
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
  }
}

#endif
