/*
 * PinglyMotion - Script Lab on the web (WP-15): the WebAssembly program behind the page
 *
 * Built only for the browser (PINGLYMOTION_WEB, target pinglyscript_web). The page loads it once and
 * then calls pinglyscript_call with one JSON request per question (scriptwebapi.h). No window, no
 * network: the script stays in the browser's memory.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QByteArray>
#include <QCoreApplication>

#include <emscripten/emscripten.h>

#include "scriptwebapi.h"

namespace
{
  QByteArray lastAnswer;  // kept until the next call, so the page can read it
}

extern "C"
{
  // one request (UTF-8 JSON) in, one answer (UTF-8 JSON) out; the answer stays valid until the next call
  EMSCRIPTEN_KEEPALIVE const char* pinglyscript_call(const char* requestJson)
  {
    lastAnswer = ScriptWeb::call(QByteArray(requestJson ? requestJson : "{}"));
    return lastAnswer.constData();
  }
}

int main(int argc, char** argv)
{
  // kept for the whole visit: the runtime stays alive after main (EXIT_RUNTIME is off)
  static QCoreApplication* app = new QCoreApplication(argc, argv);
  Q_UNUSED(app);
  ScriptWeb::setExamplesDir(QStringLiteral("/examples"));
  return 0;
}
