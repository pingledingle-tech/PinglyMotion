/*
 * PinglyMotion Script Lab - LSL interpreter: the estimated code size of a script
 *
 * Second Life (Mono) gives a script 64 KB for its code and its values together. The sandbox
 * cannot compile to Mono, so it estimates the code from the parts of the script: a fixed base,
 * global variables by type, functions and event handlers, built-in calls, stack blocks and
 * the other lines. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_MEMMODEL_H
#define LSL_MEMMODEL_H

#include <QtGlobal>

#include "ast.h"

namespace lsl
{

// The numbers of the code size estimate, all in one place so they are easy to change.
struct CodeModel
{
  // an empty script: what llGetUsedMemory gives in a script with only "default { state_entry() { } }"
  static constexpr int BASE = 3400;
  // each function and each event handler, empty
  static constexpr int FUNCTION = 51;
  // a global variable, besides its value (Value::bytes counts the value)
  static constexpr int GLOBAL_INTEGER = 14;
  static constexpr int GLOBAL_FLOAT = 14;
  static constexpr int GLOBAL_KEY = 14;
  static constexpr int GLOBAL_STRING = 28;
  static constexpr int GLOBAL_LIST = 28;
  static constexpr int GLOBAL_VECTOR = 47;
  static constexpr int GLOBAL_ROTATION = 77;
  // a call of a built-in function (llSay, llGetPos, ...): with at most one text, key or list among its arguments,
  // and with two or more of them
  static constexpr int BUILTIN_CALL = 54;
  static constexpr int BUILTIN_CALL_TEXTS = 80;
  // the first call of each built-in function in the script, once
  static constexpr int BUILTIN_FIRST_USE = 32;
  // a function or event handler that calls a built-in function keeps its parameters and local variables in stack
  // blocks of STACK_BLOCK bytes with STACK_SLOTS places each; a vector takes 3 places, a rotation 4, the other types 1
  static constexpr int STACK_BLOCK = 512;
  static constexpr int STACK_SLOTS = 12;
  static constexpr int SLOTS_VECTOR = 3;
  static constexpr int SLOTS_ROTATION = 4;
  // any other line of code (x = x + i;, if, while, return, a call of the script's own function, ...)
  static constexpr int LINE = 23;
  // each operator (+, ==, !, +=, ++ and so on; not a plain = and not the minus of a number). 29 Dec 2026: the project owner read
  // the memory of seven scripts in Second Life; without this the big ones came out 10 to 13 percentage points too low, in step
  // with their operators and not with the other parts. With it all seven are within 2 points (docs/SCRIPT_LAB.md).
  static constexpr int OPERATOR = 18;
  // each text written in the script, counted once however often it is written (Mono keeps two bytes a character)
  static constexpr int TEXT_PER_CHAR = 2;
  // Memory a script took is not given back while it runs; a reset gives it all back, and so does a change of state
  // when this is true (from the Second Life wiki and forums, not measured yet)
  static constexpr bool STATE_CHANGE_FREES = true;
};

// The parts of the estimate for one script (all in bytes; total() is the sum)
struct CodeSize
{
  qint64 base = 0;
  qint64 functions = 0;     // functions and event handlers
  qint64 globals = 0;       // global variables, besides their values
  qint64 builtinCalls = 0;  // calls of built-in functions, with the first use of each
  qint64 stackBlocks = 0;
  qint64 lines = 0;
  qint64 texts = 0;
  qint64 operators = 0;
  qint64 total() const { return base + functions + globals + builtinCalls + stackBlocks + lines + texts + operators; }
};

// The estimated code size of an LSL script. An SLua script (Script::slua) gives 0: its code is counted in the
// engine's own memory.
CodeSize estimateCodeSize(const Script& script);

// The places a variable of this type takes in a stack block (CodeModel::SLOTS_*)
int stackSlots(Type type);

} // namespace lsl

#endif
