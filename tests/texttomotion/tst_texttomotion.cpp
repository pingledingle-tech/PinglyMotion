/*
 * PinglyMotion - text to motion, part 3: the recipe on the fixed set of 20 sentences
 *
 * The recipe of docs/ASSISTANT_GUIDE.md ("A draft from a sentence"), done the way an AI client does it
 * with the control commands, but in one program: find_reference with the sentence (MotionSearch), then
 * load_reference with a whole clip or combine_motion with the suggestion (MotionCombine: the length of
 * the longer clip, foot lock when the base keeps its feet on the floor, a start pose), then
 * check_animation (AnimCheck). Every sentence gives two variants: the suggestion, and the same with the
 * next best clip for the top (or for the only clip). Both must pass check_animation with no error.
 * Only CC0 clips of the library are used (tests/motionsearch checks that).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "animation.h"
#include "animcheck.h"
#include "animfile.h"
#include "bvh.h"
#include "motioncombine.h"
#include "motionsearch.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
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

  const QJsonObject& index()
  {
    static const QJsonObject i = readJson(QStringLiteral(PINGLYMOTION_LIBRARY "/index.json"));
    return i;
  }

  AnimFile::Animation clipAnimation(const QString& id)
  {
    for (const QJsonValue& v : index()["clips"].toArray())
    {
      if (v.toObject()["id"].toString() != id) continue;
      QFile file(QStringLiteral(PINGLYMOTION_LIBRARY "/") + v.toObject()["file"].toString());
      if (!file.open(QIODevice::ReadOnly)) qFatal("cannot open the clip %s", qPrintable(id));
      const AnimFile::Result r = AnimFile::parseBvh(file.readAll());
      if (!r.ok()) qFatal("the clip %s does not parse", qPrintable(id));
      return *r.animation;
    }
    qFatal("no clip %s", qPrintable(id));
    return AnimFile::Animation();
  }

  // the next best clip for the phrase with a clear licence, other than these
  int nextBest(const Phrase& phrase, const QList<Clip>& clips, const QList<int>& except)
  {
    for (const Hit& h : rank(phrase, clips, int(clips.size())))
      if (!except.contains(h.clip) && clips[h.clip].clearLicence()) return h.clip;
    return -1;
  }

  // the base keeps its feet on the floor: foot lock helps; a walk, run or dance moves them
  bool feetStay(const Phrase& phrase)
  {
    static const QStringList moving = {"walk", "run", "dance", "jump", "swim", "climb", "fall", "crawl"};
    return !moving.contains(phrase.action);
  }

  const QList<Clip>& libraryClips()
  {
    static const QList<Clip> c = clipsFromIndex(index());
    return c;
  }

  const QJsonArray& sentences()
  {
    static const QJsonArray s = readJson(QStringLiteral(PINGLYMOTION_TEST_SOURCE "/motionsearch/sentences.json"))["sentences"].toArray();
    return s;
  }

  // two variants of the draft: the suggestion, then another clip for the top, else for the base;
  // when the library has no other clip, the same clips as a loop (loop seam on)
  struct Variant { int base = -1, top = -1; bool loop = false; };

  // the two variants for one sentence; empty when the sentence finds nothing at all
  QList<Variant> variantsFor(const QList<Phrase>& phrases, const QList<Clip>& clips, const Suggestion& s)
  {
    QList<Variant> variants;
    const QList<Hit> whole = rankWhole(phrases, clips, 2);
    if (!whole.isEmpty())
    {
      variants << Variant{whole[0].clip, -1, false};
      if (whole.size() > 1) variants << Variant{whole[1].clip, -1, false};
      else if (s.ok) variants << Variant{s.base, s.top, false};
      else variants << Variant{whole[0].clip, -1, true};
    }
    else if (s.ok)
    {
      variants << Variant{s.base, s.top, false};
      const int otherTop = nextBest(phrases[s.topPhrase], clips, {s.base, s.top});
      const int otherBase = nextBest(phrases[s.basePhrase], clips, {s.base, s.top});
      if (otherTop >= 0) variants << Variant{s.base, otherTop, false};
      else if (otherBase >= 0) variants << Variant{otherBase, s.top, false};
      else variants << Variant{s.base, s.top, true};
    }
    else if (phrases.size() == 1)
    {
      const int first = best(phrases[0], clips);
      if (first < 0) return variants;
      const int other = nextBest(phrases[0], clips, {first});
      variants << Variant{first, -1, false} << (other >= 0 ? Variant{other, -1, false} : Variant{first, -1, true});
    }
    return variants;
  }
}

class TextToMotionTest : public QObject
{
  Q_OBJECT

  private slots:
    void twentySentencesGiveTwoVariants();
    void draftsPass_data();
    void draftsPass();

  private:
    // writes the draft as a BVH file, opens it like the program and runs check_animation; the error count
    int errorsOf(const AnimFile::Animation& draft, const QString& name, QString& summary);
    QTemporaryDir m_dir;
};

int TextToMotionTest::errorsOf(const AnimFile::Animation& draft, const QString& name, QString& summary)
{
  const QString path = m_dir.filePath(name + ".bvh");
  QFile out(path);
  if (!out.open(QIODevice::WriteOnly)) return -1;
  out.write(AnimFile::write(draft));
  out.close();
  BVH bvh;
  Animation animation(&bvh, path);
  const QJsonObject result = AnimCheck::check(&animation);
  summary = result["summary"].toString();
  if (!result["ok"].toBool()) return -1;
  return result["errors"].toInt();
}

// every sentence gives two different variants, and most sentences need two clips put together;
// only the choice of clips, so it is quick (the drafts themselves are checked one sentence at a time below)
void TextToMotionTest::twentySentencesGiveTwoVariants()
{
  const QList<Clip>& clips = libraryClips();
  QCOMPARE(sentences().size(), 20);
  int combined = 0;
  for (const QJsonValue& v : sentences())
  {
    const QString sentence = v.toObject()["sentence"].toString();
    const QList<Phrase> phrases = split(sentence);
    const QList<Variant> variants = variantsFor(phrases, clips, suggest(phrases, clips));
    QVERIFY2(variants.size() == 2, qPrintable(sentence));
    QVERIFY2(variants[0].base != variants[1].base || variants[0].top != variants[1].top || variants[0].loop != variants[1].loop, qPrintable(sentence));
    for (const Variant& variant : variants)
      if (variant.top >= 0) combined++;
  }
  QVERIFY(combined >= 24);   // most sentences need two clips put together
}

// one row per sentence, so a slow machine (the sanitizer build) never meets the time limit of one test
// function: all 40 drafts in one function took about 200 of the 300 seconds there and timed out twice
void TextToMotionTest::draftsPass_data()
{
  QTest::addColumn<int>("n");
  for (int n = 0; n < sentences().size(); n++)
    QTest::newRow(qPrintable(sentences()[n].toObject()["sentence"].toString())) << n;
}

void TextToMotionTest::draftsPass()
{
  QFETCH(int, n);
  QVERIFY(m_dir.isValid());
  const QList<Clip>& clips = libraryClips();
  const QString sentence = sentences()[n].toObject()["sentence"].toString();
  const QList<Phrase> phrases = split(sentence);
  const Suggestion s = suggest(phrases, clips);
  const QList<Variant> variants = variantsFor(phrases, clips, s);
  QCOMPARE(variants.size(), 2);

  for (int v = 0; v < variants.size(); v++)
  {
    const Variant& variant = variants[v];
    AnimFile::Animation draft;
    if (variant.top < 0 && !variant.loop) draft = clipAnimation(clips[variant.base].id);   // load_reference: the clip as it is
    else if (variant.top < 0)
    {
      // the clip made into a loop: combine_motion of the clip with itself and loop_seam
      MotionCombine::Options options;
      options.loopSeam = true;
      const AnimFile::Animation clip = clipAnimation(clips[variant.base].id);
      const MotionCombine::Result r = MotionCombine::combine(clip, clip, options);
      QVERIFY2(r.ok(), qPrintable(sentence + ": " + r.error));
      draft = *r.animation;
    }
    else
    {
      MotionCombine::Options options;
      options.parts.clear();
      for (const QString& part : s.parts) options.parts << *MotionCombine::partFromName(part);
      options.length = MotionCombine::Length::Longest;
      options.footLock = feetStay(phrases[s.basePhrase]);
      options.loopSeam = variant.loop || !feetStay(phrases[s.basePhrase]);   // a walk or dance is played as a loop
      const MotionCombine::Result r = MotionCombine::combine(clipAnimation(clips[variant.base].id), clipAnimation(clips[variant.top].id), options);
      QVERIFY2(r.ok(), qPrintable(sentence + ": " + r.error));
      draft = *r.animation;
    }
    QString summary;
    const int errors = errorsOf(draft, QString("draft_%1_%2").arg(n).arg(v + 1), summary);
    QVERIFY2(errors == 0, qPrintable(QString("%1, variant %2 (%3%4): %5").arg(sentence).arg(v + 1).arg(clips[variant.base].id,
                                     variant.top >= 0 ? " + " + clips[variant.top].id : QString(), summary)));
    qInfo("%s, variant %d: %s%s%s: %s", qPrintable(sentence), v + 1, qPrintable(clips[variant.base].id),
          qPrintable(variant.top >= 0 ? " + " + clips[variant.top].id : QString()), variant.loop ? " (loop)" : "", qPrintable(summary));
  }
}

QTEST_MAIN(TextToMotionTest)
#include "tst_texttomotion.moc"
