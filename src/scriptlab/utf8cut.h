/*
 * PinglyMotion Script Lab - cut text to a number of UTF-8 bytes
 *
 * Second Life measures chat, RLV answers and many LSL limits in UTF-8 bytes, not
 * in characters: "é" is 2 bytes, "€" 3 and an emoji 4. These helpers count the
 * bytes the way QString::toUtf8() writes them (a lone surrogate becomes U+FFFD,
 * 3 bytes) and cut only between whole characters, so a cut never leaves half a
 * character or a replacement character at the end.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef UTF8CUT_H
#define UTF8CUT_H

#include <QString>

namespace Utf8Cut
{
  // how many UTF-8 bytes the character starting at text[i] takes, and how many QChars it uses
  inline int charBytes(const QString& text, int i, int& units)
  {
    const char16_t c = text.at(i).unicode();
    units = 1;
    if (c < 0x80) return 1;
    if (c < 0x800) return 2;
    if (QChar::isHighSurrogate(c) && i + 1 < text.size() && QChar::isLowSurrogate(text.at(i + 1).unicode()))
    {
      units = 2;
      return 4;
    }
    return 3;   // the rest of the basic plane, and a lone surrogate (written as U+FFFD)
  }

  // the number of UTF-8 bytes of the text
  inline qsizetype bytes(const QString& text)
  {
    qsizetype total = 0;
    for (int i = 0, units = 1; i < text.size(); i += units) total += charBytes(text, i, units);
    return total;
  }

  // the longest start of the text that fits in maxBytes UTF-8 bytes, never cut inside a character
  inline QString prefix(const QString& text, int maxBytes)
  {
    if (maxBytes <= 0) return QString();
    if (text.size() <= maxBytes / 3) return text;   // even 3 bytes per QChar fit
    qsizetype total = 0;
    int i = 0;
    while (i < text.size())
    {
      int units = 1;
      const int n = charBytes(text, i, units);
      if (total + n > maxBytes) return text.left(i);
      total += n;
      i += units;
    }
    return text;
  }
}

#endif
