/*
 * PinglyMotion - from a sentence to library clips (src/motionsearch.*, text to motion part 2)
 *
 * The rules of the split and the ranking on small made-up clips, then the fixed set of 20
 * sentences (tests/motionsearch/sentences.json) against the library index (library/index.json).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "motionsearch.h"
#include "facepose.h"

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
    void facesAndHands();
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

// face and hands from the sentence: set_face words and set_hand steps (the clips move no face or fingers)
void MotionSearchTest::facesAndHands()
{
  // "smiler og vinker": one phrase (the smile joins the wave), a smile and the open right hand
  QList<Phrase> p = split("smiler og vinker");
  QCOMPARE(p.size(), 1);
  QCOMPARE(p[0].action, QString("wave"));
  QCOMPARE(p[0].face, QStringList({"smile"}));
  QVERIFY(p[0].unknown.isEmpty());
  QCOMPARE(faceWords(p), QStringList({"smile"}));
  QList<HandStep> hands = handSteps(p);
  QCOMPARE(hands.size(), 1);
  QCOMPARE(hands[0].key, QString("wave"));
  QCOMPARE(hands[0].hand, QString("right"));
  QCOMPARE(hands[0].args.value("spread").toInt(), 12);

  // the other order: the smile joins the wave before it, so the sentence still has one phrase
  p = split("waves and smiles");
  QCOMPARE(p.size(), 1);
  QCOMPARE(faceWords(p), QStringList({"smile"}));

  // the body phrase keeps its own place: sits, waves with the left hand and laughs
  p = split("sitter og vinker med venstre hånd og ler");
  QCOMPARE(p.size(), 2);
  QCOMPARE(p[1].side, QString("left"));
  QCOMPARE(faceWords(p), QStringList({"big_smile"}));
  hands = handSteps(p);
  QCOMPARE(hands.size(), 1);
  QCOMPARE(hands[0].hand, QString("left"));
  QCOMPARE(hands[0].phrase, 1);

  // a mood alone is the mood; with other face words it fills only the free parts
  QCOMPARE(faceWords(split("går glad")), QStringList({"happy"}));
  QCOMPARE(faceWords(split("glad og blunker")), QStringList({"wink_right", "smile"}));
  QCOMPARE(faceWords(split("overrasket, ser til venstre")), QStringList({"look_left", "open_mouth", "wide_eyes", "brows_raised"}));
  QCOMPARE(faceWords(split("blunker med venstre øye")), QStringList({"wink_left"}));
  QCOMPARE(faceWords(split("smiles and laughs")), QStringList({"smile"}));   // one per part: the first wins
  QCOMPARE(faceWords(split("ligger og sover")), QStringList({"eyes_closed"}));
  QCOMPARE(faceWords(split("sits with closed eyes")), QStringList({"eyes_closed"}));
  QCOMPARE(faceWords(split("hever brynene")), QStringList({"brows_raised"}));
  QVERIFY(faceWords(split("sits and waves")).isEmpty());

  // hand words beat the action's hand; groups are read as whole words only
  hands = handSteps(split("står og gir tommel opp"));
  QCOMPARE(hands.size(), 1);
  QCOMPARE(hands[0].key, QString("thumbs_up"));
  QCOMPARE(hands[0].args.value("preset").toString(), QString("Thumbs Up"));
  hands = handSteps(split("klapper"));
  QCOMPARE(hands[0].hand, QString("both"));
  hands = handSteps(split("peker med venstre hånd"));
  QCOMPARE(hands[0].key, QString("point"));
  QCOMPARE(hands[0].hand, QString("left"));
  QCOMPARE(handSteps(split("slår med knyttet neve"))[0].args.value("preset").toString(), QString("Tight Grip"));
  QCOMPARE(handSteps(split("drikker"))[0].key, QString("hold"));
  QCOMPARE(handSteps(split("viser v-tegn"))[0].key, QString("victory"));
  QCOMPARE(handSteps(split("makes the okay sign"))[0].args.value("preset").toString(), QString("Okay"));
  QVERIFY(handSteps(split("sits and nods")).isEmpty());
  QVERIFY(split("løser opp")[0].face.isEmpty());   // "ser opp" is a look, not inside "løser opp"

  // one step per hand: a clap takes both hands, so a later wave gets none
  hands = handSteps(split("klapper, så vinker"));
  QCOMPARE(hands.size(), 1);
  QCOMPARE(hands[0].key, QString("clap"));

  // only a face or a hand, no action: one phrase without an action, still read
  p = split("smiler");
  QCOMPARE(p.size(), 1);
  QVERIFY(p[0].role == Role::None);
  QCOMPARE(faceWords(p), QStringList({"smile"}));

  // every face word the sentences can give is a set_face expression
  for (const char* sentence : {"smiler ler sur trutmunn gjesper roper", "sover sliten stirrer myser", "blunker hever brynene",
                               "ser til venstre", "ser til høyre", "ser opp", "ser ned", "glad", "trist", "sint", "overrasket",
                               "sint og smiler", "trist og ser ned", "overrasket og smiler"})
    for (const QString& word : faceWords(split(sentence)))
      QVERIFY2(FacePose::indexOf(word) >= 0, qPrintable(word));
}

QTEST_GUILESS_MAIN(MotionSearchTest)
#include "tst_motionsearch.moc"
