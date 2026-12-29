// The menu crawler of Script Lab (WP-29, Pingle-Works issue 651): presses every button of every llDialog menu a
// script world reaches, each press in a fresh run of the whole world, and follows each new dialog until no new one
// appears. One code for the control command lsl_crawl and for "pinglyscript crawl", so both give the same answers
// (docs/CONTROL.md, "lsl_crawl"; docs/SCRIPT_CLI.md, "crawl"). QtCore only. A simulation, not Second Life.
// Licensed under the GNU General Public License version 2 or later.
#ifndef LSL_CRAWL_H
#define LSL_CRAWL_H

#include <QJsonObject>

#include "scriptlab/rlvbehaviours.h"

namespace lsl
{
namespace Crawl
{
  constexpr int MAX_ENTRY = 20;          // inputs that open the menu
  constexpr int DEFAULT_MAX_RUNS = 500;  // runs of the whole world, one per press
  constexpr int MAX_RUNS = 5000;
  constexpr int DEFAULT_MAX_DEPTH = 10;  // presses after the entry
  constexpr int MAX_DEPTH = 30;
  constexpr int SNAPSHOT_CHECK_RUNS = 2;  // WP-08 task 39: runs made both fresh and from the snapshot before it is trusted
  constexpr int DEFAULT_CHAIN = 20;      // new presses in one run (crawler 2.0); 1 starts the world again for every press
  constexpr int MAX_CHAIN = 100;
  constexpr double DEFAULT_STEP = 2.0;   // simulated seconds between presses (llDialog sleeps the script 1 second)
  constexpr int MAX_RULES = 50;          // textbox, same, close and back entries each
  constexpr int MAX_FINDINGS = 500;
  // all runs of one crawl together at most this many simulated seconds, so a crawl always ends in reasonable time
  constexpr double MAX_TOTAL_SECONDS = 100000.0;
  // "max_seconds" sets it for one crawl (OpenCollar test round 3, 19 Dec 2026: 100000 reached about 30 percent of
  // OpenCollar's buttons); the real-time limit below still holds
  constexpr double MIN_TOTAL_SECONDS = 100.0;
  constexpr double MAX_TOTAL_SECONDS_LIMIT = 2000000.0;
  // a press that showed nothing before the next one is run again with this many simulated seconds after it, at most
  // MAX_SILENT_CHECKS times in one crawl, before it is called button-silent (a menu that a timer shows again)
  constexpr double SILENT_WAIT = 10.0;
  constexpr int MAX_SILENT_CHECKS = 60;
  // and at most this long on the real clock, and at most this many runs stopped by a limit (an endless loop costs
  // about a tenth of a second per run), so one crawl never hangs a caller
  constexpr int MAX_MILLISECONDS = 20000;           // the least; it grows with max_runs (150 ms a run)
  constexpr int MAX_WALL_MILLISECONDS = 900000;     // and the most
  constexpr int MAX_LIMIT_RUNS = 25;

  // {"command":"lsl_crawl", <the fields of lsl_run>, "entry":[inputs], "textbox":[{"prompt","text"}],
  //  "same":[["[x]","[ ]"]], "close":[words], "back":[words], "max_runs":500, "max_depth":10, "step":2}
  // answers {ok, level, runs, complete, dialogs:[{object, message, buttons, text_box, path, depth}],
  //          findings:[{severity, code, message, path}], errors, warnings}
  QJsonObject crawl(const QJsonObject& request, Rlv::Mode mode = Rlv::Mode::Rlva);
}
}

#endif
