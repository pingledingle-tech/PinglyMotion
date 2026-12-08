/*
 * PinglyMotion Script Lab - LSL interpreter: Second Life's chat throttles
 *
 * Item 5 of the sandbox gap list (the project owner on 8 Dec 2026: «Start alle»). Second Life drops chat from an owner
 * whose objects talk too much. The rules below are the Second Life wiki's, read on 8 Dec 2026 (llSay, llShout,
 * llRegionSayTo, llInstantMessage); none of them is measured in Second Life yet. One ChatThrottle belongs to one owner:
 * the wiki counts per owner and per region, and the sandbox is one region.
 *
 * 1. Channel 0 and DEBUG_CHANNEL (llSay, llWhisper, llShout, llRegionSay): "throttled to a rate of <200/10sec, per
 *    region, per owner". Past it, every further message on those channels is dropped until fewer than 200 were sent in
 *    the 10 seconds before; dropped messages count too. Not sure: whether the 200th message still gets through (here it
 *    does, the 201st is dropped), and whether llOwnerSay counts (the wiki says nothing; here it does not).
 * 2. llRegionSayTo: 200 messages on channel 0 to the same destination in 10 seconds block every llRegionSayTo of all
 *    the owner's objects in the region, on every channel, "apparently until the region is restarted" (here: until the
 *    run ends). Other channels never start the block. Not done: the wiki's second throttle (100 messages per object in
 *    5 minutes after the first), because the block already stops everything; and whether the block also stops llSay.
 * 3. llInstantMessage: "2500 per 30mins, per owner, per region, in a rolling window"; dropped IMs count too; the
 *    window is estimated as the count of this half hour plus the share of the last half hour not yet passed (the
 *    wiki's own words for how the server does it).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#pragma once

#include <QHash>
#include <QString>

#include <cmath>
#include <deque>

namespace lsl
{

class ChatThrottle
{
  public:
    static constexpr int CHAT_LIMIT = 200;
    static constexpr double CHAT_WINDOW = 10.0;
    static constexpr int SAY_TO_LIMIT = 200;
    static constexpr double SAY_TO_WINDOW = 10.0;
    static constexpr int IM_LIMIT = 2500;
    static constexpr double IM_WINDOW = 1800.0;
    static constexpr qint32 DEBUG_CHANNEL = 0x7FFFFFFF;

    // the throttle a chat function falls under
    enum class Kind { Chat, SayTo, Im };

    // a message on channel 0 or DEBUG_CHANNEL at time t: false when it is dropped. Every try counts.
    bool allowChat(double t)
    {
      // only the newest CHAT_LIMIT tries matter: blocked while the oldest of them is younger than the window
      const bool ok = int(m_chat.size()) < CHAT_LIMIT || m_chat.front() <= t - CHAT_WINDOW;
      m_chat.push_back(t);
      if (int(m_chat.size()) > CHAT_LIMIT) m_chat.pop_front();
      return ok || !dropped(Kind::Chat, t);
    }

    // llRegionSayTo to a destination on a channel at time t: false when it is dropped
    bool allowSayTo(double t, const QString& to, int channel)
    {
      if (m_sayToBlocked) return !dropped(Kind::SayTo, t);
      if (channel != 0) return true;
      const QString dest = to.toLower();
      std::deque<double>& times = m_sayTo[dest];
      if (int(times.size()) >= SAY_TO_LIMIT && times.front() > t - SAY_TO_WINDOW)
      {
        m_sayToBlocked = true;
        m_blockedBy = dest;
        return !dropped(Kind::SayTo, t);
      }
      times.push_back(t);
      if (int(times.size()) > SAY_TO_LIMIT) times.pop_front();
      // memory guard: forget destinations that were quiet for a whole window (a script may make up many keys)
      if (m_sayTo.size() > 256)
        for (auto it = m_sayTo.begin(); it != m_sayTo.end();)
          it = it->empty() || it->back() <= t - SAY_TO_WINDOW ? m_sayTo.erase(it) : std::next(it);
      return true;
    }

    // llInstantMessage at time t: false when it is dropped
    bool allowIm(double t)
    {
      qint64 window = qint64(std::floor(qMax(0.0, t) / IM_WINDOW));
      if (window > m_imWindow)
      {
        m_imPrevious = window == m_imWindow + 1 ? m_imCount : 0;
        m_imCount = 0;
        m_imWindow = window;
      }
      window = m_imWindow;   // a script slightly behind the clock counts in the newest window
      const double into = qBound(0.0, qMax(0.0, t) / IM_WINDOW - double(window), 1.0);
      const double count = double(m_imCount) + double(m_imPrevious) * (1.0 - into);
      ++m_imCount;
      return count < IM_LIMIT || !dropped(Kind::Im, t);
    }

    // how many messages of a kind were dropped, and when the first was (-1: none)
    int droppedCount(Kind kind) const { return m_dropped[int(kind)]; }
    double firstDrop(Kind kind) const { return m_firstDrop[int(kind)]; }
    bool sayToBlocked() const { return m_sayToBlocked; }
    // the destination whose 200 messages started the llRegionSayTo block
    QString blockedBy() const { return m_blockedBy; }

  private:
    // counts a drop; always true, so the allow functions can end with "|| !dropped(...)"
    bool dropped(Kind kind, double t)
    {
      if (m_dropped[int(kind)]++ == 0) m_firstDrop[int(kind)] = t;
      return true;
    }

    std::deque<double> m_chat;
    QHash<QString, std::deque<double>> m_sayTo;
    bool m_sayToBlocked = false;
    QString m_blockedBy;
    qint64 m_imWindow = 0;
    int m_imCount = 0;
    int m_imPrevious = 0;
    int m_dropped[3] = {0, 0, 0};
    double m_firstDrop[3] = {-1.0, -1.0, -1.0};
};

}  // namespace lsl
