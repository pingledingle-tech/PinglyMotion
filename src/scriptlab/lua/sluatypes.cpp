/*
 * PinglyMotion Script Lab - SLua scripts: the type check
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "sluatypes.h"

#include <algorithm>
#include <memory>
#include <mutex>

#include <QRegularExpression>
#include <QStringList>
#include <cctype>

#ifdef PINGLYMOTION_HAVE_SLUA
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#include "Luau/BuiltinDefinitions.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/FileResolver.h"
#include "Luau/Frontend.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#endif

namespace lsl
{

#ifdef PINGLYMOTION_HAVE_SLUA
namespace
{

// Linden Lab's secondlife.d.luau, built in by CMake from tests/data/lsl-definitions/generated/
const unsigned char DEFINITIONS[] = {
#include "slua_definitions.inc"
};

const char* const MODULE = "script";
// a type check longer than this stops (a very large or tangled script); what was found until then is kept
constexpr double TIME_LIMIT_SECONDS = 5.0;

// the one script being checked
struct OneFile : Luau::FileResolver
{
  std::string source;
  std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override
  {
    if (name != MODULE) return std::nullopt;
    return Luau::SourceCode{source, Luau::SourceCode::Script};
  }
};

// A key argument takes a text too (the sandbox, as LSL turns a string into a key): "id: uuid" in the arguments becomes
// "id: uuid | string", so a key kept as text in a list or in linkset data gives no warning. llcompat takes true and false
// for a number (measured on Aditi: llcompat.GetSubString("abcdef", true, 3) is "bcd"), so there "n: number" becomes
// "n: number | boolean".
std::string replaceType(const std::string& args, const std::string& type, const std::string& wider)
{
  const std::string from = ": " + type;
  std::string out;
  size_t at = 0;
  for (;;)
  {
    const size_t hit = args.find(from, at);
    if (hit == std::string::npos) { out += args.substr(at); break; }
    const size_t after = hit + from.size();
    out += args.substr(at, hit - at);
    if (after < args.size() && args[after] == '?') { out += ": (" + wider + ")?"; at = after + 1; }
    else if (args.compare(after, 2, " |") == 0 || (after < args.size() && (std::isalnum(static_cast<unsigned char>(args[after])) || args[after] == '_')))
    { out += from; at = after; }
    else { out += ": " + wider; at = after; }
  }
  return out;
}

std::string keysTakeText(std::string line, bool compat)
{
  const size_t open = line.find('(');
  const size_t close = line.find(") -> ", open == std::string::npos ? 0 : open);
  if (open == std::string::npos || close == std::string::npos) return line;
  std::string args = replaceType(line.substr(open, close - open), "uuid", "uuid | string");
  if (compat) args = replaceType(args, "number", "number | boolean");
  return line.substr(0, open) + args + line.substr(close);
}

// Every function of the ll and llcompat tables gets Luau's @checked: in nonstrict mode Luau then reports a call that is
// sure to fail (an argument of a type the function never takes), and only that. The definition file does not mark them
// because luau-lsp users mostly use strict mode; the run measured on Aditi agrees (ll.OwnerSay(5) is an error there).
std::string markChecked(const std::string& defs)
{
  std::string out;
  out.reserve(defs.size() + 40000);
  bool inside = false;
  bool compat = false;
  size_t pos = 0;
  while (pos < defs.size())
  {
    size_t end = defs.find('\n', pos);
    if (end == std::string::npos) end = defs.size();
    std::string line = defs.substr(pos, end - pos);
    pos = end + 1;
    if (line == "declare ll: {" || line == "declare llcompat: {")
    {
      inside = true;
      compat = line == "declare llcompat: {";
    }
    else if (inside && line == "}") inside = false;
    else if (inside)
    {
      // "  Name: (args) -> result," or "  Name: @deprecated (..." or "  Name: @[deprecated {...}](..."
      const size_t colon = line.find(": ");
      if (colon != std::string::npos && line.compare(0, 2, "  ") == 0 && line.find_first_not_of(' ') < colon)
      {
        const char next = colon + 2 < line.size() ? line[colon + 2] : '\0';
        if (next == '(' || next == '@')
        {
          line.insert(colon + 2, "@checked ");
          line = keysTakeText(line, compat);
        }
      }
    }
    out += line;
    out += '\n';
  }
  return out;
}

// one type checker with SLua's definitions loaded, kept between checks (loading them takes most of the time)
struct Checker
{
  OneFile files;
  Luau::NullConfigResolver config;   // nonstrict unless the script's first line asks for another mode
  std::unique_ptr<Luau::Frontend> frontend;
  bool ready = false;

  Checker()
  {
    Luau::FrontendOptions options;
    options.runLintChecks = false;   // the script checker has its own lint (sluascript.cpp)
    options.moduleTimeLimitSec = TIME_LIMIT_SECONDS;
    frontend = std::make_unique<Luau::Frontend>(Luau::SolverMode::Old, &files, &config, options);
    Luau::registerBuiltinGlobals(*frontend, frontend->globals);
    const std::string checked = markChecked(std::string(reinterpret_cast<const char*>(DEFINITIONS), sizeof(DEFINITIONS)));
    const std::string_view defs(checked);
    const Luau::LoadDefinitionFileResult loaded =
      frontend->loadDefinitionFile(frontend->globals, frontend->globals.globalScope, defs, "@secondlife", false, false);
    Luau::freeze(frontend->globals.globalTypes);
    ready = loaded.success;
  }
};

std::mutex& checkerMutex()
{
  static std::mutex m;
  return m;
}

Checker& checker()
{
  static Checker c;
  return c;
}

// Luau's message on one line, without its own prefix ("TypeError: ") and with a long type (the whole ll table, a union
// of every event name) shortened
QString message(const Luau::TypeError& e)
{
  QString text = QString::fromStdString(Luau::toString(e)).simplified();
  static const QString prefix = QStringLiteral("TypeError: ");
  if (text.startsWith(prefix)) text = text.mid(prefix.size());
  static const QRegularExpression longType(QStringLiteral("'[^']{100,}'"));
  text.replace(longType, QStringLiteral("(a long type)"));
  if (text.size() > 300) text = text.left(297) + QStringLiteral("...");
  return text;
}

// a text written in the script that is a number ("2", " 2 "): ll takes it where it wants a number (measured on Aditi:
// ll.GetSubString("abcdef", "2", "3") is "bc"), so "expected number, got string" is no fault there
bool numberText(const QStringList& lines, const Luau::Location& at)
{
  if (at.begin.line != at.end.line || int(at.begin.line) >= lines.size()) return false;
  const QString& line = lines[int(at.begin.line)];
  const QString literal = line.mid(int(at.begin.column), int(at.end.column - at.begin.column)).trimmed();
  if (literal.size() < 2 || (literal.front() != QLatin1Char('"') && literal.front() != QLatin1Char('\'')) || literal.back() != literal.front()) return false;
  bool ok = false;
  literal.mid(1, literal.size() - 2).trimmed().toDouble(&ok);
  return ok;
}

} // namespace
#endif

std::vector<Slua::Finding> SluaTypes::check(const QString& source)
{
  std::vector<Slua::Finding> out;
#ifdef PINGLYMOTION_HAVE_SLUA
  std::lock_guard<std::mutex> lock(checkerMutex());
  Checker& c = checker();
  if (!c.ready) return out;
  c.files.source = source.toStdString();
  c.frontend->markDirty(MODULE);
  Luau::CheckResult result;
  try
  {
    result = c.frontend->check(MODULE);
  }
  catch (const std::exception& e)
  {
    // an internal error of the type checker is not the script's fault: say so once and go on
    Slua::Finding f;
    f.code = QStringLiteral("slua-type");
    f.message = QStringLiteral("The type check could not finish (%1); the script was not type checked.").arg(QString::fromUtf8(e.what()));
    out.push_back(f);
    return out;
  }
  const QStringList lines = source.split(QLatin1Char('\n'));
  for (const Luau::TypeError& e : result.errors)
  {
    if (e.moduleName != MODULE) continue;
    const Luau::TypeMismatch* mismatch = Luau::get_if<Luau::TypeMismatch>(&e.data);
    if (mismatch && numberText(lines, e.location)) continue;
    Slua::Finding f;
    f.line = int(e.location.begin.line) + 1;
    f.column = int(e.location.begin.column) + 1;
    f.code = QStringLiteral("slua-type");
    f.message = message(e);
    out.push_back(f);
  }
  if (!result.timeoutHits.empty())
  {
    Slua::Finding f;
    f.code = QStringLiteral("slua-type");
    f.message = QStringLiteral("The type check took more than %1 seconds and was stopped; the rest of the script was not type checked.").arg(TIME_LIMIT_SECONDS);
    out.push_back(f);
  }
  // the frontend keeps the last module; drop it so a large script does not stay in memory
  c.frontend->clearModules({MODULE});
#else
  Q_UNUSED(source);
#endif
  return out;
}

#ifdef PINGLYMOTION_HAVE_SLUA
namespace
{
// a program that links this file (an object library: always linked whole) gets the type check in Slua::check
[[maybe_unused]] const bool registered = (Slua::setTypeCheck(&SluaTypes::check), true);
} // namespace
#endif

} // namespace lsl
