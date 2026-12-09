/*
 * PinglyMotion - pinglyscript: the protocol test of an RLV relay and the stranger test
 *
 * Wave 2 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 task 37). Two commands of the tool
 * (docs/SCRIPT_CLI.md, "Protocol, contract and stranger tests"):
 *   relay-check <relay.lsl>... [--start S] [--accept <button>] [--mode rlva|rlv] [--json]
 *   stranger    <file.lsl> [--test <test.json>] | --test <test.json> [--mode rlva|rlv] [--json]
 * The checks themselves are in the Script Lab core (src/scriptlab/lsl/relaycheck.h). QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYSCRIPT_PROTOCOL_CMD_H
#define PINGLYSCRIPT_PROTOCOL_CMD_H

#include <QString>
#include <QStringList>

// arguments without the command name; output: where the text goes (null: standard output). Exit codes as the tool's:
// 0 passed, 1 a check failed, 2 the command line or a file is wrong.
int pinglyscriptRelayCheck(const QStringList& arguments, QString* output = nullptr);
int pinglyscriptStranger(const QStringList& arguments, QString* output = nullptr);

#endif
