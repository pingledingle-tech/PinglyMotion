/*
 * PinglyMotion - from a sentence to library clips (text to motion, part 2)
 *
 * "sitter og vinker", "walk and wave with the right hand": a sentence with
 * one or more actions, in English or Norwegian. This splits it into phrases
 * (at "and", "og", "while", "mens", "then", "så" and commas), reads each
 * phrase through a small fixed word list (actions such as sit, walk and wave,
 * moods such as happy and tired, places such as the ground, and left or
 * right), and ranks the clips of the reference library for each phrase:
 *
 *  - a phrase's action decides its role: the whole body (sit, walk, kneel,
 *    dance ...), the arms (wave, clap, talk, drink ...) or the head (nod)
 *  - a clip scores for the phrase's tags and words in its tags, name and
 *    description; a clip without the action scores nothing
 *  - clips with a clear licence (CC0, CC BY) come before clips whose licence
 *    is unclear (CMU), and a transition comes after a clip that can be held
 *
 * A clip that has every action of the sentence ("sits and talks") is found
 * as a whole; otherwise, for one whole-body phrase and one arms or head
 * phrase, a combine_motion suggestion names the base, the top and the parts.
 *
 * The same sentence may also say something about the face and the hands
 * ("smiler og vinker", "happy, thumbs up"): face words (smile, laugh, wink,
 * sad, surprised ...) become the expression words of set_face (faceWords),
 * and hand words or actions (a wave opens the hand, pointing points, a punch
 * makes a fist, "tommel opp" is Thumbs Up) become set_hand steps (handSteps).
 * The library clips move no face and no fingers, so these come on top.
 *
 * The program calculates, the AI chooses: this only reads the words and the
 * index, never a file, and the word list is data (tests/motionsearch checks
 * it with a fixed set of 20 sentences).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef MOTIONSEARCH_H
#define MOTIONSEARCH_H

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace MotionSearch
{
  constexpr int MAX_SENTENCE_CHARS=200;
  constexpr int MAX_PHRASES=4;

  enum class Role { Body, Arms, Head, None };   // None: no action word was found
  QString roleName(Role role);                  // "body", "arms", "head", "none"

  struct Phrase
  {
    QString text;          // the phrase as written (lower case, simplified)
    QString action;        // the action read from it ("sit", "wave"), empty when none
    Role role=Role::None;
    QStringList tags;      // library tags the clip should have: the action's first, then moods and places
    QStringList words;     // English words a clip's name or description may have
    QString side;          // "left", "right" or empty
    QStringList unknown;   // words that were not understood (small words like "the" are not listed)
    QStringList face;      // face words read from the phrase, in order: set_face expressions, a mood, or "wink"
    QString hand;          // a hand word read from the phrase ("thumbs_up", "fist" ...), empty when none
  };

  QList<Phrase> split(const QString& sentence);

  // a clip of the reference library, as the index gives it
  struct Clip
  {
    QString id,name,description,licence;
    QStringList tags;
    double duration=-1.0;
    bool clearLicence() const;   // not CMU: CC0, CC BY and the like
  };

  // the clips of library/index.json (the "clips" list)
  QList<Clip> clipsFromIndex(const QJsonObject& index);

  // 0 when the clip does not have the phrase's action; higher is better
  int score(const Phrase& phrase,const Clip& clip);

  struct Hit { int clip=-1; int score=0; };
  // the clips that have the phrase's action, best first (clear licence first at the same score,
  // then the order of the library); at most limit
  QList<Hit> rank(const Phrase& phrase,const QList<Clip>& clips,int limit);
  // the clips that have every action of the phrases (at least two phrases with an action), best first
  QList<Hit> rankWhole(const QList<Phrase>& phrases,const QList<Clip>& clips,int limit);

  // the best clip for the phrase with a clear licence when there is one, else the best clip; -1 when none
  // (except: a clip index to pass over, for a top that must not be the base)
  int best(const Phrase& phrase,const QList<Clip>& clips,int except=-1);

  struct Suggestion
  {
    bool ok=false;
    int base=-1,top=-1;     // clip indices
    QStringList parts;      // for combine_motion: arms, left_arm, right_arm or head
    int basePhrase=-1,topPhrase=-1;
  };
  // one whole-body phrase and an arms or head phrase, each with a hit: base, top and parts
  Suggestion suggest(const QList<Phrase>& phrases,const QList<Clip>& clips);

  // the expression words for set_face from every phrase, at most one per part of the face (mouth,
  // eyes, brows, look), the first word of a part winning. A mood alone (happy, sad, angry,
  // surprised) is kept as the mood; with other face words it gives only the parts they leave free
  // ("happy, winks": smile and wink_right). "wink" is wink_left when the phrase says left, else wink_right.
  QStringList faceWords(const QList<Phrase>& phrases);

  // one set_hand step: which hand (left, right or both) and the set_hand words (preset, bend,
  // spread, thumb), from the phrase's hand word or else its action (wave, clap, point, punch,
  // drink, phone)
  struct HandStep
  {
    QString key;       // "wave", "clap", "point", "thumbs_up", "fist", "okay", "horns", "victory", "hold"
    QString hand;      // "left", "right" or "both": the phrase's side, else the word's usual hand
    QJsonObject args;  // the set_hand words
    int phrase=-1;
  };
  // at most one step per hand, the first phrase winning
  QList<HandStep> handSteps(const QList<Phrase>& phrases);
}

#endif
