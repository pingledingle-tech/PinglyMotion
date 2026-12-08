/*
 * PinglyMotion control interface - the commands: the reference library (issue 19)
 *
 * Part of the class ControlApi (controlapi.h); controlapi.cpp has the command table, the frame, pose, key and file commands.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QBuffer>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QJsonDocument>
#include <QMutex>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <QStandardPaths>
#include <QtMath>

#include <algorithm>
#include <cmath>

#include "animation.h"
#include "animcompare.h"
#include "animcheck.h"
#include "animexport.h"
#include "animexportdialog.h"
#include "animlayer.h"
#include "animimport.h"
#include "bvh.h"
#include "bodydescribe.h"
#include "bvhnode.h"
#include "camera.h"
#include "flooropen.h"
#include "handmotion.h"
#include "jointpositions.h"
#include "librarycard.h"
#include "mathutil.h"
#include "motiondescribe.h"
#include "motionscript.h"
#include "motionsearch.h"
#include "posedescribe.h"
#include "scriptlab/rlvbehaviours.h"
#include "screenshotsheet.h"
#include "skeletonwalk.h"
#include "usersettings.h"

#include "controlapi.h"
#include "applog.h"
#include "scriptlab/lsl/control.h"
#include "scriptlab/lsl/crawl.h"
#include "scriptlab/lsl/expect.h"
#include "scriptlab/lsl/lexer.h"
#include "scriptlab/lsl/rlvworld.h"
#include "scriptlab/labfolder.h"
#include "scriptlab/labimprove.h"
#include "scriptlab/labweight.h"

// ------------------------------------------------------------ reference library (issue 19)

namespace
{
  const int REFERENCE_DEFAULT_LIMIT = 10;
  const int REFERENCE_MAX_LIMIT = 25;
  const int SENTENCE_DEFAULT_LIMIT = 5;   // hits per phrase of a sentence
  // index.json and cards.json: the bundled ones are small, but an own library of about 6000 clips
  // (PINGLYMOTION_LIBRARY_FOLDER) has a 16 MB index and a 23 MB card file; 64 MB fits about 15000 clips
  const qint64 REFERENCE_MAX_INDEX_BYTES = 64 * 1024 * 1024;
  const qint64 REFERENCE_MAX_CLIP_BYTES = 20 * 1024 * 1024;

  struct ReferenceClip
  {
    QString id, name, description, licence, credit, skeleton, file, sha256;
    QStringList tags;
    double duration = -1;   // seconds, -1 = not known
    qint64 bytes = -1;
    bool downloaded = false;
    QString folder;         // the folder "file" is relative to
  };

  QString clip(const QString& text, int length)
  {
    QString t = text.simplified();
    if (t.size() > length) t = t.left(length - 1) + QStringLiteral("…");
    return t;
  }

  QByteArray readSmallFile(const QString& path)
  {
    QFile file(path);
    if (!file.exists() || file.size() > REFERENCE_MAX_INDEX_BYTES || !file.open(QIODevice::ReadOnly)) return QByteArray();
    return file.readAll();
  }

  // the text card of a bundled clip (library/cards.json, WP-02 task E1, src/librarycard.*): the card is
  // used only when it was made from the very file the index lists (its from_sha256 is the clip's sha256),
  // so a card never describes another version of the clip
  QJsonObject cardOf(const QJsonObject& cards, const ReferenceClip& c)
  {
    if (c.downloaded || c.sha256.isEmpty()) return QJsonObject();
    const QJsonObject card = cards.value(c.id).toObject();
    return card.value("from_sha256").toString() == c.sha256 ? card : QJsonObject();
  }

  // the cards of cards.json, kept while the file is unchanged (same path, size and time): an own
  // library's card file is over 20 MB, and reading and parsing it again for every find_reference
  // took most of a search (audit 8 Dec, L4)
  QJsonObject readCards(const QString& folder)
  {
    struct Kept { QString path; qint64 size = -1; QDateTime modified; QJsonObject cards; };
    static Kept kept;
    static QMutex keptLock;
    const QMutexLocker locker(&keptLock);
    const QString path = QDir(folder).absoluteFilePath("cards.json");
    const QFileInfo info(path);
    if (!info.exists()) { kept = Kept(); return QJsonObject(); }
    if (kept.path == path && kept.size == info.size() && kept.modified == info.lastModified()) return kept.cards;
    kept.path = path;
    kept.size = info.size();
    kept.modified = info.lastModified();
    kept.cards = QJsonDocument::fromJson(readSmallFile(path)).object().value("cards").toObject();
    return kept.cards;
  }

  // the clips of library/index.json (bundled) or of downloaded_index.json (downloaded)
  void readReferenceIndex(const QString& folder, bool downloaded, QList<ReferenceClip>& clips, QStringList* vocabulary)
  {
    const QByteArray data = readSmallFile(QDir(folder).filePath(downloaded ? "downloaded_index.json" : "index.json"));
    if (data.isEmpty()) return;
    const QJsonObject root = QJsonDocument::fromJson(data).object();
    if (vocabulary)
      for (const QJsonValue& tag : root.value("tag_vocabulary").toArray()) vocabulary->append(tag.toString());
    const QJsonObject sources = root.value("sources").toObject();
    const QJsonArray list = root.value(downloaded ? "entries" : "clips").toArray();
    QList<ReferenceClip> found;
    for (const QJsonValue& value : list)
    {
      const QJsonObject entry = value.toObject();
      ReferenceClip c;
      c.id = entry.value("id").toString();
      if (c.id.isEmpty()) continue;
      c.downloaded = downloaded;
      c.folder = folder;
      c.name = entry.value("name").toString();
      c.description = entry.value("description").toString();
      c.licence = entry.value("licence").toString();
      c.credit = entry.value("credit").toString();
      c.skeleton = entry.value("skeleton").toString();
      c.file = entry.value(downloaded ? "path" : "file").toString();
      c.sha256 = entry.value("sha256").toString().toLower();
      c.bytes = entry.contains(downloaded ? "size" : "bytes") ? qint64(entry.value(downloaded ? "size" : "bytes").toDouble(-1)) : -1;
      for (const QJsonValue& tag : entry.value("tags").toArray()) c.tags << tag.toString().toLower();
      const QJsonValue duration = entry.value(downloaded ? "length_s" : "duration_s");
      if (duration.isDouble()) c.duration = duration.toDouble();
      // a bundled entry may lean on its source for the credit and licence texts
      const QJsonObject source = sources.value(entry.value("source").toString()).toObject();
      if (c.credit.isEmpty()) c.credit = source.value("credit").toString();
      if (c.licence.isEmpty()) c.licence = source.value("licence").toString();
      found << c;
    }
    if (downloaded)
      std::sort(found.begin(), found.end(), [](const ReferenceClip& a, const ReferenceClip& b) { return a.id < b.id; });
    clips << found;
  }

  // why a clip cannot be opened now; empty = it can
  QString notLoadable(const ReferenceClip& c)
  {
    if (c.skeleton != QLatin1String("sl-classic"))
      return c.downloaded ? QStringLiteral("Downloaded as the original %1 skeleton; not yet converted to the Second Life skeleton, so PinglyMotion cannot open it as it is.").arg(clip(c.skeleton, 30))
                          : QStringLiteral("Not on the Second Life skeleton.");
    if (c.file.isEmpty()) return QStringLiteral("The clip has no file.");
    return QString();
  }

  // the absolute path of a clip's file, only if it is a plain relative path that stays inside the folder
  QString clipFilePath(const ReferenceClip& c, QString& error)
  {
    const QString suffix = QFileInfo(c.file).suffix().toLower();
    const bool plain = !c.file.isEmpty() && !QDir::isAbsolutePath(c.file) && !c.file.contains('\\') && !c.file.contains(':') &&
                       !c.file.split('/').contains("..") && !c.file.split('/').contains(".") && !c.file.startsWith('/');
    if (!plain || (suffix != "bvh" && suffix != "dingle")) { error = "The index entry has no usable file path."; return QString(); }
    const QString folder = QFileInfo(c.folder).canonicalFilePath();
    const QString real = QFileInfo(QDir(c.folder).filePath(c.file)).canonicalFilePath();
    if (folder.isEmpty() || real.isEmpty() || !QFileInfo(real).isFile())
    {
      error = c.downloaded ? "The clip's file is not in the download folder (" + QDir::toNativeSeparators(c.folder) + "). Run tools/fetch_reference.py again."
                           : "The clip's file is missing from the library folder.";
      return QString();
    }
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity cs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    if (!real.startsWith(folder + "/", cs)) { error = "The clip's file is outside the library folder."; return QString(); }
    return real;
  }
}

namespace
{
  // a hit of find_reference: the same fields for a word search and a sentence
  QJsonObject referenceHit(const ReferenceClip& c, const QJsonObject& cards, bool withCard)
  {
    QJsonObject hit{{"id", c.id}, {"name", clip(c.name, 80)}, {"licence", clip(c.licence, 200)}, {"downloaded", c.downloaded}};
    QJsonArray tagList;
    for (const QString& tag : c.tags) tagList << clip(tag, 30);
    hit["tags"] = tagList;
    hit["duration_s"] = c.duration >= 0 ? QJsonValue(c.duration) : QJsonValue(QJsonValue::Null);
    const QString why = notLoadable(c);
    hit["loadable"] = why.isEmpty();
    if (!why.isEmpty()) hit["not_loadable_because"] = why;
    const QJsonObject card = cardOf(cards, c);
    if (!card.isEmpty())
    {
      hit["use"] = clip(card.value("use").toString(), 400);
      if (withCard) hit["card"] = LibraryCard::text(card);
    }
    return hit;
  }

  // find_reference with "sentence" (text to motion, part 2, src/motionsearch.*): the sentence in phrases,
  // the best loadable clips of each, a clip that has every action, and a combine_motion suggestion
  QJsonObject sentenceSearch(const QString& sentence, const QList<ReferenceClip>& clips, const QJsonObject& cards, int limit, bool withCard)
  {
    QList<MotionSearch::Clip> searchable;
    QList<int> origin;   // index into clips of each searchable clip
    for (int i = 0; i < clips.size(); i++)
    {
      const ReferenceClip& c = clips.at(i);
      if (!notLoadable(c).isEmpty()) continue;
      MotionSearch::Clip m;
      m.id = c.id;
      m.name = c.name;
      m.description = c.description;
      m.licence = c.licence;
      m.tags = c.tags;
      m.duration = c.duration;
      searchable << m;
      origin << i;
    }
    const QList<MotionSearch::Phrase> phrases = MotionSearch::split(sentence);
    QJsonArray phraseList;
    for (const MotionSearch::Phrase& p : phrases)
    {
      QJsonObject phrase{{"text", clip(p.text, 120)}, {"action", p.action}, {"role", MotionSearch::roleName(p.role)},
                         {"tags", QJsonArray::fromStringList(p.tags)}};
      if (!p.side.isEmpty()) phrase["side"] = p.side;
      QJsonArray unknown;
      for (int i = 0; i < p.unknown.size() && i < 10; i++) unknown << clip(p.unknown[i], 30);
      if (!unknown.isEmpty()) phrase["not_understood"] = unknown;
      if (!p.face.isEmpty()) phrase["face"] = QJsonArray::fromStringList(p.face);
      if (!p.hand.isEmpty()) phrase["hand"] = p.hand;
      QJsonArray hits;
      for (const MotionSearch::Hit& h : MotionSearch::rank(p, searchable, limit))
      {
        QJsonObject hit = referenceHit(clips.at(origin[h.clip]), cards, withCard);
        hit["score"] = h.score;
        hits << hit;
      }
      phrase["hits"] = hits;
      phraseList << phrase;
    }
    QJsonObject answer{{"ok", true}, {"phrases", phraseList}};
    QJsonArray whole;
    for (const MotionSearch::Hit& h : MotionSearch::rankWhole(phrases, searchable, limit))
    {
      QJsonObject hit = referenceHit(clips.at(origin[h.clip]), cards, withCard);
      hit["score"] = h.score;
      whole << hit;
    }
    answer["whole"] = whole;
    const MotionSearch::Suggestion s = MotionSearch::suggest(phrases, searchable);
    if (!whole.isEmpty())
      answer["suggestion"] = QJsonObject{{"command", "load_reference"}, {"id", whole.first().toObject().value("id")},
                                         {"why", "One clip has every action of the sentence."}};
    else if (s.ok)
      answer["suggestion"] = QJsonObject{{"command", "combine_motion"}, {"base", searchable[s.base].id}, {"top", searchable[s.top].id},
                                         {"parts", QJsonArray::fromStringList(s.parts)},
                                         {"why", QString("The body from \"%1\", the %2 from \"%3\".").arg(clip(phrases[s.basePhrase].text, 60), s.parts.join(", ").replace('_', ' '), clip(phrases[s.topPhrase].text, 60))}};
    else if (phrases.size() == 1 && MotionSearch::best(phrases[0], searchable) >= 0)
      answer["suggestion"] = QJsonObject{{"command", "load_reference"}, {"id", searchable[MotionSearch::best(phrases[0], searchable)].id},
                                         {"why", "The best clip for the only action of the sentence."}};
    // the face and the hands the sentence asks for: set_face and set_hand on frame 2, after the suggestion.
    // The library clips move no face and no fingers, so one key holds for the whole animation.
    QJsonArray extras;
    const QStringList face = MotionSearch::faceWords(phrases);
    if (!face.isEmpty())
    {
      QStringList said;
      for (const MotionSearch::Phrase& p : phrases) if (!p.face.isEmpty()) said << clip(p.text, 60);
      extras << QJsonObject{{"command", "set_face"}, {"expression", QJsonArray::fromStringList(face)}, {"frame", 2},
                            {"why", QString("The face from \"%1\".").arg(said.join("\", \""))}};
    }
    const QList<MotionSearch::HandStep> handSteps = MotionSearch::handSteps(phrases);
    for (const MotionSearch::HandStep& step : handSteps)
    {
      QJsonObject command{{"command", "set_hand"}, {"hand", step.hand}};
      for (auto it = step.args.begin(); it != step.args.end(); ++it) command[it.key()] = it.value();
      command["frame"] = 2;
      command["why"] = QString("The %1 hand from \"%2\".").arg(step.hand == QLatin1String("both") ? QString("both") : step.hand,
                                                               clip(phrases[step.phrase].text, 60));
      extras << command;
    }
    if (!extras.isEmpty()) answer["extras"] = extras;
    // a single clip opens with living hands (finger keys about 6 times a second), which would cover a set_hand key
    if (!handSteps.isEmpty() && answer.contains("suggestion") && answer["suggestion"].toObject().value("command") == QLatin1String("load_reference"))
    {
      QJsonObject suggestion = answer["suggestion"].toObject();
      suggestion["hands"] = "still";
      answer["suggestion"] = suggestion;
    }

    QStringList notes;
    bool anyAction = false;
    for (const MotionSearch::Phrase& p : phrases) if (!p.action.isEmpty()) anyAction = true;
    if (!anyAction) notes << "No action word was understood. Use plain action words (sit, walk, wave, nod; sitter, går, vinker, nikker) or search with text and tags.";
    if (!extras.isEmpty())
      notes << "extras: the face and the hands the sentence asks for. Send them after the suggestion, then check them with describe_pose (face, hands). Change the side of a hand if the clip moves the other arm.";
    if (answer.contains("suggestion") && answer["suggestion"].toObject().value("command") == QLatin1String("combine_motion"))
      notes << "The suggestion prefers clips with a clear licence (CC0, CC BY). Check the side of a one-arm part: the clip may move the other arm.";
    if (!notes.isEmpty()) answer["note"] = notes.join(" ");
    return answer;
  }
}

QString ControlApi::defaultLibraryFolder()
{
  const QString override = qEnvironmentVariable("PINGLYMOTION_LIBRARY_FOLDER");
  if (!override.isEmpty()) return QDir::cleanPath(QDir(override).absolutePath());
  const QString app = QCoreApplication::applicationDirPath();
  for (const QString& candidate : {app + "/library", app + "/../library", app + "/../../library"})
    if (QFileInfo::exists(candidate + "/index.json")) return QDir::cleanPath(candidate);
  return QDir::cleanPath(app + "/library");
}

QString ControlApi::defaultReferenceFolder()
{
  const QString override = qEnvironmentVariable("PINGLYMOTION_REFERENCE_FOLDER");
  if (!override.isEmpty()) return QDir::cleanPath(QDir(override).absolutePath());
  return QDir::cleanPath(QDir::homePath() + "/PinglyMotion-reference");
}

QJsonObject ControlApi::findReference(const QJsonObject& request)
{
  static const QStringList known = {"command", "text", "tags", "min_seconds", "max_seconds", "limit", "card", "sentence"};
  for (const QString& key : request.keys())
    if (!known.contains(key)) return fail("Unknown option \"" + clip(key, 40) + "\". Options: text, tags, min_seconds, max_seconds, limit, card, sentence.");
  const bool bySentence = request.contains("sentence");
  if (bySentence)
  {
    for (const char* key : {"text", "tags", "min_seconds", "max_seconds"})
      if (request.contains(key)) return fail(QString("\"sentence\" cannot be used with \"%1\": a sentence is searched by its own words.").arg(key));
    if (!request.value("sentence").isString() || request.value("sentence").toString().trimmed().isEmpty()) return fail("\"sentence\" must be text, for example \"sits and waves\".");
    if (request.value("sentence").toString().size() > MotionSearch::MAX_SENTENCE_CHARS)
      return fail(QString("\"sentence\" is too long (at most %1 characters).").arg(MotionSearch::MAX_SENTENCE_CHARS));
  }
  bool withCard = false;
  if (request.contains("card"))
  {
    if (!request.value("card").isBool()) return fail("\"card\" must be true or false.");
    withCard = request.value("card").toBool();
  }

  QStringList words;
  if (request.contains("text"))
  {
    if (!request.value("text").isString()) return fail("\"text\" must be text.");
    const QString text = request.value("text").toString();
    if (text.size() > 200) return fail("\"text\" is too long (at most 200 characters).");
    words = text.toLower().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
  }

  QStringList vocabulary;
  QList<ReferenceClip> clips;
  readReferenceIndex(m_libraryFolder.isEmpty() ? defaultLibraryFolder() : m_libraryFolder, false, clips, &vocabulary);
  const int bundled = clips.size();
  readReferenceIndex(m_referenceFolder.isEmpty() ? defaultReferenceFolder() : m_referenceFolder, true, clips, nullptr);
  if (clips.isEmpty()) return fail("The reference library was not found. It is the folder library next to the program (set PINGLYMOTION_LIBRARY_FOLDER to use another).");

  QStringList tags;
  if (request.contains("tags"))
  {
    const QJsonValue value = request.value("tags");
    if (!value.isArray() || value.toArray().size() > 8) return fail("\"tags\" must be a list of at most 8 words.");
    for (const QJsonValue& tag : value.toArray())
    {
      if (!tag.isString()) return fail("\"tags\" must be a list of words.");
      const QString word = tag.toString().toLower().trimmed();
      if (!vocabulary.contains(word)) return fail("Unknown tag \"" + clip(word, 30) + "\". Tags: " + vocabulary.join(", ") + ".");
      tags << word;
    }
  }

  double minSeconds = -1, maxSeconds = -1;
  for (const char* key : {"min_seconds", "max_seconds"})
  {
    if (!request.contains(key)) continue;
    const QJsonValue value = request.value(key);
    if (!value.isDouble() || value.toDouble() < 0 || value.toDouble() > 3600) return fail(QString("\"%1\" must be a number of seconds from 0 to 3600.").arg(key));
    (QString(key) == "min_seconds" ? minSeconds : maxSeconds) = value.toDouble();
  }
  if (minSeconds >= 0 && maxSeconds >= 0 && minSeconds > maxSeconds) return fail("\"min_seconds\" is larger than \"max_seconds\".");

  int limit = REFERENCE_DEFAULT_LIMIT;
  if (request.contains("limit"))
  {
    const QJsonValue value = request.value("limit");
    if (!value.isDouble() || value.toDouble() != std::floor(value.toDouble()) || value.toDouble() < 1 || value.toDouble() > REFERENCE_MAX_LIMIT)
      return fail(QString("\"limit\" must be a whole number from 1 to %1.").arg(REFERENCE_MAX_LIMIT));
    limit = value.toInt();
  }

  if (bySentence)
  {
    QJsonObject answer = sentenceSearch(request.value("sentence").toString(), clips,
                                        readCards(m_libraryFolder.isEmpty() ? defaultLibraryFolder() : m_libraryFolder),
                                        request.contains("limit") ? limit : SENTENCE_DEFAULT_LIMIT, withCard);
    answer["library_clips"] = bundled;
    answer["downloaded_clips"] = clips.size() - bundled;
    return answer;
  }

  const bool filtered = !words.isEmpty() || !tags.isEmpty() || minSeconds >= 0 || maxSeconds >= 0;
  const QJsonObject cards = readCards(m_libraryFolder.isEmpty() ? defaultLibraryFolder() : m_libraryFolder);
  QJsonArray hits;
  int matches = 0;
  for (int i = 0; i < clips.size(); i++)
  {
    const ReferenceClip& c = clips.at(i);
    // a search word matches the start of a word in the id, name, description or tags ("sit" finds "sitting", not "position")
    const QStringList haystack = (c.id + " " + c.name + " " + c.description + " " + c.tags.join(" ")).toLower().split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts);
    bool match = true;
    for (const QString& word : words)
    {
      bool inside = false;
      for (const QString& have : haystack) if (have.startsWith(word)) { inside = true; break; }
      if (!inside) { match = false; break; }
    }
    for (const QString& tag : tags) if (!c.tags.contains(tag)) { match = false; break; }
    if (minSeconds >= 0 && !(c.duration >= minSeconds)) match = false;
    if (maxSeconds >= 0 && !(c.duration >= 0 && c.duration <= maxSeconds)) match = false;
    if (!match) continue;
    matches++;
    if (hits.size() >= limit) continue;
    const QJsonObject hit = referenceHit(c, cards, withCard);
    hits << hit;
  }

  QJsonObject answer = ok();
  answer["hits"] = hits;
  answer["matches"] = matches;
  answer["library_clips"] = bundled;
  answer["downloaded_clips"] = clips.size() - bundled;
  if (matches > hits.size()) answer["note"] = QString("%1 more match; narrow the search or raise limit.").arg(matches - hits.size());
  if (hits.isEmpty() || !filtered) answer["tags"] = QJsonArray::fromStringList(vocabulary);
  return answer;
}

ControlApi::ReferenceData ControlApi::readReferenceClip(const QString& id)
{
  ReferenceData out;
  QList<ReferenceClip> clips;
  readReferenceIndex(m_libraryFolder.isEmpty() ? defaultLibraryFolder() : m_libraryFolder, false, clips, nullptr);
  readReferenceIndex(m_referenceFolder.isEmpty() ? defaultReferenceFolder() : m_referenceFolder, true, clips, nullptr);
  const ReferenceClip* found = nullptr;
  for (const ReferenceClip& c : clips) if (c.id == id) { found = &c; break; }
  if (!found) { out.error = "No reference clip with the id \"" + clip(id, 60) + "\". Use find_reference to see the ids."; return out; }

  const QString why = notLoadable(*found);
  if (!why.isEmpty()) { out.error = "Cannot open " + found->id + ": " + why; return out; }
  QString error;
  const QString file = clipFilePath(*found, error);
  if (file.isEmpty()) { out.error = error; return out; }

  // the file must be what the index says (size and SHA-256), so a swapped file is never opened.
  // The bytes are read once and the same bytes are parsed, so the file cannot change between the
  // check and the open. The index sits in the same user-writable folder, so this catches damage,
  // not tampering: the library is trusted like any file the user opens.
  QFile input(file);
  if (input.size() > REFERENCE_MAX_CLIP_BYTES || !input.open(QIODevice::ReadOnly)) { out.error = "The clip's file could not be read."; return out; }
  const QByteArray data = input.read(REFERENCE_MAX_CLIP_BYTES + 1);
  const bool readOk = input.error() == QFileDevice::NoError;
  input.close();
  if (!readOk || data.size() > REFERENCE_MAX_CLIP_BYTES) { out.error = "The clip's file could not be read."; return out; }
  auto matchesIndex = [found](const QByteArray& bytes) {
    const QByteArray sha256 = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    return !found->sha256.isEmpty() && QString::fromLatin1(sha256) == found->sha256 &&
           (found->bytes < 0 || bytes.size() == found->bytes);
  };
  // A Windows checkout with core.autocrlf (git's default there, and the release build's Windows
  // runner) gives every clip CRLF line ends, which changes its size and SHA-256, so every clip was
  // refused (WP-02, task A3). .gitattributes keeps library/ byte for byte from now on; a clip that
  // still has CRLF ends is accepted only when, with every CRLF turned back into LF, it is exactly the
  // file the index names, and those LF bytes are what is opened.
  QByteArray checked = data;
  if (!matchesIndex(checked) && data.contains("\r\n"))
  {
    QByteArray lf = data;
    lf.replace("\r\n", "\n");
    if (matchesIndex(lf)) checked = lf;
  }
  if (!matchesIndex(checked))
  {
    out.error = "The clip's file does not match the library index (changed or damaged), so it was not opened.";
    return out;
  }

  out.bytes = checked;
  out.file = file;
  out.id = found->id;
  out.name = clip(found->name, 80);
  out.licence = clip(found->licence, 200);
  out.credit = clip(found->credit, 400);
  out.tags = found->tags;
  const QJsonObject card = cardOf(readCards(found->folder), *found);
  if (!card.isEmpty()) out.card = LibraryCard::text(card);
  return out;
}

QJsonObject ControlApi::loadReference(const QJsonObject& request)
{
  static const QStringList known = {"command", "id", "hands"};
  for (const QString& key : request.keys())
    if (!known.contains(key)) return fail("Unknown option \"" + clip(key, 40) + "\". The options are id and hands.");
  if (!request.value("id").isString() || request.value("id").toString().isEmpty()) return fail("Missing \"id\" (an id from find_reference).");
  // hands: "living" (the default) gives both hands finger motion made from the clip (src/handmotion.h);
  // "still" opens the clip as it is in the file, with the fingers at rest
  bool living = true;
  if (request.contains("hands"))
  {
    const QJsonValue hands = request.value("hands");
    if (hands == QJsonValue(QStringLiteral("still"))) living = false;
    else if (hands != QJsonValue(QStringLiteral("living"))) return fail("\"hands\" must be \"living\" (the default: the fingers move) or \"still\" (the fingers stay at rest).");
  }
  const ReferenceData clipData = readReferenceClip(request.value("id").toString());
  if (!clipData.ok()) return fail(clipData.error);

  if (m_host->unsavedChanges()) return fail("There are unsaved changes. Save with save_file first, or ask the user to save or close them in PinglyMotion.");
  if (const ControlResult opened = m_host->openFileData(clipData.file, clipData.bytes); !opened.ok()) return fail(opened.error);

  // living hands: only when the clip has no finger motion of its own. The opened clip counts as
  // unchanged (nothing to save), and Undo starts after the hands, because its history starts once
  // the code that opened the file is done.
  QJsonObject handsAnswer{{"fingers", "still"}};
  if (Animation* anim = m_host->animation(); anim && living && !HandMotion::hasFingerMotion(anim))
  {
    const HandMotion::Mood mood = HandMotion::moodOf(clipData.tags);
    const HandMotion::Result made = HandMotion::apply(anim, mood, HandMotion::seedOf(clipData.id));
    if (made.ok())
    {
      anim->setDirty(false);
      m_host->refresh();
      handsAnswer = QJsonObject{{"fingers", "living"}, {"mood", HandMotion::moodName(mood)}, {"key_frames", made.frames}};
    }
  }
  else if (anim && HandMotion::hasFingerMotion(anim)) handsAnswer = QJsonObject{{"fingers", "from the file"}};

  QJsonObject answer = state(QJsonObject());
  answer["reference"] = QJsonObject{{"id", clipData.id}, {"name", clipData.name}, {"licence", clipData.licence}, {"credit", clipData.credit}};
  answer["hands"] = handsAnswer;
  if (!clipData.card.isEmpty()) answer["card"] = clipData.card;
  answer["note"] = "Opened from the read-only reference library. Edit from frame 2 and save with save_file under a new name; keep the credit if you pass the animation on.";
  return answer;
}
