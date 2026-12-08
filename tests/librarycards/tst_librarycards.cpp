/*
 * PinglyMotion - test of the text cards of the library clips (WP-02 task E1, src/librarycard.*, library/cards.json)
 *
 * Every bundled clip has a card in library/cards.json, made from the very file the index lists; the
 * cards are what the program makes now; and the exact text of several cards is checked letter for
 * letter (a walk, a sit down, a stand up, lying, a held pose), so a change of a threshold or of a
 * word shows here and the cards are made again on purpose (tools/library_cards.cpp).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "bvh.h"
#include "librarycard.h"
#include "rotation.h"

namespace
{
  QJsonObject readJson(const QString& path)
  {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
  }

  QJsonObject makeCard(const QJsonObject& clip, QByteArray* bytes = nullptr)
  {
    QFile file(QStringLiteral(PINGLYMOTION_LIBRARY "/") + clip.value("file").toString());
    if (!file.open(QIODevice::ReadOnly)) return QJsonObject();
    const QByteArray data = file.readAll();
    if (bytes) *bytes = data;
    BVH bvh;
    Animation animation(&bvh, file.fileName(), &data);
    return LibraryCard::make(&animation, clip.value("source").toString());
  }

  // the hip line of the card of the bundled slow walk (cmu-07-04), with the whole walk turned
  // about the vertical axis: "startDegrees" at the first played frame, then "turnDegrees" more,
  // evenly, by the last frame. Each step of the hip is turned with the figure, so the figure walks
  // where it faces: a half turn makes it walk towards -Z, a full turn walks it in a circle.
  QString hipLineOfTurnedWalk(double startDegrees, double turnDegrees)
  {
    QFile file(QStringLiteral(PINGLYMOTION_LIBRARY "/cmu/cmu_07_04.bvh"));
    if (!file.open(QIODevice::ReadOnly)) return QString();
    QStringList lines = QString::fromLatin1(file.readAll()).split('\n');
    int first = lines.indexOf(QRegularExpression("^Frame Time:.*")) + 1;
    int frames = 0;
    for (int i = first; i < lines.size(); i++) if (!lines[i].trimmed().isEmpty()) frames++;
    // the hip's channels: Xposition Yposition Zposition Xrotation Zrotation Yrotation
    const int axes[3] = {0, 2, 1};
    QVector3D previousOld, previousNew;
    for (int f = 0; f < frames; f++)
    {
      QStringList v = lines[first + f].split(' ', Qt::SkipEmptyParts);
      const QVector3D old(v[0].toFloat(), v[1].toFloat(), v[2].toFloat());
      if (f == 0) { previousOld = previousNew = old; continue; }   // frame 0 is the rest pose
      const double degrees = startDegrees + turnDegrees * (f - 1) / std::max(1, frames - 2);
      const QQuaternion yaw = QQuaternion::fromAxisAndAngle(0, 1, 0, float(degrees));
      const QVector3D now = f == 1 ? old : previousNew + yaw.rotatedVector(old - previousOld);
      previousOld = old;
      previousNew = now;
      const QQuaternion turn = QQuaternion::fromAxisAndAngle(1, 0, 0, v[3].toFloat()) *
                               QQuaternion::fromAxisAndAngle(0, 0, 1, v[4].toFloat()) *
                               QQuaternion::fromAxisAndAngle(0, 1, 0, v[5].toFloat());
      double angles[3];
      Rotation::eulerFromAxes(yaw * turn, axes, angles);
      v[0] = QString::number(now.x(), 'f', 4);
      v[2] = QString::number(now.z(), 'f', 4);
      v[3] = QString::number(angles[0], 'f', 4);
      v[4] = QString::number(angles[1], 'f', 4);
      v[5] = QString::number(angles[2], 'f', 4);
      lines[first + f] = v.join(' ');
    }
    const QByteArray data = lines.join('\n').toLatin1();
    BVH bvh;
    Animation animation(&bvh, file.fileName(), &data);
    for (const QJsonValue& step : LibraryCard::make(&animation, "cmu").value("steps").toArray())
      if (step.toString().startsWith("Hip:")) return step.toString();
    return QString();
  }
}

class TestLibraryCards : public QObject
{
  Q_OBJECT
private slots:
  void everyBundledClipHasItsCard()
  {
    const QJsonObject index = readJson(PINGLYMOTION_LIBRARY "/index.json");
    const QJsonObject cards = readJson(PINGLYMOTION_LIBRARY "/cards.json").value("cards").toObject();
    QCOMPARE(readJson(PINGLYMOTION_LIBRARY "/cards.json").value("schema_version").toInt(), 1);
    int bundled = 0;
    for (const QJsonValue& value : index.value("clips").toArray())
    {
      const QJsonObject clip = value.toObject();
      if (!clip.contains("file")) continue;
      bundled++;
      const QString id = clip.value("id").toString();
      const QJsonObject card = cards.value(id).toObject();
      QVERIFY2(!card.isEmpty(), qPrintable(id));
      QCOMPARE(card.value("from_sha256").toString(), clip.value("sha256").toString());
      QVERIFY2(!card.value("steps").toArray().isEmpty(), qPrintable(id));
      QCOMPARE(card.value("poses").toArray().size(), 3);
      QVERIFY2(!card.value("use").toString().isEmpty(), qPrintable(id));
      QVERIFY2(!card.value("limits").toString().isEmpty(), qPrintable(id));
    }
    QCOMPARE(cards.size(), bundled);   // no card of a clip that is gone
  }

  // the stored cards are what the program makes now. The words must be the same everywhere; the numbers may
  // differ by rounding, because the floating point of another compiler or Qt version rounds a value that lies
  // on the edge of two numbers the other way (the first run of this test on the CI runner found one), so
  // each number may differ by 1 or by 2 percent, whichever is larger. Making all the cards takes a minute (more
  // than five minutes under the address and undefined-behaviour sanitizers, which is the limit of one test function),
  // so about 16 clips spread over the whole library are made again here; the whole library is checked with
  // `pinglymotion_library_cards <library> --check` (docs/REFERENCE_LIBRARY_SCHEMA.md), and tests/test_reference_library.py
  // checks every card against its clip's SHA-256.
  void storedCardsAreWhatTheProgramMakes()
  {
    const QJsonObject index = readJson(PINGLYMOTION_LIBRARY "/index.json");
    const QJsonObject cards = readJson(PINGLYMOTION_LIBRARY "/cards.json").value("cards").toObject();
    const int step = std::max(1, int(index.value("clips").toArray().size()) / 16);
    int position = -1;
    for (const QJsonValue& value : index.value("clips").toArray())
    {
      const QJsonObject clip = value.toObject();
      if (!clip.contains("file")) continue;
      if (++position % step != 0) continue;
      QJsonObject card = makeCard(clip);
      card["from_sha256"] = clip.value("sha256").toString();
      const QString id = clip.value("id").toString();
      const QJsonObject stored = cards.value(id).toObject();
      QStringList difference;
      for (const char* field : {"steps", "poses", "use", "limits"})
      {
        const QStringList a = lines(card.value(field)), b = lines(stored.value(field));
        if (a.size() != b.size()) { difference << QString("%1: %2 lines, stored %3").arg(field).arg(a.size()).arg(b.size()); continue; }
        for (int i = 0; i < a.size(); i++)
          if (!sameWords(a[i], b[i])) difference << QString("%1[%2]:\n  now:    %3\n  stored: %4").arg(field).arg(i).arg(a[i], b[i]);
      }
      QVERIFY2(difference.isEmpty(), qPrintable(id + ": run tools/library_cards.cpp again\n" + difference.join("\n")));
    }
  }

  void aWalkLoopsAndStaysInPlace()
  {
    const QJsonObject card = storedCard("m2m-walk");
    QVERIFY(card.value("use").toString().startsWith("Loops (standing): the joints end where they start (seam: small jump)"));
    QVERIFY(card.value("use").toString().endsWith("It stays in place."));
    QCOMPARE(card.value("steps").toArray().at(1).toString(),
             QString("Hip: starts 37.6 in (0.96 m) above the clip's lowest ankle, ends 37.9 in (0.96 m), lowest 37.4 in (0.95 m), "
                     "highest 39.8 in (1.01 m) (standing in the rest pose: 39.4 in (1.00 m)); stays in place."));
    QVERIFY(card.value("steps").toArray().contains("Postures, in order: standing (frames 2 to 51)."));
  }

  void sittingDownIsATransition()
  {
    const QJsonObject card = storedCard("m2m-sitting-enter");
    QCOMPARE(card.value("use").toString(),
             QString("Transition from standing to sitting or squatting (thighs level or higher): a move between two postures, "
                     "not a pose that can be held and not made to loop. It shifts the hip 12.0 in (0.30 m) along the floor."));
    QVERIFY(card.value("steps").toArray().contains(
        "Postures, in order: standing (frames 2 to 19), then crouched (knees bent, hip lowered) (frames 20 to 27), "
        "then sitting or squatting (thighs level or higher) (frames 28 to 51)."));
    QVERIFY(card.value("poses").toArray().at(0).toString().startsWith("Start (frame 2): standing; hip 37.9 in (0.96 m) above the floor"));
    QVERIFY(card.value("poses").toArray().at(2).toString().startsWith("End (frame 51): sitting or squatting"));
  }

  void standingUpIsTheOtherWay()
  {
    QVERIFY(storedCard("m2m-sitting-exit").value("use").toString().startsWith(
        "Transition from sitting or squatting (thighs level or higher) to standing: a move between two postures"));
  }

  void lyingAndHeldPoses()
  {
    const QString sleeping = storedCard("m2m-sleeping").value("use").toString();
    QVERIFY2(sleeping.startsWith("Held pose (lying on the back): hardly moves"), qPrintable(sleeping));
    const QString poseText = storedCard("m2m-sleeping").value("poses").toArray().at(0).toString();
    QVERIFY2(poseText.startsWith("Start (frame 2): lying on the back; hip 2.0 in (0.05 m) above the floor"), qPrintable(poseText));
    QVERIFY2(poseText.contains("both knees near the floor, both hands near the floor"), qPrintable(poseText));
    QVERIFY(storedCard("m2m-crawl").value("steps").toArray().last().toString().startsWith("Postures, in order: lying on the front"));
    QVERIFY(storedCard("m2m-idle-a").value("use").toString().startsWith("Held pose (standing)"));
  }

  void aMocapWalkTravelsAndLimitsAreSaid()
  {
    const QJsonObject card = storedCard("cmu-07-04");
    QVERIFY(card.value("use").toString().contains("It travels 170.9 in (4.34 m) along the floor: for an AO that stays in place, the hip needs holding."));
    QVERIFY(card.value("limits").toString().contains("no formal licence text (UNCERTAIN)"));
    QVERIFY(card.value("steps").toArray().contains(
        "Loop seam: the joints end 42 degrees from where they start (jump); the hip's travel is not counted."));
    QVERIFY(card.value("limits").toString().startsWith("No finger motion"));
  }

  // forward and back are the figure's own: a forward walk that faces -Z (as the 100STYLE clips do)
  // or turns in a full circle still walks forward, and the distance stays that of the straight walk
  void forwardIsTheWayTheFigureFaces()
  {
    static const QRegularExpression travel(QStringLiteral("\\(([0-9.]+) in \\([0-9.]+ m\\) (forward|back), "));
    for (const auto& [start, turn] : std::vector<std::pair<double, double>>{{0, 0}, {180, 0}, {90, 0}, {0, 360}, {180, -360}})
    {
      const QString line = hipLineOfTurnedWalk(start, turn);
      const QRegularExpressionMatch m = travel.match(line);
      QVERIFY2(m.hasMatch(), qPrintable(line));
      QCOMPARE(m.captured(2), QString("forward"));
      QVERIFY2(m.captured(1).toDouble() > 150.0, qPrintable(QString("start %1, turn %2: %3").arg(start).arg(turn).arg(line)));
    }
  }

  void textIsPlainLines()
  {
    const QString text = LibraryCard::text(storedCard("m2m-head-nod"));
    QVERIFY(text.startsWith("Steps:\n- "));
    QVERIFY(text.contains("\nKey poses:\n- Start (frame 2): "));
    QVERIFY(text.contains("\nUse: "));
    QVERIFY(text.contains("\nLimits: No finger motion"));
    QVERIFY(LibraryCard::text(QJsonObject()).isEmpty());
  }

  void aClipWithoutPlayedFramesHasNoCard()
  {
    QVERIFY(LibraryCard::make(nullptr, "cmu").isEmpty());
  }

private:
  static QStringList lines(const QJsonValue& value)
  {
    if (value.isString()) return {value.toString()};
    QStringList out;
    for (const QJsonValue& v : value.toArray()) out << v.toString();
    return out;
  }

  // the same words and the same numbers, each number within 1 or 2 percent
  static bool sameWords(const QString& a, const QString& b)
  {
    static const QRegularExpression number(QStringLiteral("-?\\d+(\\.\\d+)?"));
    if (QString(a).replace(number, "#") != QString(b).replace(number, "#")) return false;
    QRegularExpressionMatchIterator ia = number.globalMatch(a), ib = number.globalMatch(b);
    while (ia.hasNext() && ib.hasNext())
    {
      const double x = ia.next().captured().toDouble(), y = ib.next().captured().toDouble();
      if (std::abs(x - y) > std::max(1.0, 0.02 * std::max(std::abs(x), std::abs(y)))) return false;
    }
    return true;
  }

  static QJsonObject storedCard(const QString& id)
  {
    return readJson(PINGLYMOTION_LIBRARY "/cards.json").value("cards").toObject().value(id).toObject();
  }
};

QTEST_GUILESS_MAIN(TestLibraryCards)
#include "tst_librarycards.moc"
