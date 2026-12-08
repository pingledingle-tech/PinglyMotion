/*
 * PinglyMotion Script Lab - LSL interpreter: mutants of a script (mutation testing)
 *
 * Task 4 of the plan "pinglyscript as test platform" (8 Dec 2026, WP-08 item 31). A mutant is the script with one
 * small change, the kind of slip a person makes: a comparison turned around ("<" to "<="), "+" to "-", "&&" to "||",
 * a number changed, TRUE to FALSE, an if that tests the opposite, a "!" left out, or a statement (a function call,
 * an assignment, a state change) taken away. A good test fails on a mutant ("killed"); a mutant the tests still
 * pass ("survived") shows a line whose fault no test would notice. The changes are found from the syntax tree, so
 * a "<" of a vector is never taken for a comparison; a change that does not compile is left out by the caller.
 * Globals' starting values are not changed. QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_MUTATE_H
#define LSL_MUTATE_H

#include <vector>

#include <QString>

namespace lsl
{
namespace mutate
{

struct Mutant
{
  int line = 0, column = 0;   // where the change is (from 1)
  int offset = 0;             // in the source text
  int length = 0;             // characters replaced
  QString replacement;
  QString kind;               // operator, number, constant, condition, not, delete
  QString description;        // "< to <=", "if (x) tests the opposite", "removed: llSay(0, msg);"
};

// every mutant of the source in source order (empty when it does not compile)
std::vector<Mutant> generate(const QString& source);
QString apply(const QString& source, const Mutant& m);
// at most max mutants, spread evenly over the list, keeping the order (all when there are not more)
std::vector<Mutant> pick(const std::vector<Mutant>& all, int max);

} // namespace mutate
} // namespace lsl

#endif
