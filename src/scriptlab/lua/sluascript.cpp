/*
 * PinglyMotion Script Lab - SLua scripts: compile and check (WP-20)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "sluascript.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <set>

#include "../lsl/builtins.h"
#include "../lsl/lexer.h"
#include "../lsl/sluadata.h"

#ifdef PINGLYMOTION_HAVE_SLUA
// Linden Lab's SLua engine (not our code: its own warnings are not ours to fix)
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif
#include "Luau/Ast.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"
#include "Luau/LSLBuiltins.h"
#include "Luau/Parser.h"
#include "lua.h"
#include "luacode.h"
#include "lualib.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#endif

namespace lsl
{

namespace
{

#ifdef PINGLYMOTION_HAVE_SLUA
// every LSL function of Linden Lab's definitions (the table of sluadata.h); only the engine build asks
QStringList definitionFunctions()
{
  static const QStringList names = [] {
    QStringList out;
#define SLUA_FUNCTION(name, flags, mask) out << QStringLiteral(name);
#define SLUA_EVENT(name, flags)
#define SLUA_UUID_CONSTANT(name)
#include "../lsl/slua_data.inc"
#undef SLUA_FUNCTION
#undef SLUA_EVENT
#undef SLUA_UUID_CONSTANT
    return out;
  }();
  return names;
}


// the functions the engine itself puts in its ll table (pure list, string and math functions), without "ll"
QStringList engineLlNames()
{
  static const QStringList names = [] {
    QStringList out;
    Slua::initEngine();
    lua_State* L = luaL_newstate();
    if (!L) return out;
    static lua_SLRuntimeState state;
    state.slIdentifier = LUA_SL_IDENTIFIER;
    lua_setthreaddata(L, &state);
    luaL_openlibs(L);
    luaopen_sl(L, 0);
    luaopen_ll(L, 0);
    lua_pop(L, 1);
    lua_getglobal(L, "ll");
    lua_pushnil(L);
    while (lua_next(L, -2) != 0)
    {
      if (lua_type(L, -2) == LUA_TSTRING) out << QString::fromUtf8(lua_tostring(L, -2));
      lua_pop(L, 1);
    }
    lua_close(L);
    return out;
  }();
  return names;
}

// "did you mean": the name of the candidates that is the same without regard to case, else the nearest by edit distance
// (one change for a short name, two for a longer one); empty when nothing is near. The idea comes from the way language servers
// suggest names (20 Dec 2026, docs/SLUA_LSP_LESSONS.md); no code of them is used.
QString nearestName(const QString& name, const QStringList& candidates)
{
  if (name.size() < 3) return QString();
  const QString lower = name.toLower();
  for (const QString& c : candidates)
    if (c.toLower() == lower && c != name) return c;
  const int limit = name.size() <= 5 ? 1 : 2;
  int best = limit + 1;
  QString found;
  for (const QString& c : candidates)
  {
    if (qAbs(c.size() - name.size()) > limit) continue;
    // Levenshtein distance with one row
    QVector<int> row(name.size() + 1);
    for (int j = 0; j <= name.size(); ++j) row[j] = j;
    for (int i = 1; i <= c.size(); ++i)
    {
      int diagonal = row[0];
      row[0] = i;
      for (int j = 1; j <= name.size(); ++j)
      {
        const int above = row[j];
        row[j] = std::min({row[j] + 1, row[j - 1] + 1, diagonal + (c[i - 1] == name[j - 1] ? 0 : 1)});
        diagonal = above;
      }
    }
    if (row[name.size()] < best) { best = row[name.size()]; found = c; }
  }
  return found;
}

Slua::Finding finding(const Luau::Location& at, bool error, const QString& code, const QString& message)
{
  Slua::Finding f;
  f.line = int(at.begin.line) + 1;
  f.column = int(at.begin.column) + 1;
  f.error = error;
  f.code = code;
  f.message = message;
  return f;
}

QString text(const char* s) { return QString::fromUtf8(s); }

// the locals that are assigned somewhere in the script (first pass of the lint)
class AssignedLocals : public Luau::AstVisitor
{
public:
  std::set<Luau::AstLocal*>& assigned;
  explicit AssignedLocals(std::set<Luau::AstLocal*>& out) : assigned(out) {}

  bool visit(Luau::AstStatAssign* node) override
  {
    for (size_t i = 0; i < node->vars.size; ++i) mark(node->vars.data[i]);
    return true;
  }
  bool visit(Luau::AstStatCompoundAssign* node) override { mark(node->var); return true; }
  bool visit(Luau::AstStatFunction* node) override { mark(node->name); return true; }

private:
  void mark(Luau::AstExpr* e)
  {
    if (Luau::AstExprLocal* l = e->as<Luau::AstExprLocal>()) assigned.insert(l->local);
  }
};

// the lint: walks the syntax tree once
class Lint : public Luau::AstVisitor
{
public:
  std::vector<Slua::Finding> found;

  bool visit(Luau::AstExprGlobal* node) override
  {
    const QString name = text(node->name.value);
    if (name == QLatin1String("TRUE") || name == QLatin1String("FALSE"))
      found.push_back(finding(node->location, false, "slua-removed",
                              QStringLiteral("%1 does not exist in SLua (it is nil there). Write %2.").arg(name, name == QLatin1String("TRUE") ? "true" : "false")));
    return true;
  }

  // nil given to pairs, ipairs or a for-in loop (20 Dec 2026, from the slua-lsp comparison): a literal nil, or a local that is
  // declared without a value (or with nil) and never assigned anywhere in the script, so it is nil at every use. Only that
  // sure case is reported: a local that is assigned somewhere may be filled in time, and the lint cannot follow that.
  std::set<Luau::AstLocal*> assigned;
  std::set<Luau::AstLocal*> nilLocals;

  bool visit(Luau::AstStatLocal* node) override
  {
    for (size_t i = 0; i < node->vars.size; ++i)
    {
      bool isNil = false;
      if (i < node->values.size)
        isNil = node->values.data[i]->is<Luau::AstExprConstantNil>();
      else
      {
        Luau::AstExpr* last = node->values.size ? node->values.data[node->values.size - 1] : nullptr;
        isNil = !last || !(last->is<Luau::AstExprCall>() || last->is<Luau::AstExprVarargs>());
      }
      if (isNil && !assigned.count(node->vars.data[i])) nilLocals.insert(node->vars.data[i]);
    }
    return true;
  }

  bool visit(Luau::AstStatForIn* node) override
  {
    if (node->values.size == 1 && isNil(node->values.data[0]))
      found.push_back(finding(node->values.data[0]->location, false, "slua-nil-iterate", QStringLiteral("This loop goes over nil, so it fails when it runs.")));
    return true;
  }

  bool visit(Luau::AstExprCall* node) override
  {
    if (Luau::AstExprGlobal* fn = node->func->as<Luau::AstExprGlobal>())
    {
      const QString fname = text(fn->name.value);
      if ((fname == QLatin1String("pairs") || fname == QLatin1String("ipairs")) && node->args.size >= 1 && isNil(node->args.data[0]))
        found.push_back(finding(node->args.data[0]->location, false, "slua-nil-iterate", QStringLiteral("%1 gets nil here, so it fails when it runs.").arg(fname)));
    }
    Luau::AstExprIndexName* index = node->func->as<Luau::AstExprIndexName>();
    if (!index) return true;
    Luau::AstExprGlobal* table = index->expr->as<Luau::AstExprGlobal>();
    if (!table) return true;
    const QString tableName = text(table->name.value);
    const QString member = text(index->index.value);
    if (!node->self && (tableName == QLatin1String("ll") || tableName == QLatin1String("llcompat")))
      checkLlCall(node, index, tableName, member);
    else if (node->self && tableName == QLatin1String("LLEvents") && (member == QLatin1String("on") || member == QLatin1String("once") || member == QLatin1String("off")))
      checkEvent(node);
    return true;
  }

private:
  bool isNil(Luau::AstExpr* e) const
  {
    if (e->is<Luau::AstExprConstantNil>()) return true;
    Luau::AstExprLocal* l = e->as<Luau::AstExprLocal>();
    return l && nilLocals.count(l->local);
  }

  void checkLlCall(Luau::AstExprCall* node, Luau::AstExprIndexName* index, const QString& tableName, const QString& member)
  {
    const QString lslName = QStringLiteral("ll") + member;
    const SluaFunction* f = SluaData::function(lslName);
    const bool compat = tableName == QLatin1String("llcompat");
    const bool engine = engineLlNames().contains(member);
    if (!engine && (!f || !f->has(compat ? SluaFunction::InLlcompat : SluaFunction::InLl)))
    {
      if (f && !compat && f->has(SluaFunction::Removed))
      {
        QString hint = QStringLiteral("use llcompat.%1 for the LSL way").arg(member);
        if (member == QLatin1String("SetTimerEvent")) hint = QStringLiteral("use LLTimers:every(seconds, function) or LLTimers:once(...), or llcompat.SetTimerEvent");
        found.push_back(finding(index->indexLocation, false, "slua-removed", QStringLiteral("ll.%1 is not in SLua's ll table: %2.").arg(member, hint)));
      }
      else
      {
        QString message = QStringLiteral("There is no function %1.%2 in SLua.").arg(tableName, member);
        const QString near = nearestName(member, Slua::llNames());
        if (!near.isEmpty()) message += QStringLiteral(" Did you mean %1.%2?").arg(tableName, near);
        found.push_back(finding(index->indexLocation, false, "slua-unknown-function", message));
      }
      return;
    }
    const BuiltinFunction* b = Builtins::function(lslName);
    if (!b) return;
    // a last argument that is a call or ... can give any number of values
    if (node->args.size > 0)
    {
      Luau::AstExpr* last = node->args.data[node->args.size - 1];
      if (last->is<Luau::AstExprCall>() || last->is<Luau::AstExprVarargs>()) return;
    }
    const int want = int(b->args.size());
    const int got = int(node->args.size);
    if (got != want)
      found.push_back(finding(node->location, false, "slua-arguments",
                              QStringLiteral("%1.%2 takes %3 argument%4 (%5), but gets %6.")
                                .arg(tableName, member).arg(want).arg(want == 1 ? "" : "s").arg(b->argNames.join(", ")).arg(got)));
  }

  void checkEvent(Luau::AstExprCall* node)
  {
    if (node->args.size < 1) return;
    Luau::AstExprConstantString* s = node->args.data[0]->as<Luau::AstExprConstantString>();
    if (!s) return;
    const QString name = QString::fromUtf8(s->value.data, int(s->value.size));
    const SluaEvent* e = SluaData::event(name);
    if (e && e->has(SluaEvent::InLlEvents)) return;
    if (e && e->has(SluaEvent::Removed))
      found.push_back(finding(s->location, false, "slua-removed",
                              QStringLiteral("SLua has no %1 event: the code at the top of the script runs when the script starts.").arg(name)));
    else if (name == QLatin1String("timer"))
      found.push_back(finding(s->location, false, "slua-unknown-event", QStringLiteral("SLua has no timer event for LLEvents: use LLTimers:every(seconds, function).")));
    else
    {
      QStringList events;
      for (const QString& n : SluaData::eventNames())
      {
        const SluaEvent* known = SluaData::event(n);
        if (known && known->has(SluaEvent::InLlEvents)) events << n;
      }
      QString message = QStringLiteral("SLua's LLEvents has no event named \"%1\".").arg(name);
      const QString near = nearestName(name, events);
      if (!near.isEmpty()) message += QStringLiteral(" Did you mean \"%1\"?").arg(near);
      found.push_back(finding(s->location, false, "slua-unknown-event", message));
    }
  }
};

Luau::CompileOptions compileOptions()
{
  Luau::CompileOptions o;
  o.optimizationLevel = 1;
  o.debugLevel = 1;   // line numbers for the run-time errors
  o.typeInfoLevel = 1;
  // SLua's constants (PERMISSION_DEBIT, ...) folded in, as Second Life's compiler does
  o.libraryMemberConstantCb = &luauSL_lookup_constant_cb;
  return o;
}

#endif

} // namespace

namespace Slua
{

namespace
{
  std::atomic<TypeCheck>& typeCheckSlot()
  {
    static std::atomic<TypeCheck> slot{nullptr};
    return slot;
  }
  // used only when the SLua engine is in the build (PINGLYMOTION_LUA=ON)
  [[maybe_unused]] TypeCheck registeredTypeCheck() { return typeCheckSlot().load(); }
}

void setTypeCheck(TypeCheck check)
{
  typeCheckSlot().store(check);
}

void initEngine()
{
#ifdef PINGLYMOTION_HAVE_SLUA
  // the engine's table of Second Life's functions and constants (its embedded builtins): the compiler folds the constants in
  // and the run gives them to the script as globals
  static std::once_flag once;
  std::call_once(once, [] { luauSL_init_global_builtins(nullptr); });
#endif
}

bool available()
{
#ifdef PINGLYMOTION_HAVE_SLUA
  return true;
#else
  return false;
#endif
}

QString engineCommit()
{
#ifdef PINGLYMOTION_SLUA_COMMIT
  return QStringLiteral(PINGLYMOTION_SLUA_COMMIT);
#else
  return QString();
#endif
}

bool isSluaFileName(const QString& name)
{
  return name.endsWith(QLatin1String(".luau"), Qt::CaseInsensitive) || name.endsWith(QLatin1String(".slua"), Qt::CaseInsensitive)
         || name.endsWith(QLatin1String(".lua"), Qt::CaseInsensitive);  // 20 Dec 2026: plain .lua is SLua too (the LSL files never end so)
}

QStringList lintIds()
{
  return {"slua-unknown-function", "slua-removed", "slua-arguments", "slua-unknown-event", "slua-nil-iterate", "slua-type"};
}

QStringList llNames()
{
#ifdef PINGLYMOTION_HAVE_SLUA
  QStringList out = engineLlNames();
  for (const QString& name : definitionFunctions())
  {
    const SluaFunction* f = SluaData::function(name);
    if (f && f->has(SluaFunction::InLl) && Builtins::function(name) && !out.contains(name.mid(2))) out << name.mid(2);
  }
  out.sort();
  return out;
#else
  return QStringList();
#endif
}

CheckResult check(const QString& source)
{
  CheckResult r;
  if (!available())
  {
    r.findings.push_back(Finding{1, 1, true, "compile", QStringLiteral("SLua is not in this build of the script checker (it was built without the SLua engine, PINGLYMOTION_LUA).")});
    return r;
  }
  if (source.size() > Lexer::MAX_SOURCE_CHARS)
  {
    r.findings.push_back(Finding{1, 1, true, "compile", QStringLiteral("The script is too long (at most %1 characters).").arg(Lexer::MAX_SOURCE_CHARS)});
    return r;
  }
#ifdef PINGLYMOTION_HAVE_SLUA
  initEngine();
  const std::string utf8 = source.toStdString();
  Luau::Allocator allocator;
  Luau::AstNameTable names(allocator);
  Luau::ParseOptions parseOptions;
  Luau::ParseResult parsed = Luau::Parser::parse(utf8.data(), utf8.size(), names, allocator, parseOptions);
  for (const Luau::ParseError& e : parsed.errors) r.findings.push_back(finding(e.getLocation(), true, "compile", text(e.getMessage().c_str())));
  if (!parsed.errors.empty()) return r;

  std::string bytecode;
  try
  {
    Luau::BytecodeBuilder builder;
    Luau::compileOrThrow(builder, parsed, names, compileOptions());
    bytecode = builder.getBytecode();
  }
  catch (const Luau::CompileError& e)
  {
    r.findings.push_back(finding(e.getLocation(), true, "compile", text(e.what())));
    return r;
  }

  Lint lint;
  {
    AssignedLocals first(lint.assigned);
    parsed.root->visit(&first);
  }
  parsed.root->visit(&lint);
  r.findings = lint.found;
  // Luau's type check with Linden Lab's definitions: what would go wrong when the script runs (warnings)
  // (a line the lint already reported, a removed name or an unknown ll function or event, is not reported twice: the lint
  // says it in plainer words)
  const TypeCheck typeCheck = registeredTypeCheck();
  for (Finding& f : typeCheck ? typeCheck(source) : std::vector<Finding>())
  {
    const bool twice = std::any_of(lint.found.begin(), lint.found.end(), [&](const Finding& l) { return l.line == f.line; });
    if (!twice) r.findings.push_back(std::move(f));
  }
  std::stable_sort(r.findings.begin(), r.findings.end(), [](const Finding& a, const Finding& b) {
    return a.line != b.line ? a.line < b.line : a.column < b.column;
  });
  auto program = std::make_shared<SluaProgram>();
  program->source = source;
  program->bytecode = bytecode;
  r.program = program;
#endif
  return r;
}

Parser::Result parse(const QString& source)
{
  Parser::Result out;
  const CheckResult checked = check(source);
  for (const Finding& f : checked.findings)
    if (f.error) out.errors.push_back(Diagnostic{f.line, f.column, f.message});
  if (!checked.ok()) return out;
  auto script = std::make_unique<Script>();
  State state;
  state.name = QStringLiteral("default");
  script->states.push_back(std::move(state));
  script->tokens = 0;   // the code is counted in the engine's own memory (the loaded bytecode)
  script->slua = checked.program;
  out.script = std::move(script);
  return out;
}

} // namespace Slua

} // namespace lsl
