/*
 * PinglyMotion - tests: llNavigateTo and path_update look "not supported yet" again.
 *
 * Until the last 15 functions were built (WP-08), llNavigateTo and path_update were the one function and the one event that
 * the sandbox did not run, so many older tests use them as the example of the message "not supported yet" and of the
 * checker's warnings. Every function and event of the definitions runs now. A test file that still wants that example
 * includes this header: it takes the function and the event out of the tables of what runs (Builtins::hideFunctionForTest,
 * Parser::hideRaisedEventForTest, for tests only). The tests of the real pathfinding functions are in tst_lslpathfinding.cpp
 * and do not include it.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSLHIDENAV_H
#define LSLHIDENAV_H

#include "scriptlab/lsl/builtins.h"
#include "scriptlab/lsl/parser.h"

namespace
{
const bool lslNavigationHidden = []
{
  lsl::Builtins::hideFunctionForTest("llNavigateTo");
  lsl::Parser::hideRaisedEventForTest("path_update");
  return true;
}();
}

#endif
