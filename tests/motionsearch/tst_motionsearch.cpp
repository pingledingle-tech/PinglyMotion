/*
 * PinglyMotion - from a sentence to library clips (src/motionsearch.*, text to motion part 2)
 *
 * The rules of the split and the ranking on small made-up clips, then the fixed set of 20
 * sentences (tests/motionsearch/sentences.json) against the library index (library/index.json).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "motionsearch.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

using namespace MotionSearch;

namespace
{
  QJsonObject readJson(const QString& path)
  {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) qFatal("cannot open %s", qPrintable(path));
    return QJsonDocument::fromJson(file.readAll()).object();
  }

  const QList<Clip>& library()
  {
    static const QList<Clip> clips = clipsFromIndex(readJson(QStringLiteral(PINGLYMOTION_LIBRARY "/index.json")));
    return clips;
  }

  int indexOf(const QList<Clip>& clips, const QString& id)
  {
    for (int i = 0; i < clips.size(); i++) if (clips[i].id == id) return i;
    return -1;
  }

  Clip clip(const char* id, const char* name, const QStringList& tags, const char* licence = "CC0 1.0")
  {
    Clip c;
    c.id = id;
    c.name = name;
    c.tags = tags;
    c.licence = licence;
    return c;
  }
}

class MotionSearchTest : public QObject
{
  Q_OBJECT

  private slots:
    void splitsIntoPhrases();
    void readsNorwegianAndSides();
    void ranksClips();
    void wholeAndSuggestion();
    void twentySentences();
};

void MotionSearchTest::splitsIntoPhrases()
{
  QList<Phrase> p = split("Sits and waves");
  QCOMPARE(p.size(), 2);
  QCOMPARE(p[0].text, QString("sits"));
  QCOMPARE(p[0].action, QString("sit"));
  QVERIFY(p[0].role == Role::Body);
  QCOMPARE(p[0].tags, QStringList({"sit"}));
  QCOMPARE(p[1].action, QString("wave"));
  QVERIFY(p[1].role == Role::Arms);
  QCOMPARE(p[1].words, QStringList({"wave", "greet"}));

  // commas, while, then; a mood joins its phrase; a mood before the action joins the first phrase
  p = split("walks happily while clapping, then nods");
  QCOMPARE(p.size(), 3);
  QCOMPARE(p[0].tags, QStringList({"walk", "happy"}));
  QVERIFY(p[2].role == Role::Head);
  p = split("sits, sad");
  QCOMPARE(p.size(), 1);
  QCOMPARE(p[0].tags, QStringList({"sit", "sad"}));
  p = split("a slow, tired walk");
  QCOMPARE(p.size(), 1);
  QCOMPARE(p[0].action, QString("walk"));
  QCOMPARE(p[0].tags, QStringList({"walk", "slow"}));
  QVERIFY(p[0].words.contains("tired"));

  // words not understood are listed, small words are not; a sentence with no action gives a phrase with role none
  p = split("juggles the oranges");
  QCOMPARE(p.size(), 1);
  QVERIFY(p[0].role == Role::None);
  QCOMPARE(p[0].unknown, QStringList({"juggles", "oranges"}));
  QVERIFY(split("").isEmpty());
  QVERIFY(split("  ,, and og ").isEmpty());

  // at most MAX_PHRASES phrases, at most MAX_SENTENCE_CHARS characters read
  QCOMPARE(split("sits and waves and nods and claps and talks and drinks").size(), MAX_PHRASES);
  QVERIFY(split(QString(1000, 'x') + " sits").size() == 1);
  QVERIFY(split(QString(1000, 'x') + " sits")[0].action.isEmpty());

  QCOMPARE(roleName(Role::Body), QString("body"));
  QCOMPARE(roleName(Role::None), QString("none"));
}

void MotionSearchTest::readsNorwegianAndSides()
{
  QList<Phrase> p = split("Sitter på bakken og vinker med høyre hånd");
  QCOMPARE(p.size(), 2);
  QCOMPARE(p[0].action, QString("sit"));
  QCOMPARE(p[0].tags, QStringList({"sit", "floor"}));
  QCOMPARE(p[1].action, QString("wave"));
  QCOMPARE(p[1].side, QString("right"));
  QVERIFY(p[1].unknown.isEmpty());
  p = split("står på kne mens han nikker");
  QCOMPARE(p.size(), 2);
  QCOMPARE(p[0].action, QString("stand"));
  QVERIFY(p[0].words.contains("kneel"));   // the second action of a phrase helps the ranking
  QCOMPARE(p[1].action, QString("nod"));
  p = split("går så løper");
  QCOMPARE(p.size(), 2);
  QCOMPARE(p[1].action, QString("run"));
  QCOMPARE(split("vinker med venstre")[0].side, QString("left"));
}

void MotionSearchTest::ranksClips()
{
  const QList<Clip> clips = {
    clip("a-sit-down", "Sit down", {"sit", "transition"}),
    clip("b-sit-ground", "Sit on the ground", {"sit", "idle"}),
    clip("c-sit-talk", "Sit and talk", {"sit", "talk"}),
    clip("d-sit", "Sit, idle", {"sit", "idle"}),
    clip("e-sit-cmu", "Sit", {"sit", "idle"}, "CMU: no restrictions on use (UNCERTAIN)"),
    clip("f-wave", "Greeting", {"wave", "gesture"}),
    clip("g-walk", "Walk", {"walk", "loop"}),
  };
  const Phrase sit = split("sits")[0];
  QCOMPARE(score(sit, clips[6]), 0);   // no sit
  QCOMPARE(score(sit, clips[5]), 0);
  const QList<Hit> hits = rank(sit, clips, 10);
  QCOMPARE(hits.size(), 5);
  // the plain clip that can be held, a clear licence before CMU at the same score; then the ground,
  // another action, and the transition last
  QCOMPARE(clips[hits[0].clip].id, QString("d-sit"));
  QCOMPARE(clips[hits[1].clip].id, QString("e-sit-cmu"));
  QCOMPARE(hits[0].score, hits[1].score);
  QCOMPARE(clips[hits[2].clip].id, QString("b-sit-ground"));
  QCOMPARE(clips[hits[4].clip].id, QString("a-sit-down"));
  QCOMPARE(rank(sit, clips, 2).size(), 2);
  QCOMPARE(rank(sit, clips, 0).size(), 0);
  // the ground asked for: the ground clip first
  QCOMPARE(clips[rank(split("sits on the ground")[0], clips, 1)[0].clip].id, QString("b-sit-ground"));
  // best() takes a clear licence over a higher score
  QList<Clip> cmuFirst = {clip("x-cmu", "Sit, idle", {"sit", "idle", "calm"}, "CMU: unclear"), clip("y-cc0", "Sit", {"sit"})};
  const Phrase calm = split("sits calmly")[0];
  QVERIFY(score(calm, cmuFirst[0]) > score(calm, cmuFirst[1]));
  QCOMPARE(best(calm, cmuFirst), 1);
  QCOMPARE(best(calm, cmuFirst, 1), 0);
  QCOMPARE(best(split("swims")[0], cmuFirst), -1);
  QVERIFY(!cmuFirst[0].clearLicence() && cmuFirst[1].clearLicence());
}

void MotionSearchTest::wholeAndSuggestion()
{
  const QList<Clip> clips = {
    clip("c-sit-talk", "Sit and talk", {"sit", "talk"}),
    clip("d-sit", "Sit, idle", {"sit", "idle"}),
    clip("f-wave", "Greeting", {"wave", "gesture"}),
    clip("h-nod", "Nod", {"gesture"}),
  };
  QList<Phrase> p = split("sits and talks");
  QCOMPARE(rankWhole(p, clips, 5).size(), 1);
  QCOMPARE(clips[rankWhole(p, clips, 5)[0].clip].id, QString("c-sit-talk"));
  Suggestion s = suggest(p, clips);
  QVERIFY(s.ok);
  QCOMPARE(clips[s.base].id, QString("d-sit"));
  QCOMPARE(clips[s.top].id, QString("c-sit-talk"));

  p = split("sits and waves with the left hand");
  QVERIFY(rankWhole(p, clips, 5).isEmpty());
  s = suggest(p, clips);
  QVERIFY(s.ok);
  QCOMPARE(s.parts, QStringList({"left_arm"}));
  QCOMPARE(s.basePhrase, 0);
  QCOMPARE(s.topPhrase, 1);
  s = suggest(split("sits and nods"), clips);
  QVERIFY(s.ok);
  QCOMPARE(s.parts, QStringList({"head"}));
  QCOMPARE(clips[s.top].id, QString("h-nod"));
  // one phrase, or no clip for a phrase: no suggestion and no whole
  QVERIFY(!suggest(split("sits"), clips).ok);
  QVERIFY(rankWhole(split("sits"), clips, 5).isEmpty());
  QVERIFY(!suggest(split("swims and waves"), clips).ok);
  // the top is never the base itself
  const QList<Clip> one = {clip("c-sit-talk", "Sit and talk", {"sit", "talk"})};
  QVERIFY(!suggest(split("sits and talks"), one).ok);
}

void MotionSearchTest::twentySentences()
{
  const QList<Clip>& clips = library();
  QVERIFY(clips.size() > 500);
  const QJsonArray sentences = readJson(QStringLiteral(PINGLYMOTION_TEST_SOURCE "/motionsearch/sentences.json"))["sentences"].toArray();
  QCOMPARE(sentences.size(), 20);
  int norwegian = 0;
  for (const QJsonValue& value : sentences)
  {
    const QJsonObject s = value.toObject();
    const QString sentence = s["sentence"].toString();
    const QList<Phrase> phrases = split(sentence);
    const QJsonArray expected = s["phrases"].toArray();
    QVERIFY2(phrases.size() == expected.size(), qPrintable(sentence));
    for (int i = 0; i < phrases.size(); i++)
    {
      QCOMPARE(roleName(phrases[i].role), expected[i].toArray()[0].toString());
      QCOMPARE(phrases[i].action, expected[i].toArray()[1].toString());
    }
    if (sentence.contains(QRegularExpression("\\b(og|sitter|går|står|kneler|vinker|løper|danser)\\b"))) norwegian++;

    const QList<Hit> whole = rankWhole(phrases, clips, 3);
    const Suggestion suggestion = suggest(phrases, clips);
    if (s.contains("whole"))
    {
      QVERIFY2(!whole.isEmpty(), qPrintable(sentence));
      QCOMPARE(clips[whole[0].clip].id, s["whole"].toString());
    }
    else if (s.contains("suggest"))
    {
      QVERIFY2(whole.isEmpty(), qPrintable(sentence + ": a whole clip " + (whole.isEmpty() ? QString() : clips[whole[0].clip].id)));
      QVERIFY2(suggestion.ok, qPrintable(sentence));
      const QJsonArray e = s["suggest"].toArray();
      QCOMPARE(clips[suggestion.base].id, e[0].toString());
      QCOMPARE(clips[suggestion.top].id, e[1].toString());
      QStringList parts;
      for (const QJsonValue& part : e[2].toArray()) parts << part.toString();
      QCOMPARE(suggestion.parts, parts);
    }
    else
    {
      QVERIFY2(phrases.size() == 1, qPrintable(sentence));
      const int b = best(phrases[0], clips);
      QVERIFY2(b >= 0, qPrintable(sentence));
      QCOMPARE(clips[b].id, s["best"].toString());
    }
    // every clip the set names exists and has a clear licence (CC0): fit for examples and public tests
    QStringList named = {s["whole"].toString(), s["best"].toString()};
    for (const QJsonValue& id : s["suggest"].toArray()) if (id.isString()) named << id.toString();
    for (const QString& id : named)
    {
      if (id.isEmpty()) continue;
      const int i = indexOf(clips, id);
      QVERIFY2(i >= 0, qPrintable(id));
      QVERIFY2(clips[i].clearLicence(), qPrintable(id));
    }
  }
  QVERIFY(norwegian >= 8);
}

QTEST_GUILESS_MAIN(MotionSearchTest)
#include "tst_motionsearch.moc"
