/*
 * PinglyMotion Script Lab - LSL interpreter: protocol test of an RLV relay script, and the stranger test
 *
 * Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 task 37).
 *
 * Relay check: the relay script (one or more scripts in one object) is worn by the owner, and a trap that someone
 * else owns sends the lines of the RLV relay protocol (ORG relay specification, channel -1812221819): !version,
 * !implversion, two restrictions, a line that is not a command, a command for another avatar and !release. The
 * check reads what the relay answers and what reaches the viewer: an answer for every command, "ok" only for what
 * it really does, no answer to lines for someone else, nothing left after !release. The OpenCollar relay answered
 * "ok" to a line that was not a command (OpenCollar stress test, 6 Dec 2026); this test catches that.
 *
 * Stranger test: a test runs twice more, once with every touch, chat, dialog press and text box answer coming from a
 * stranger instead of the owner, and once with every chat line said by an object that has the owner's name but a
 * stranger as its owner. What the script does only for its owner (RLV lines, link messages, state changes,
 * Linkset Data, giving items or money, llDie) must not happen for them. A script meant for everyone (a public door)
 * can ignore the finding.
 *
 * QtCore only. A simulation, not Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_RELAYCHECK_H
#define LSL_RELAYCHECK_H

#include <QJsonObject>

#include "scriptlab/rlvbehaviours.h"

namespace lsl
{
namespace RelayCheck
{
  constexpr int CHANNEL = -1812221819;   // the RLV relay channel
  constexpr double ANSWER_SECONDS = 5.0;  // a relay answers each line within this many simulated seconds
  extern const char* const TRAP_KEY;      // the trap that sends the lines (owned by STRANGER_KEY)
  extern const char* const STRANGER_KEY;  // an avatar who is not the owner

  // {"objects"?: no; "scripts": [{name, source, language?}] (the relay, worn by the owner), "start": 5,
  //  "accept": "Yes" (a dialog button pressed one second after each restriction line, for relays that ask first)}
  // answers {ok, passed, checks: [{name, line, passed, answer, message}], findings: [{code, severity, message}], log}
  QJsonObject check(const QJsonObject& request, Rlv::Mode mode = Rlv::Mode::Rlva);
}

namespace Stranger
{
  // the lsl_run request of a test; answers {ok, passed, runs: {owner, stranger, name}, findings: [{code, severity, message}],
  // owner_actions, stranger_actions, name_actions}; ok false with "error" when the test itself does not run
  QJsonObject check(const QJsonObject& request, Rlv::Mode mode = Rlv::Mode::Rlva);
}
}

#endif
