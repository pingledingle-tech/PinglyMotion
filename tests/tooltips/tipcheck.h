/*
 * PinglyMotion - the rules for a tip (WP-33), from the voice guide in docs/TEACHING_TEXTS.md
 *
 * A tip is the short help that shows when the mouse rests on a control. It must
 *  - not be empty;
 *  - be at most two short lines: at most MaxWords words in all and MaxSentenceWords in one sentence
 *    (rule 9 says 12 words per sentence; a shortcut in brackets and a short form with its
 *    explanation get a little room);
 *    A colour key of a status lamp ("Grey: off", one line per colour) is a list to look up, not
 *    prose, and is not counted;
 *  - never use a word the guide keeps away from the user (quaternion, Euler, interpolation, key frame);
 *  - explain a short form or a Second Life word in the same tip: BVH goes with "motion file", RLV
 *    with "viewer", and so on (the table in explanations()).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef PINGLYMOTION_TIPCHECK_H
#define PINGLYMOTION_TIPCHECK_H

#include <QList>
#include <QPair>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace TipCheck
{
  constexpr int MaxWords = 30;
  constexpr int MaxSentenceWords = 16;

  // words the user never sees (glossary in docs/TEACHING_TEXTS.md)
  inline QStringList avoided()
  {
    return {QStringLiteral("quaternion"), QStringLiteral("euler"), QStringLiteral("interpolation"), QStringLiteral("keyframe"),
            QStringLiteral("key frame"), QStringLiteral("inverse kinematics")};
  }

  // a short form (whole word, as written) and the words, one of which must stand in the same tip to explain it
  inline QList<QPair<QString, QStringList>> explanations()
  {
    return {
      {QStringLiteral("BVH"), {QStringLiteral("motion file")}},
      {QStringLiteral(".anim"), {QStringLiteral("Second Life")}},
      {QStringLiteral("RLV"), {QStringLiteral("viewer")}},
      {QStringLiteral("RLVa"), {QStringLiteral("viewer")}},
      {QStringLiteral("LSL"), {QStringLiteral("script")}},
      {QStringLiteral("SLua"), {QStringLiteral("script")}},
      {QStringLiteral("Bento"), {QStringLiteral("extra joints"), QStringLiteral("finger"), QStringLiteral("face")}},
      {QStringLiteral("BPM"), {QStringLiteral("beats")}},
      {QStringLiteral("IK"), {QStringLiteral("follow")}},
      {QStringLiteral("FK"), {QStringLiteral("one joint")}},
      {QStringLiteral("glTF"), {QStringLiteral("3D file")}},
      {QStringLiteral("GLB"), {QStringLiteral("3D file")}},
      {QStringLiteral("FPS"), {QStringLiteral("frames per second")}},
      {QStringLiteral("fps"), {QStringLiteral("frames per second")}},
      {QStringLiteral("AO"), {QStringLiteral("animation overrider")}},
      {QStringLiteral("MCP"), {QStringLiteral("AI")}},
      {QStringLiteral("JSON"), {QStringLiteral("file")}},
      {QStringLiteral("HUD"), {QStringLiteral("screen")}},
    };
  }

  inline QStringList problems(const QString& raw)
  {
    QStringList out;
    QString tip = raw;
    tip.remove(QRegularExpression(QStringLiteral("<[^>]*>")));   // a rich-text tip counts by its words
    // the colour key of a status lamp, one line per colour
    static const QRegularExpression legend(QStringLiteral("^(Grey|Gray|Yellow|Green|Red|Blue|Orange):.*$"),
                                           QRegularExpression::MultilineOption);
    QString prose = tip;
    prose.remove(legend);
    prose = prose.simplified();
    tip = tip.simplified();
    if (tip.isEmpty())
    {
      out << QStringLiteral("has no tip");
      return out;
    }
    static const QRegularExpression wordRe(QStringLiteral("[\\w.+%'-]+"));
    auto countWords = [](const QString& s) {
      int n = 0;
      for (auto it = wordRe.globalMatch(s); it.hasNext(); it.next()) ++n;
      return n;
    };
    // a shortcut in brackets, such as "(Ctrl+Shift+S)", is not counted
    QString counted = prose;
    counted.remove(QRegularExpression(QStringLiteral("\\((Ctrl|Shift|Alt|F\\d|Space|Del|Esc|Home|End|Page)[^)]*\\)")));
    const int words = countWords(counted);
    // the same, with its line breaks kept, to find the sentences
    QString countedLines = raw;
    countedLines.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    countedLines.remove(legend);
    countedLines.remove(QRegularExpression(QStringLiteral("\\((Ctrl|Shift|Alt|F\\d|Space|Del|Esc|Home|End|Page)[^)]*\\)")));
    if (words > MaxWords) out << QStringLiteral("tip is too long (%1 words, at most %2): %3").arg(words).arg(MaxWords).arg(tip);
    // a sentence ends at . ! ? : ; and at the end of a line
    static const QRegularExpression sentenceEnd(QStringLiteral("(?<=[.!?:;])\\s+|\\n"));
    for (const QString& sentence : countedLines.split(sentenceEnd, Qt::SkipEmptyParts))
    {
      const int n = countWords(sentence);
      if (n > MaxSentenceWords)
      {
        out << QStringLiteral("a sentence is too long (%1 words, at most %2): %3").arg(n).arg(MaxSentenceWords).arg(sentence);
        break;
      }
    }
    const QString lower = tip.toLower();
    for (const QString& word : avoided())
      if (lower.contains(word)) out << QStringLiteral("uses \"%1\", a word the user never sees: %2").arg(word, tip);
    for (const auto& pair : explanations())
    {
      const QRegularExpression re(QStringLiteral("(?<![\\w.])%1s?(?![\\w])").arg(QRegularExpression::escape(pair.first)));
      if (!re.match(tip).hasMatch()) continue;
      bool explained = false;
      for (const QString& e : pair.second)
        if (lower.contains(e.toLower())) explained = true;
      if (!explained) out << QStringLiteral("\"%1\" is not explained (say \"%2\" too): %3").arg(pair.first, pair.second.first(), tip);
    }
    return out;
  }
}

#endif
