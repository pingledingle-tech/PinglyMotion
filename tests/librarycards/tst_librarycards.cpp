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
#include <QtTest>

#include "animation.h"
#include "bvh.h"
#include "librarycard.h"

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

  // the stored cards are what the program makes now
  void storedCardsAreWhatTheProgramMakes()
  {
    const QJsonObject index = readJson(PINGLYMOTION_LIBRARY "/index.json");
    const QJsonObject cards = readJson(PINGLYMOTION_LIBRARY "/cards.json").value("cards").toObject();
    for (const QJsonValue& value : index.value("clips").toArray())
    {
      const QJsonObject clip = value.toObject();
      if (!clip.contains("file")) continue;
      QJsonObject card = makeCard(clip);
      card["from_sha256"] = clip.value("sha256").toString();
      const QString id = clip.value("id").toString();
      QVERIFY2(card == cards.value(id).toObject(), qPrintable(id + ": run tools/library_cards.cpp again"));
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
  static QJsonObject storedCard(const QString& id)
  {
    return readJson(PINGLYMOTION_LIBRARY "/cards.json").value("cards").toObject().value(id).toObject();
  }
};

QTEST_GUILESS_MAIN(TestLibraryCards)
#include "tst_librarycards.moc"
