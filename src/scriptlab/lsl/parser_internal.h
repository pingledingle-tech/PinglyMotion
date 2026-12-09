/*
 * PinglyMotion Script Lab - LSL interpreter: what parser.cpp and parser_checker.cpp share
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_PARSER_INTERNAL_H
#define LSL_PARSER_INTERNAL_H

#include <vector>

#include "ast.h"

namespace lsl
{
// the name and type checker (parser_checker.cpp): fills errors and warnings
void runChecker(Script& script, std::vector<Diagnostic>& errors, std::vector<Diagnostic>& warnings);
}

#endif
