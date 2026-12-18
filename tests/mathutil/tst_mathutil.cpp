/*
 * PinglyMotion - test of the shared maths helpers (src/mathutil.h, src/animfile.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QtTest>

#include <cmath>
#include <limits>

#include "animfile.h"
#include "mathutil.h"

class TestMathUtil : public QObject
{
  Q_OBJECT

  private slots:
    void sameRotationIsZero();
    void knownAngles();
    void signOfTheQuaternionDoesNotMatter();
    void unnormalisedInputIsNormalised();
    void smallAnglesStayExact();
    void degenerateInputGivesZero();
    void plainPartsMatchTheQuaternionForm();
    void rounding();
    void roundingCapsAndCleans();
    void finiteVector();
    void clampToZeroOne();
    void channelKinds();
};

void TestMathUtil::sameRotationIsZero()
{
  const QQuaternion q = QQuaternion::fromAxisAndAngle(0.3f, 0.5f, 0.8f, 47.0f);
  QCOMPARE(MathUtil::angleRadians(q, q), 0.0);
  QCOMPARE(MathUtil::angleDegrees(QQuaternion(), QQuaternion()), 0.0);
}

void TestMathUtil::knownAngles()
{
  const QQuaternion none;
  for (float deg : {1.0f, 10.0f, 45.0f, 90.0f, 135.0f, 179.0f})
  {
    const QQuaternion q = QQuaternion::fromAxisAndAngle(0.0f, 1.0f, 0.0f, deg);
    QVERIFY2(std::fabs(MathUtil::angleDegrees(none, q) - deg) < 1e-4, qPrintable(QString::number(deg)));
    QVERIFY(std::fabs(MathUtil::angleRadians(none, q) - qDegreesToRadians(double(deg))) < 1e-6);
  }
  // between two turns about the same axis: the difference
  const QQuaternion a = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, 20.0f);
  const QQuaternion b = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, 75.0f);
  QVERIFY(std::fabs(MathUtil::angleDegrees(a, b) - 55.0) < 1e-4);
  QVERIFY(std::fabs(MathUtil::angleDegrees(b, a) - 55.0) < 1e-4);
}

void TestMathUtil::signOfTheQuaternionDoesNotMatter()
{
  const QQuaternion a = QQuaternion::fromAxisAndAngle(0.0f, 0.0f, 1.0f, 30.0f);
  const QQuaternion b = QQuaternion::fromAxisAndAngle(0.0f, 0.0f, 1.0f, 100.0f);
  QVERIFY(std::fabs(MathUtil::angleDegrees(a, -b) - 70.0) < 1e-4);
  QVERIFY(std::fabs(MathUtil::angleDegrees(-a, b) - 70.0) < 1e-4);
  QVERIFY(MathUtil::angleDegrees(a, -a) < 1e-6);
}

void TestMathUtil::unnormalisedInputIsNormalised()
{
  const QQuaternion q = QQuaternion::fromAxisAndAngle(0.0f, 1.0f, 0.0f, 60.0f);
  QVERIFY(std::fabs(MathUtil::angleDegrees(QQuaternion() * 3.0f, q * 0.25f) - 60.0) < 1e-4);
}

void TestMathUtil::smallAnglesStayExact()
{
  // acos of the dot product loses small angles in float; this must not
  const QQuaternion q = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, 0.01f);
  QVERIFY(std::fabs(MathUtil::angleDegrees(QQuaternion(), q) - 0.01) < 1e-5);
}

void TestMathUtil::degenerateInputGivesZero()
{
  const float nan = std::numeric_limits<float>::quiet_NaN();
  QCOMPARE(MathUtil::angleRadians(QQuaternion(0, 0, 0, 0), QQuaternion()), 0.0);
  QCOMPARE(MathUtil::angleRadians(QQuaternion(nan, 0, 0, 0), QQuaternion()), 0.0);
}

void TestMathUtil::plainPartsMatchTheQuaternionForm()
{
  const QQuaternion a = QQuaternion::fromEulerAngles(10.0f, 20.0f, 30.0f);
  const QQuaternion b = QQuaternion::fromEulerAngles(-40.0f, 5.0f, 80.0f);
  const double plain = MathUtil::angleRadians(a.x(), a.y(), a.z(), a.scalar(), b.x(), b.y(), b.z(), b.scalar());
  QCOMPARE(plain, MathUtil::angleRadians(a, b));
  // and agrees with the angle of conjugate(a) * b
  const QQuaternion r = a.conjugated() * b;
  QVERIFY(std::fabs(plain - 2.0 * std::acos(std::min(1.0, std::fabs(double(r.scalar()))))) < 1e-5);
}

void TestMathUtil::rounding()
{
  QCOMPARE(MathUtil::round1(1.24), 1.2);
  QCOMPARE(MathUtil::round1(1.25), 1.3);
  QCOMPARE(MathUtil::round1(-1.26), -1.3);
  QCOMPARE(MathUtil::round2(3.14159), 3.14);
  QCOMPARE(MathUtil::round3(2.71828), 2.718);
  QCOMPARE(MathUtil::rounded(17.4, 1.0), 17.0);
}

void TestMathUtil::clampToZeroOne()
{
  QCOMPARE(MathUtil::clamp01(0.25), 0.25);
  QCOMPARE(MathUtil::clamp01(-3.0), 0.0);
  QCOMPARE(MathUtil::clamp01(7.0), 1.0);
  QCOMPARE(MathUtil::clamp01(1.0), 1.0);
  QCOMPARE(MathUtil::clamp01(std::numeric_limits<double>::quiet_NaN()), 0.0);
  QCOMPARE(MathUtil::clamp01(std::numeric_limits<double>::infinity()), 1.0);
}

void TestMathUtil::roundingCapsAndCleans()
{
  QCOMPARE(MathUtil::round2(std::numeric_limits<double>::quiet_NaN()), 0.0);
  QCOMPARE(MathUtil::round2(std::numeric_limits<double>::infinity()), 0.0);
  QCOMPARE(MathUtil::round1(1e30), 1e12);
  QCOMPARE(MathUtil::round1(-1e30), -1e12);
}

void TestMathUtil::finiteVector()
{
  QVERIFY(MathUtil::finite(QVector3D(1, 2, 3)));
  QVERIFY(!MathUtil::finite(QVector3D(std::numeric_limits<float>::quiet_NaN(), 0, 0)));
  QVERIFY(!MathUtil::finite(QVector3D(0, std::numeric_limits<float>::infinity(), 0)));
  QVERIFY(!MathUtil::finite(QVector3D(0, 0, -std::numeric_limits<float>::infinity())));
}

void TestMathUtil::channelKinds()
{
  using AnimFile::Channel;
  for (Channel c : {Channel::XPosition, Channel::YPosition, Channel::ZPosition})
  {
    QVERIFY(AnimFile::isPosition(c));
    QVERIFY(!AnimFile::isRotation(c));
  }
  for (Channel c : {Channel::XRotation, Channel::YRotation, Channel::ZRotation})
  {
    QVERIFY(AnimFile::isRotation(c));
    QVERIFY(!AnimFile::isPosition(c));
  }
}

QTEST_MAIN(TestMathUtil)
#include "tst_mathutil.moc"
