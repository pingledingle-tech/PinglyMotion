/*
 * PinglyMotion Script Lab - SLua scripts: the type check
 *
 * Luau's own type checker (Luau.Analysis of Linden Lab's SLua engine, the pinned
 * commit of cmake/slua.cmake) reads the script with Linden Lab's type
 * definitions of SLua (tests/data/lsl-definitions/generated/secondlife.d.luau,
 * built into the program) and finds what would go wrong when the script runs:
 * a text passed where ll wants a number, a vector added to a number, a call of
 * a value that is not a function, a field a uuid does not have, and so on.
 *
 * The check is Luau's "nonstrict" mode unless the script asks for another one
 * with a first line --!strict or --!nocheck: nonstrict reports only what is sure
 * to fail, so a script that works gives no warning. The findings are warnings
 * (code "slua-type"): Second Life's compiler does not type check, so the script
 * still compiles and runs.
 *
 * Only with the engine (PINGLYMOTION_LUA); without it check() gives nothing.
 * QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef SLUA_TYPES_H
#define SLUA_TYPES_H

#include <vector>

#include <QString>

#include "sluascript.h"

namespace lsl
{
namespace SluaTypes
{
  // the type findings of a script that compiles (warnings "slua-type"), in the order of the source
  std::vector<Slua::Finding> check(const QString& source);
}
} // namespace lsl

#endif
