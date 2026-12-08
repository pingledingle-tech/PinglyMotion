/*
 * PinglyMotion Script Lab - SLua scripts: compile and check (WP-20)
 *
 * SLua is Second Life's Lua (Luau). Linden Lab's own SLua engine
 * (https://github.com/secondlife/slua, MIT, the pinned commit of
 * cmake/slua.cmake) parses and compiles the script; a small lint on its syntax
 * tree finds ll functions and event names that SLua does not have, calls with
 * the wrong number of arguments and the removed TRUE and FALSE. The rules come
 * from Linden Lab's definition files through sluadata.h (docs/SLUA_RULES.md).
 *
 * The engine is in the build only with -DPINGLYMOTION_LUA=ON; without it
 * available() is false and every check answers that SLua is not in this build.
 * QtCore only.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef SLUA_SCRIPT_H
#define SLUA_SCRIPT_H

#include <memory>
#include <string>
#include <vector>

#include <QString>
#include <QStringList>

#include "../lsl/parser.h"

namespace lsl
{

// an SLua script compiled to the engine's bytecode
struct SluaProgram
{
  QString source;
  std::string bytecode;
};

namespace Slua
{
  // SLua's own script host (the Executor of the SLua tree, kDefaultMemoryLimit) gives a script 128 KB
  constexpr int MEMORY_LIMIT = 131072;

  // the engine is in this build
  bool available();
  // loads the engine's table of Second Life's functions and constants once (check() and the run call it)
  void initEngine();
  // the commit of Linden Lab's SLua engine in this build (empty without it)
  QString engineCommit();
  // a file name that holds SLua: .luau or .slua (any case)
  bool isSluaFileName(const QString& name);

  struct Finding
  {
    int line = 1;
    int column = 1;
    bool error = false;
    QString code;      // "compile" for an error; a lint id for a warning
    QString message;
  };
  struct CheckResult
  {
    std::vector<Finding> findings;               // errors and warnings, in the order of the source
    std::shared_ptr<const SluaProgram> program;  // null when the script does not compile
    bool ok() const { return program != nullptr; }
  };

  // compiles the script and runs the lint, and the type check when the program has one (setTypeCheck)
  CheckResult check(const QString& source);
  // the type check (src/scriptlab/lua/sluatypes.cpp, Luau.Analysis) registers itself here when a program links it; the
  // test programs that only need the core do not, so they stay small
  using TypeCheck = std::vector<Finding> (*)(const QString& source);
  void setTypeCheck(TypeCheck check);
  // the lint ids check() can give
  QStringList lintIds();

  // as Parser::parse for an SLua script: a Script with one state "default" and no handlers, which the interpreter runs
  // through SluaHost; the errors are the compile errors (no lint)
  Parser::Result parse(const QString& source);

  // the names the engine's ll table has (its own functions and the ones the sandbox adds), sorted; empty without the engine
  QStringList llNames();
}

} // namespace lsl

#endif
