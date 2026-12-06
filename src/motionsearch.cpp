/*
 * PinglyMotion - from a sentence to library clips (text to motion, part 2)
 *
 * See motionsearch.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "motionsearch.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

#include <algorithm>

namespace MotionSearch
{
namespace
{
  // One word list entry. forms: the words that name it in English and Norwegian, space separated.
  // tag: the library tag it stands for (may be empty); words: English words a clip's name or
  // description has for it. An action needs its tag on the clip (and one of its words, when needWord),
  // or one of its words when it has no tag.
  struct Entry
  {
    const char* key;
    Role role;          // None: a mood, place or speed that adds to the phrase's action
    const char* tag;
    const char* words;
    bool needWord;
    const char* forms;
  };

  const Entry ENTRIES[] = {
    // the whole body
    {"sit", Role::Body, "sit", "sit", false, "sit sits sitting sat seated sitter sitte satt sittende"},
    {"stand", Role::Body, "stand", "stand", false, "stand stands standing står stå stod stående"},
    {"walk", Role::Body, "walk", "walk", false, "walk walks walking walked stroll går gå gikk gående spaserer spasere vandrer"},
    {"run", Role::Body, "run", "run jog sprint", false, "run runs running ran jog jogs jogging sprint sprints løper løpe løp jogger jogge springer"},
    {"kneel", Role::Body, "kneel", "kneel", false, "kneel kneels kneeling knelt kneler knele knelende"},
    {"lie", Role::Body, "lie", "lie lying sleep", false, "lie lies lying lay sleep sleeps sleeping ligger ligge lå sover sove"},
    {"crouch", Role::Body, "crouch", "crouch", false, "crouch crouches crouching squat squats huker huke"},
    {"crawl", Role::Body, "", "crawl", false, "crawl crawls crawling krabber krabbe kryper krype"},
    {"dance", Role::Body, "dance", "dance", false, "dance dances dancing danser danse dans"},
    {"jump", Role::Body, "jump", "jump", false, "jump jumps jumping hop hops hopper hoppe"},
    {"swim", Role::Body, "swim", "swim", false, "swim swims swimming svømmer svømme"},
    {"climb", Role::Body, "climb", "climb", false, "climb climbs climbing klatrer klatre"},
    {"fall", Role::Body, "fall", "fall", false, "fall falls falling faller falle"},
    {"pray", Role::Body, "", "pray", false, "pray prays praying ber be"},
    {"meditate", Role::Body, "", "meditate", false, "meditate meditates meditating mediterer meditere"},
    // the arms
    {"wave", Role::Arms, "wave", "wave greet", false, "wave waves waving waved greet greets greeting hello hi vinker vinke vinket hilser hilse"},
    {"clap", Role::Arms, "", "clap", false, "clap claps clapping klapper klappe applauderer"},
    {"talk", Role::Arms, "talk", "talk", false, "talk talks talking chat chats chatting snakker snakke prater prate"},
    {"phone", Role::Arms, "talk", "phone", true, "phone phones telefon telefonen ringer ringe"},
    {"drink", Role::Arms, "drink", "drink eat", false, "drink drinks drinking eat eats eating drikker drikke spiser spise"},
    {"write", Role::Arms, "", "write", false, "write writes writing skriver skrive"},
    {"point", Role::Arms, "gesture", "point", true, "point points pointing peker peke"},
    {"foldarms", Role::Arms, "", "fold", false, "foldarms"},
    {"punch", Role::Arms, "fight", "punch jab", true, "punch punches punching jab slår slå bokser bokse"},
    {"knock", Role::Arms, "", "knock", false, "knock knocks knocking banker banke"},
    {"sing", Role::Arms, "", "sing", false, "sing sings singing synger synge"},
    {"drum", Role::Arms, "", "drum", false, "drum drums drumming tromme trommer"},
    {"guitar", Role::Arms, "", "guitar", false, "guitar gitar"},
    // the head
    {"nod", Role::Head, "", "nod", false, "nod nods nodding nikker nikke"},
    // moods, places and speeds: they add to the action of their phrase
    {"happy", Role::None, "happy", "happy", false, "happy happily glad glade blid lykkelig"},
    {"sad", Role::None, "sad", "sad cry", false, "sad sadly crying cries trist triste gråter gråte"},
    {"angry", Role::None, "angry", "angry", false, "angry angrily sint sinte"},
    {"calm", Role::None, "calm", "relaxed calm", false, "calm calmly relaxed rolig rolige avslappet"},
    {"tired", Role::None, "", "tired hunched", false, "tired sliten slitne trøtt"},
    {"drunk", Role::None, "", "drunk", false, "drunk full beruset"},
    {"slow", Role::None, "slow", "slow", false, "slow slowly sakte langsomt langsom"},
    {"fast", Role::None, "fast", "fast sprint", false, "fast quickly quick fort rask raskt"},
    {"ground", Role::None, "floor", "ground floor", false, "ground floor bakken gulvet gulv bakke"},
    {"chair", Role::None, "", "chair stool", false, "chair stool stol stolen krakk"},
    {"backwards", Role::None, "backwards", "backwards", false, "backwards baklengs bakover"},
  };

  // fixed word groups that mean one entry, read before the words ("på kne" is kneeling)
  const struct { const char* group; const char* form; } GROUPS[] = {
    {"på kne", "kneler"}, {"på huk", "huker"}, {"armene i kors", "foldarms"}, {"armer i kors", "foldarms"},
    {"arms folded", "foldarms"}, {"folded arms", "foldarms"}, {"folds the arms", "foldarms"}, {"fold arms", "foldarms"},
    {"sits down", "sit"}, {"sitter ned", "sit"},
    // face and hands (FACE_WORDS, HAND_WORDS)
    {"tommel opp", "thumbsup"}, {"tommelen opp", "thumbsup"}, {"thumbs up", "thumbsup"}, {"thumb up", "thumbsup"},
    {"ok-tegn", "okaysign"}, {"ok sign", "okaysign"}, {"okay sign", "okaysign"},
    {"v-tegn", "victory"}, {"peace sign", "victory"}, {"fredstegn", "victory"},
    {"lukkede øyne", "eyesclosed"}, {"lukker øynene", "eyesclosed"}, {"closed eyes", "eyesclosed"}, {"eyes closed", "eyesclosed"},
    {"closes the eyes", "eyesclosed"}, {"closes her eyes", "eyesclosed"}, {"closes his eyes", "eyesclosed"},
    {"hever brynene", "browsup"}, {"løfter brynene", "browsup"}, {"hever øyenbrynene", "browsup"}, {"løfter øyenbrynene", "browsup"},
    {"raises the eyebrows", "browsup"}, {"raises the brows", "browsup"}, {"raised eyebrows", "browsup"}, {"raises eyebrows", "browsup"},
    {"ser til venstre", "lookleft"}, {"ser mot venstre", "lookleft"}, {"looks to the left", "lookleft"}, {"looks left", "lookleft"},
    {"ser til høyre", "lookright"}, {"ser mot høyre", "lookright"}, {"looks to the right", "lookright"}, {"looks right", "lookright"},
    {"ser opp", "lookup"}, {"looks up", "lookup"}, {"ser ned", "lookdown"}, {"looks down", "lookdown"},
  };

  // face words: the set_face expression (or "wink", or a mood) and the words that name it, space separated.
  // part: mouth, eyes, brows, look, or mood (a mood sets mouth, eyes and brows at once)
  const struct { const char* key; const char* part; const char* forms; } FACE_WORDS[] = {
    {"smile", "mouth", "smile smiles smiling smiled smiler smile smilte smilende"},
    {"big_smile", "mouth", "laugh laughs laughing laughed grin grins grinning ler lo flirer flire gliser glise"},
    {"frown", "mouth", "frown frowns frowning sur furten"},
    {"pout", "mouth", "pout pouts pouting trutmunn"},
    {"open_mouth", "mouth", "yawn yawns yawning gasp gasps gasping gjesper gjespe gisper"},
    {"shout", "mouth", "shout shouts shouting yell yells yelling scream screams screaming roper ropte skriker skrike skrek brøler brøle"},
    {"eyes_closed", "eyes", "eyesclosed sleep sleeps sleeping asleep sover sove sovende"},
    {"half_closed", "eyes", "tired sleepy drowsy sliten slitne trøtt trøtte søvnig"},
    {"wide_eyes", "eyes", "stare stares staring stirrer stirre"},
    {"squint", "eyes", "squint squints squinting myser myse"},
    {"wink", "eyes", "wink winks winking winked blunker blunke blunket"},
    {"brows_raised", "brows", "browsup"},
    {"look_left", "look", "lookleft"},
    {"look_right", "look", "lookright"},
    {"look_up", "look", "lookup"},
    {"look_down", "look", "lookdown"},
    {"happy", "mood", "happy happily cheerful glad glade blid blide lykkelig fornøyd"},
    {"sad", "mood", "sad sadly cry cries crying trist triste gråter gråte"},
    {"angry", "mood", "angry angrily furious sint sinte rasende"},
    {"surprised", "mood", "surprised shocked astonished amazed overrasket forbauset sjokkert"},
  };

  // the parts of the face a mood gives when other face words already set some parts
  // (the mood's own eyes, as "smiling eyes", have no word of their own)
  const struct { const char* mood; const char* mouth; const char* eyes; const char* brows; } MOOD_PARTS[] = {
    {"happy", "smile", "", ""},
    {"sad", "frown", "", "sad_brows"},
    {"angry", "", "squint", "angry_brows"},
    {"surprised", "open_mouth", "wide_eyes", "brows_raised"},
  };

  // hand words: the set_hand words (JSON), the hand it is usually done with, the words that name it and
  // the actions (ENTRIES keys) that give it. The words are the measured recipes of the finger guide
  // (docs/ASSISTANT_GUIDE.md, "Finger guide"); the open waving hand is recipe 4 a little less spread.
  const struct { const char* key; const char* hand; const char* args; const char* forms; const char* actions; } HAND_WORDS[] = {
    {"wave", "right", R"({"bend":5,"spread":12})", "", "wave"},
    {"clap", "both", R"({"bend":0,"spread":-12})", "", "clap"},
    {"point", "right", R"({"preset":"Pointing"})", "", "point"},
    {"thumbs_up", "right", R"({"preset":"Thumbs Up"})", "thumbsup", ""},
    {"fist", "both", R"({"preset":"Tight Grip"})", "fist fists neve neven nevene clench clenches clenched knytter knyttet", "punch"},
    {"okay", "right", R"({"preset":"Okay"})", "okaysign", ""},
    {"horns", "right", R"({"preset":"Horns"})", "horns djevelhorn", ""},
    {"victory", "right", R"({"bend":{"index":0,"middle":0,"ring":90,"pinky":90},"thumb":"across","spread":18})", "victory peace", ""},
    {"hold", "right", R"({"bend":45,"thumb":"close"})", "hold holds holding holder holde", "drink phone"},
  };

  bool hasForm(const char* forms, const QString& word)
  {
    return QString::fromUtf8(forms).split(' ', Qt::SkipEmptyParts).contains(word);
  }

  const char* faceKeyFor(const QString& word)
  {
    for (const auto& f : FACE_WORDS) if (hasForm(f.forms, word)) return f.key;
    return nullptr;
  }

  QString facePart(const QString& key)
  {
    for (const auto& f : FACE_WORDS) if (key == QLatin1String(f.key)) return QString::fromLatin1(f.part);
    return QString();
  }

  const char* handKeyFor(const QString& word)
  {
    for (const auto& h : HAND_WORDS) if (hasForm(h.forms, word)) return h.key;
    return nullptr;
  }

  // small words that are not reported as not understood
  const QStringList& smallWords()
  {
    static const QStringList words = QString(
      "a an the with his her their its one both hand hands arm arms right left on in at to of up down while "
      "en ei et den det de med sin sitt sine hans hennes hånd hånden hender hendene arm armen armene høyre venstre "
      "på i til av opp ned og and så then mens someone somebody person avatar he she they han hun hen noen er is are "
      "eye eyes øye øyet øynene face ansikt ansiktet finger fingers fingrene").split(' ');
    return words;
  }

  const Entry* entryFor(const QString& word)
  {
    for (const Entry& e : ENTRIES)
      if (QString::fromUtf8(e.forms).split(' ').contains(word)) return &e;
    return nullptr;
  }

  QStringList textWords(const Clip& clip)
  {
    return (clip.id + " " + clip.name + " " + clip.description).toLower().split(QRegularExpression("[^a-z0-9]+"), Qt::SkipEmptyParts);
  }

  bool hasWord(const QStringList& haystack, const QStringList& words)
  {
    for (const QString& w : words)
      for (const QString& have : haystack)
        if (have.startsWith(w)) return true;
    return false;
  }

  const Entry* entryByKey(const QString& key)
  {
    for (const Entry& e : ENTRIES)
      if (key == QLatin1String(e.key)) return &e;
    return nullptr;
  }

  // the clip has this action (its tag, and a word when the entry needs one; or a word when it has no tag)
  bool hasAction(const Entry& e, const Clip& clip, const QStringList& haystack)
  {
    const QStringList words = QString::fromLatin1(e.words).split(' ', Qt::SkipEmptyParts);
    const QString tag = QString::fromLatin1(e.tag);
    if (!tag.isEmpty() && clip.tags.contains(tag)) return !e.needWord || hasWord(haystack, words);
    return !e.needWord && hasWord(haystack, words);
  }

  // library tags that name an action (a clip that has one the phrase does not ask for is less fitting)
  const QStringList& actionTags()
  {
    static const QStringList tags = [] {
      QStringList out;
      for (const Entry& e : ENTRIES)
        if (e.role != Role::None && *e.tag && !out.contains(QString::fromLatin1(e.tag))) out << QString::fromLatin1(e.tag);
      out << "gesture" << "work" << "music" << "emote";
      return out;
    }();
    return tags;
  }

  QList<Hit> sorted(QList<Hit> hits, const QList<Clip>& clips, int limit)
  {
    std::stable_sort(hits.begin(), hits.end(), [&clips](const Hit& a, const Hit& b) {
      if (a.score != b.score) return a.score > b.score;
      const bool ca = clips[a.clip].clearLicence(), cb = clips[b.clip].clearLicence();
      if (ca != cb) return ca;
      return a.clip < b.clip;
    });
    if (hits.size() > limit) hits.resize(std::max(0, limit));
    return hits;
  }
}

QString roleName(Role role)
{
  switch (role)
  {
    case Role::Body: return "body";
    case Role::Arms: return "arms";
    case Role::Head: return "head";
    case Role::None: return "none";
  }
  return "none";
}

bool Clip::clearLicence() const
{
  return !licence.trimmed().startsWith(QLatin1String("CMU"), Qt::CaseInsensitive) && !licence.contains(QLatin1String("UNCERTAIN"));
}

QList<Phrase> split(const QString& sentence)
{
  QString text = sentence.left(MAX_SENTENCE_CHARS).toLower().simplified();
  // whole words only: "ser opp" is a look, but not inside "løser opp"
  for (const auto& g : GROUPS)
    text.replace(QRegularExpression("(?<![\\p{L}\\p{N}])" + QRegularExpression::escape(QString::fromUtf8(g.group)) + "(?![\\p{L}\\p{N}])",
                                    QRegularExpression::UseUnicodePropertiesOption),
                 QString::fromUtf8(g.form));
  // phrases end at and, og, while, mens, then, så, commas and the like
  const QStringList pieces = text.split(QRegularExpression("\\s*(?:[,;+&]|\\band\\b|\\bog\\b|\\bwhile\\b|\\bmens\\b|\\bthen\\b|\\bså\\b|\\bsamtidig som\\b)\\s*",
                                                             QRegularExpression::UseUnicodePropertiesOption),
                                        Qt::SkipEmptyParts);
  QList<Phrase> phrases;
  Phrase pending;   // moods and places before the first action ("a slow, tired walk")
  for (const QString& piece : pieces)
  {
    Phrase p;
    p.text = piece.simplified();
    const QStringList words = p.text.split(QRegularExpression("[^\\p{L}\\p{N}]+", QRegularExpression::UseUnicodePropertiesOption), Qt::SkipEmptyParts);
    QStringList modifiers;
    for (const QString& w : words)
    {
      if (w == QLatin1String("left") || w == QStringLiteral("venstre")) { p.side = "left"; continue; }
      if (w == QLatin1String("right") || w == QStringLiteral("høyre")) { p.side = "right"; continue; }
      // face and hand words are read beside the word list ("glad" is a mood for the clip and a happy face)
      const char* faceKey = faceKeyFor(w);
      if (faceKey && !p.face.contains(QLatin1String(faceKey))) p.face << QString::fromLatin1(faceKey);
      const char* handKey = handKeyFor(w);
      if (handKey && p.hand.isEmpty()) p.hand = QString::fromLatin1(handKey);
      const Entry* e = entryFor(w);
      if (!e)
      {
        if (!faceKey && !handKey && !smallWords().contains(w) && !p.unknown.contains(w)) p.unknown << w;
        continue;
      }
      if (e->role == Role::None) { if (!modifiers.contains(e->key)) modifiers << e->key; }
      else if (p.action.isEmpty()) { p.action = e->key; p.role = e->role; }
      else if (!modifiers.contains(e->key)) modifiers << e->key;   // a second action in one phrase: it only helps the ranking
    }
    if (p.text.isEmpty()) continue;
    auto add = [&p](const Entry* e) {
      if (!e) return;
      if (*e->tag && !p.tags.contains(QString::fromLatin1(e->tag))) p.tags << QString::fromLatin1(e->tag);
      for (const QString& w : QString::fromLatin1(e->words).split(' ', Qt::SkipEmptyParts))
        if (!p.words.contains(w)) p.words << w;
    };
    add(entryByKey(p.action));
    for (const QString& m : modifiers) add(entryByKey(m));
    // a phrase with only a mood, a place, a face or a hand belongs to the phrase before it ("sits, happy", "waves and smiles")
    auto addFaceAndHand = [](Phrase& to, const Phrase& from) {
      for (const QString& f : from.face) if (!to.face.contains(f)) to.face << f;
      if (to.hand.isEmpty()) to.hand = from.hand;
    };
    if (p.action.isEmpty() && !phrases.isEmpty() && (!modifiers.isEmpty() || !p.face.isEmpty() || !p.hand.isEmpty()))
    {
      Phrase& last = phrases.last();
      addFaceAndHand(last, p);
      last.text += ", " + p.text;
      for (const QString& t : p.tags) if (!last.tags.contains(t)) last.tags << t;
      for (const QString& w : p.words) if (!last.words.contains(w)) last.words << w;
      if (last.side.isEmpty()) last.side = p.side;
      last.unknown << p.unknown;
      continue;
    }
    if (p.action.isEmpty() && phrases.isEmpty())
    {
      pending.text += (pending.text.isEmpty() ? "" : ", ") + p.text;
      for (const QString& t : p.tags) if (!pending.tags.contains(t)) pending.tags << t;
      for (const QString& w : p.words) if (!pending.words.contains(w)) pending.words << w;
      if (pending.side.isEmpty()) pending.side = p.side;
      pending.unknown << p.unknown;
      addFaceAndHand(pending, p);
      continue;
    }
    if (phrases.isEmpty() && !pending.text.isEmpty())
    {
      p.text = pending.text + ", " + p.text;
      for (const QString& t : pending.tags) if (!p.tags.contains(t)) p.tags << t;
      for (const QString& w : pending.words) if (!p.words.contains(w)) p.words << w;
      if (p.side.isEmpty()) p.side = pending.side;
      p.unknown = pending.unknown + p.unknown;
      QStringList face = pending.face;
      for (const QString& f : p.face) if (!face.contains(f)) face << f;
      p.face = face;
      if (p.hand.isEmpty()) p.hand = pending.hand;
      pending = Phrase();
    }
    if (phrases.size() >= MAX_PHRASES) break;
    phrases << p;
  }
  if (phrases.isEmpty() && !pending.text.isEmpty()) phrases << pending;   // only moods or places: no action
  return phrases;
}

QList<Clip> clipsFromIndex(const QJsonObject& index)
{
  QList<Clip> out;
  const QJsonObject sources = index.value("sources").toObject();
  for (const QJsonValue& value : index.value("clips").toArray())
  {
    const QJsonObject entry = value.toObject();
    Clip c;
    c.id = entry.value("id").toString();
    if (c.id.isEmpty()) continue;
    c.name = entry.value("name").toString();
    c.description = entry.value("description").toString();
    c.licence = entry.value("licence").toString();
    if (c.licence.isEmpty()) c.licence = sources.value(entry.value("source").toString()).toObject().value("licence").toString();
    for (const QJsonValue& tag : entry.value("tags").toArray()) c.tags << tag.toString().toLower();
    if (entry.value("duration_s").isDouble()) c.duration = entry.value("duration_s").toDouble();
    out << c;
  }
  return out;
}

int score(const Phrase& phrase, const Clip& clip)
{
  const Entry* action = entryByKey(phrase.action);
  if (!action) return 0;
  const QStringList haystack = textWords(clip);
  if (!hasAction(*action, clip, haystack)) return 0;
  int points = 10;
  const QStringList actionWords = QString::fromLatin1(action->words).split(' ', Qt::SkipEmptyParts);
  if (*action->tag && hasWord(haystack, actionWords)) points += 2;   // named for it, not only tagged
  // moods, places and speeds
  for (const QString& tag : phrase.tags)
    if (tag != QLatin1String(action->tag) && clip.tags.contains(tag)) points += 3;
  for (const QString& word : phrase.words)
    if (!actionWords.contains(word) && hasWord(haystack, {word})) points += 2;
  if (!phrase.side.isEmpty() && hasWord(haystack, {phrase.side})) points += 1;
  // actions the phrase does not ask for make the clip less fitting as a base or a top
  for (const QString& tag : clip.tags)
    if (actionTags().contains(tag) && tag != QLatin1String(action->tag) && !phrase.tags.contains(tag)) points -= 2;
  // an arms or head action the phrase does not ask for (arms folded, when it only says "stands")
  for (const Entry& other : ENTRIES)
    if ((other.role == Role::Arms || other.role == Role::Head) && &other != action && !*other.tag &&
        !phrase.words.contains(QString::fromLatin1(other.words).split(' ').first()) && hasAction(other, clip, haystack))
      points -= 2;
  // a place the phrase does not ask for (sitting on the ground when it only says "sits")
  if (!phrase.tags.contains("floor") && (clip.tags.contains("floor") || hasWord(haystack, {"ground", "floor"}))) points -= 1;
  // a transition (sit down, stand up) cannot be held or repeated
  if (clip.tags.contains("transition")) points -= 4;
  if (clip.tags.contains("idle") || clip.tags.contains("loop")) points += 1;
  return std::max(points, 1);
}

QList<Hit> rank(const Phrase& phrase, const QList<Clip>& clips, int limit)
{
  QList<Hit> hits;
  for (int i = 0; i < clips.size(); i++)
    if (const int s = score(phrase, clips[i]); s > 0) hits << Hit{i, s};
  return sorted(hits, clips, limit);
}

QList<Hit> rankWhole(const QList<Phrase>& phrases, const QList<Clip>& clips, int limit)
{
  QList<const Phrase*> acting;
  for (const Phrase& p : phrases) if (!p.action.isEmpty()) acting << &p;
  if (acting.size() < 2) return {};
  QList<Hit> hits;
  for (int i = 0; i < clips.size(); i++)
  {
    int total = 0;
    for (const Phrase* p : acting)
    {
      const int s = score(*p, clips[i]);
      if (s <= 0) { total = 0; break; }
      total += s;
    }
    if (total > 0) hits << Hit{i, total};
  }
  return sorted(hits, clips, limit);
}

int best(const Phrase& phrase, const QList<Clip>& clips, int except)
{
  const QList<Hit> hits = rank(phrase, clips, int(clips.size()));
  for (const Hit& h : hits) if (h.clip != except && clips[h.clip].clearLicence()) return h.clip;
  for (const Hit& h : hits) if (h.clip != except) return h.clip;
  return -1;
}

Suggestion suggest(const QList<Phrase>& phrases, const QList<Clip>& clips)
{
  Suggestion s;
  for (int i = 0; i < phrases.size() && s.basePhrase < 0; i++)
    if (phrases[i].role == Role::Body && !rank(phrases[i], clips, 1).isEmpty()) s.basePhrase = i;
  for (int i = 0; i < phrases.size() && s.topPhrase < 0; i++)
    if ((phrases[i].role == Role::Arms || phrases[i].role == Role::Head) && !rank(phrases[i], clips, 1).isEmpty()) s.topPhrase = i;
  if (s.basePhrase < 0 || s.topPhrase < 0) return s;
  s.base = best(phrases[s.basePhrase], clips);
  s.top = best(phrases[s.topPhrase], clips, s.base);
  if (s.top < 0) return s;
  const Phrase& top = phrases[s.topPhrase];
  if (top.role == Role::Head) s.parts = QStringList{"head"};
  else if (top.side == QLatin1String("left")) s.parts = QStringList{"left_arm"};
  else if (top.side == QLatin1String("right")) s.parts = QStringList{"right_arm"};
  else s.parts = QStringList{"arms"};
  s.ok = true;
  return s;
}

QStringList faceWords(const QList<Phrase>& phrases)
{
  QStringList specific, usedParts;
  QString mood;
  for (const Phrase& p : phrases)
    for (QString key : p.face)
    {
      const QString part = facePart(key);
      if (part == QLatin1String("mood")) { if (mood.isEmpty()) mood = key; continue; }
      if (usedParts.contains(part)) continue;
      if (key == QLatin1String("wink")) key = p.side == QLatin1String("left") ? "wink_left" : "wink_right";
      specific << key;
      usedParts << part;
    }
  if (specific.isEmpty()) return mood.isEmpty() ? QStringList() : QStringList{mood};
  for (const auto& m : MOOD_PARTS)
  {
    if (mood != QLatin1String(m.mood)) continue;
    const struct { const char* part; const char* key; } parts[] = {{"mouth", m.mouth}, {"eyes", m.eyes}, {"brows", m.brows}};
    for (const auto& part : parts)
      if (*part.key && !usedParts.contains(QLatin1String(part.part))) { specific << QString::fromLatin1(part.key); usedParts << QString::fromLatin1(part.part); }
  }
  return specific;
}

QList<HandStep> handSteps(const QList<Phrase>& phrases)
{
  QList<HandStep> steps;
  QStringList taken;   // "left", "right"
  for (int i = 0; i < phrases.size(); i++)
  {
    const Phrase& p = phrases[i];
    for (const auto& h : HAND_WORDS)
    {
      const bool byWord = p.hand == QLatin1String(h.key);
      const bool byAction = p.hand.isEmpty() && !p.action.isEmpty() && hasForm(h.actions, p.action);
      if (!byWord && !byAction) continue;
      HandStep step;
      step.key = QString::fromLatin1(h.key);
      step.hand = p.side.isEmpty() ? QString::fromLatin1(h.hand) : p.side;
      step.args = QJsonDocument::fromJson(QByteArray(h.args)).object();
      step.phrase = i;
      const QStringList sides = step.hand == QLatin1String("both") ? QStringList{"left", "right"} : QStringList{step.hand};
      bool free = true;
      for (const QString& side : sides) if (taken.contains(side)) free = false;
      if (free)
      {
        taken << sides;
        steps << step;
      }
      break;
    }
  }
  return steps;
}
}
