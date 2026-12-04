/*
 * PinglyMotion - Script Lab on the web (WP-15): the one entry the web page calls
 *
 * The page sends one JSON request and gets one JSON answer. Everything runs in the user's own
 * browser; nothing is sent anywhere. The same code is built for the desktop too, so the automatic
 * test (tests/scriptweb) checks the answers without a browser.
 *
 * Requests ("op" names what is wanted):
 *   {"op":"version"}                                     the build (as "pinglyscript version")
 *   {"op":"check","source":"...","name":"a.lsl","strict":false}
 *   {"op":"rlv","source":"...","name":"a.lsl","mode":"rlva","strict":false}
 *   {"op":"run","source":"...","name":"a.lsl","test":{...},"seconds":10,"mode":"rlva"}
 *       check, rlv and run are pinglyscript's own commands with --json (pinglyscriptRun): the answer
 *       is {"ok":true,"exit":0|1|2,"result":<pinglyscript's JSON>} or, when pinglyscript printed
 *       text (a usage error), {"ok":true,"exit":2,"text":"..."}
 *   {"op":"suggest","source":"...","cursor":12,"requested":false,"mode":"rlva"}
 *       the editor's suggestions (labsuggest.h, rlvsuggest.h): {"ok":true,"from":n,"items":[...]}
 *   {"op":"help","name":"llOwnerSay"}                    the help of one LSL name
 *   {"op":"names"}                                       all LSL names by kind (for the colours)
 *   {"op":"examples"}                                    the example scripts (examples/scriptlab)
 * A wrong request gives {"ok":false,"error":"..."}.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef SCRIPTWEBAPI_H
#define SCRIPTWEBAPI_H

#include <QJsonObject>
#include <QString>

namespace ScriptWeb
{
  constexpr int MAX_REQUEST_BYTES = 4 * 1024 * 1024;  // a request larger than this is refused
  constexpr int MAX_NAME_CHARS = 64;                  // a script name is cut to this
  constexpr int MAX_HELP_NAME_CHARS = 128;            // a name asked for help is cut to this

  // the folder with the example scripts (/examples in the browser; the tests give the source folder)
  void setExamplesDir(const QString& dir);

  // one request, one answer (both JSON objects)
  QJsonObject call(const QJsonObject& request);
  // the same with JSON text, as the page sends it
  QByteArray call(const QByteArray& requestJson);

  // a safe file name for the script: letters, digits, "_", "-" and ".", ending in .lsl
  QString safeName(const QString& name);
}

#endif
