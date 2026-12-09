/*
 * PinglyMotion Script Lab - LSL interpreter: contract tests between scripts
 *
 * Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 task 37). A contract says what the
 * messages between scripts look like, so a change in one script that breaks the others is found in the sandbox:
 *   "contracts": [{"name": "menu api", "link_message": {"num": 500, "from": "core"}, "text": "^menu\\|",
 *                  "parts": {"separator": "|", "min": 2, "max": 3}, "id": "^[0-9a-f-]{36}$", "required": true},
 *                 {"name": "hud", "chat": {"channel": -8888, "from": "hud"}, "text": "^(ping|pong)$"}]
 * Every llMessageLinked with that number (or chat on that channel) from that object or script ("from", optional)
 * must match "text" (a regular expression), "parts" (the text split at the separator) and "id" (the key of a link
 * message); "required" says it must be sent at least once in the run. QtCore only. A simulation, not Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_CONTRACT_H
#define LSL_CONTRACT_H

#include <QJsonArray>
#include <QJsonValue>
#include <QString>

namespace lsl
{
namespace Contract
{
  constexpr int MAX_CONTRACTS = 50;
  constexpr int MAX_SHOWN = 5;   // broken messages shown per contract (the rest are counted)

  // checks the "contracts" option before the run; empty when fine
  QString read(const QJsonValue& contracts);
  // the findings of the run's log, each {code, severity, message[, object]}: "contract-broken" (a message that does not
  // keep the contract) and "contract-unused" (a required message never sent), both errors; read() must have passed
  QJsonArray check(const QJsonValue& contracts, const QJsonArray& log);
}
}

#endif
