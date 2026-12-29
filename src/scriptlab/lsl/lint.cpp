/*
 * PinglyMotion Script Lab - LSL interpreter: static warnings (lint)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>

#include <QHash>
#include <QSet>

#include "builtins.h"
#include "lint.h"
#include "parser.h"
#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvcommand.h"

namespace lsl
{

namespace
{

// Which functions are pure, deprecated or god-mode (Linden Lab's lsl-definitions, lint_flags.inc by
// tools/gen_lsl_lintflags.py). The idea of the three checks comes from lsl-lsp (Sekkmer, MIT): LSL104, LSL091, LSL090.
struct LintFlags
{
  QSet<QString> pure;
  QSet<QString> god;
  QHash<QString, QString> deprecated;   // name -> the replacement, empty when Linden names none
};

const LintFlags& lintFlags()
{
  static const LintFlags flags = [] {
    LintFlags f;
#define LSL_LINT_PURE(name) f.pure.insert(QStringLiteral(name));
#define LSL_LINT_GOD(name) f.god.insert(QStringLiteral(name));
#define LSL_LINT_DEPRECATED(name, use) f.deprecated.insert(QStringLiteral(name), QStringLiteral(use));
#include "lint_flags.inc"
#undef LSL_LINT_PURE
#undef LSL_LINT_GOD
#undef LSL_LINT_DEPRECATED
    return f;
  }();
  return flags;
}

// the RLV text of llOwnerSay is at most this long when lint puts constant parts together
constexpr int MAX_CONSTANT_TEXT = 4096;

class Linter
{
  public:
    Linter(const Script& script, const QString& source) : m_script(script), m_source(source) {}

    std::vector<LintWarning> run()
    {
      for (const Function& f : m_script.functions) m_functions.insert(f.name, &f);
      for (const State& s : m_script.states) m_states.insert(s.name);
      // what the whole script does, for the checks that need it (job 2 of the 6 Dec script checker list)
      for (const Global& g : m_script.globals)
        if (g.init) scanExpr(*g.init);
      for (const Function& f : m_script.functions) scanStmt(*f.body);
      for (const State& s : m_script.states)
        for (const EventHandler& e : s.events) scanStmt(*e.body);
      for (const Global& g : m_script.globals)
        if (g.init && !m_assigned.contains(g.name)) m_constGlobals.insert(g.name, g.init.get());

      // globals: one scope under all others
      m_scopes.emplace_back();
      for (const Global& g : m_script.globals)
      {
        if (g.init) expr(*g.init);
        declare(g.name, g.line, g.column, Kind::Global, g.type == Type::Key && !g.init);
      }

      for (const Function& f : m_script.functions)
      {
        m_function = f.name;
        m_scopes.emplace_back();
        for (const Param& p : f.params) declare(p.name, f.line, f.column, Kind::Param);
        block(*f.body, false);
        closeScope();
        m_function.clear();
      }

      senderChecks();
      logoutChecks();
      economyCheck();
      for (const State& s : m_script.states)
        for (const EventHandler& e : s.events)
        {
          m_scopes.emplace_back();
          m_event = e.name;
          // event parameters are fixed by LSL, so an unused one is not a mistake
          for (const Param& p : e.params) declare(p.name, e.line, e.column, Kind::EventParam);
          block(*e.body, false);
          closeScope();
          m_event.clear();
        }

      closeScope();   // the globals

      for (const Function& f : m_script.functions)
        if (!m_called.contains(f.name))
          warn(f.line, f.column, "unused-function", "The function " + f.name + " is never called.");

      // by place; warnings at the same place keep the order they were found in
      std::stable_sort(m_warnings.begin(), m_warnings.end(), [](const LintWarning& a, const LintWarning& b) {
        if (a.line != b.line) return a.line < b.line;
        return a.column < b.column;
      });
      if (int(m_warnings.size()) > Lint::MAX_WARNINGS) m_warnings.resize(size_t(Lint::MAX_WARNINGS));
      return std::move(m_warnings);
    }

  private:
    enum class Kind { Global, Param, EventParam, Local };

    struct Variable
    {
      QString name;
      int line = 0;
      int column = 0;
      Kind kind = Kind::Local;
      bool read = false;
      bool written = false;
      bool emptyKey = false;     // a key declared without a start value: it starts as "", not NULL_KEY
      bool keyWarned = false;
    };

    const Script& m_script;
    const QString m_source;   // the text of the script when known: lets the empty-block checks see a comment inside
    QHash<QString, const Function*> m_functions;
    QSet<QString> m_states;
    QSet<QString> m_called;
    QSet<QString> m_deprecatedSeen;
    QSet<QString> m_godSeen;
    QString m_function;   // the function being looked at, empty in an event
    QString m_event;      // the event being looked at, empty in a function
    QSet<QString> m_assigned;                    // every variable name the script assigns somewhere
    QSet<QString> m_calledAnywhere;              // every function name the script calls somewhere
    bool m_changesState = false;                 // a "state x;" anywhere: a state change removes the listeners
    QHash<QString, const Expr*> m_constGlobals;  // globals never assigned after their start value
    bool m_listenLeakWarned = false;
    // OpenCollar test round 2, gap 5: names compared with "" in the || or && chain being looked at; such a key is
    // tested for both start values (k == NULL_KEY || k == ""), so key-not-null stays quiet for it there
    QSet<QString> m_emptyGuarded;
    // pinglyscript list of 11 Dec, item 5: names compared with "" anywhere in the script (pre-pass). A script that tests a key
    // against "" somewhere knows that it can be empty, so a NULL_KEY test of it elsewhere (often after it was set) is no mistake
    QSet<QString> m_emptyComparedAnywhere;
    // OpenCollar test round 3 (19 Dec 2026): names the script sets to "" itself (k = ""). Such a key is "" on purpose
    // after that, so a test of it against NULL_KEY alone is a mistake even when it is compared with "" elsewhere
    // (OpenCollar's oc_capture sets g_kExpireFor to "" in one place and NULL_KEY in another, and its timer only stops
    // on NULL_KEY)
    QSet<QString> m_emptyAssigned;
    bool m_lengthCheck = false;   // the condition being looked at is "if (a != b) return ...;" (list-compare)
    std::vector<std::vector<Variable>> m_scopes;
    std::vector<LintWarning> m_warnings;

    void warn(int line, int column, const QString& id, const QString& message)
    {
      // a hard cap while collecting, so a huge script cannot grow the list without end
      if (int(m_warnings.size()) >= 4 * Lint::MAX_WARNINGS) return;
      m_warnings.push_back(LintWarning{std::max(line, 1), std::max(column, 1), id, message});
    }

    Variable* find(const QString& name)
    {
      for (auto scope = m_scopes.rbegin(); scope != m_scopes.rend(); ++scope)
        for (auto it = scope->rbegin(); it != scope->rend(); ++it)
          if (it->name == name) return &*it;
      return nullptr;
    }

    void declare(const QString& name, int line, int column, Kind kind, bool emptyKey = false)
    {
      if (kind != Kind::Global)
      {
        if (const Variable* outer = find(name))
        {
          const QString what = outer->kind == Kind::Global ? "the global variable" : "the variable";
          warn(line, column, "shadowed",
               QString("%1 hides %2 of the same name declared on line %3.").arg(name, what).arg(outer->line));
        }
      }
      Variable v;
      v.name = name;
      v.line = line;
      v.column = column;
      v.kind = kind;
      v.emptyKey = emptyKey;
      m_scopes.back().push_back(v);
    }

    void closeScope()
    {
      for (const Variable& v : m_scopes.back())
      {
        if (v.read) continue;
        const QString how = v.written ? "is set but never read" : "is never used";
        switch (v.kind)
        {
          case Kind::Global: warn(v.line, v.column, "unused-global", "The global variable " + v.name + " " + how + "."); break;
          case Kind::Local: warn(v.line, v.column, "unused-local", "The local variable " + v.name + " " + how + "."); break;
          case Kind::Param:
            warn(v.line, v.column, "unused-param", "The parameter " + v.name + " of " + m_function + " " + how + ".");
            break;
          case Kind::EventParam: break;
        }
      }
      m_scopes.pop_back();
    }

    // true when the statement never lets control go on to the next one
    static bool terminates(const Stmt& s)
    {
      switch (s.kind)
      {
        case StmtKind::Return:
        case StmtKind::State:
        case StmtKind::Jump:
          return true;
        case StmtKind::Block:
          // a label after the statement that ends the block is a place a jump may land
          for (const auto& child : s.body)
            if (terminates(*child)) return !containsLabelAfter(s, child.get());
          return false;
        case StmtKind::If:
          return s.body.size() == 2 && terminates(*s.body[0]) && terminates(*s.body[1]);
        default:
          return false;
      }
    }

    static bool containsLabel(const Stmt& s)
    {
      if (s.kind == StmtKind::Label) return true;
      for (const auto& child : s.body)
        if (containsLabel(*child)) return true;
      return false;
    }

    static bool containsLabelAfter(const Stmt& block, const Stmt* after)
    {
      bool past = false;
      for (const auto& child : block.body)
      {
        if (past && containsLabel(*child)) return true;
        if (child.get() == after) past = true;
      }
      return false;
    }

    void block(const Stmt& s, bool newScope)
    {
      if (newScope) m_scopes.emplace_back();
      bool dead = false;     // control cannot reach this point
      bool warned = false;   // this stretch of dead code has its warning
      for (const auto& child : s.body)
      {
        if (child->kind == StmtKind::Label || containsLabel(*child)) dead = false;
        else if (dead && !warned && child->kind != StmtKind::Empty)
        {
          warn(child->line, child->column, "unreachable", "This code never runs: it comes after a return, jump or state change.");
          warned = true;
        }
        stmt(*child);
        if (!dead && terminates(*child))
        {
          dead = true;
          warned = false;
        }
      }
      if (newScope) closeScope();
    }

    void condition(const Expr& e)
    {
      if (e.kind == ExprKind::Assign && e.op == "=")
        warn(e.line, e.column, "assign-in-condition", "This condition assigns with =; write == to compare.");
      expr(e);
    }

    // ------------------------------------------------ who may control the script (WP-08 task 37)

    struct Use
    {
      QSet<QString> names;   // names read
      QSet<QString> calls;   // functions called
      bool rlv = false;      // llOwnerSay of a text that starts with "@"
      bool state = false;    // a state change
    };

    static void use(const Expr& e, Use& u)
    {
      if (e.kind == ExprKind::Name) u.names.insert(e.name);
      if (e.kind == ExprKind::Call)
      {
        u.calls.insert(e.name);
        if (e.name == QLatin1String("llOwnerSay") && !e.args.empty())
        {
          const Expr* first = e.args[0].get();
          while (first->kind == ExprKind::Binary) first = first->args[0].get();
          if (first->kind == ExprKind::Literal && first->value.type == Type::String && first->value.s.startsWith('@')) u.rlv = true;
        }
      }
      for (const auto& a : e.args) use(*a, u);
    }

    static void use(const Stmt& s, Use& u)
    {
      if (s.kind == StmtKind::State) u.state = true;
      if (s.expr) use(*s.expr, u);
      for (const auto& e : s.init) use(*e, u);
      for (const auto& e : s.step) use(*e, u);
      for (const auto& b : s.body) use(*b, u);
    }

    // every llListen call of the script, and whether it filters by the speaker's key (a third argument that is not
    // "" or NULL_KEY)
    void listens(const Expr& e, int& total, int& byKey) const
    {
      if (e.kind == ExprKind::Call && e.name == QLatin1String("llListen") && e.args.size() == 4)
      {
        ++total;
        Value id;
        if (!constValue(*e.args[2], id) || !(id.s.isEmpty() || id.s == QLatin1String("00000000-0000-0000-0000-000000000000"))) ++byKey;
      }
      for (const auto& a : e.args) listens(*a, total, byKey);
    }

    void listens(const Stmt& s, int& total, int& byKey) const
    {
      if (s.expr) listens(*s.expr, total, byKey);
      for (const auto& e : s.init) listens(*e, total, byKey);
      for (const auto& e : s.step) listens(*e, total, byKey);
      for (const auto& b : s.body) listens(*b, total, byKey);
    }

    // a listen handler that never looks at who spoke, in a script whose llListen calls do not filter by key, and that does
    // what only the owner should make it do: anyone (and any object) on that channel controls the script
    void senderChecks()
    {
      int total = 0, byKey = 0;
      for (const Function& f : m_script.functions) listens(*f.body, total, byKey);
      for (const State& st : m_script.states)
        for (const EventHandler& e : st.events) listens(*e.body, total, byKey);
      if (total == 0 || byKey == total) return;
      static const QStringList strong = {"llMessageLinked", "llGiveInventory", "llGiveInventoryList", "llGiveMoney", "llTransferLindenDollars", "llDie",
                                         "llSetScriptState", "llResetOtherScript", "llLinksetDataWrite", "llLinksetDataDelete", "llLinksetDataReset",
                                         "llRequestPermissions", "llAttachToAvatar", "llDetachFromAvatar", "llSetRemoteScriptAccessPin"};
      for (const State& st : m_script.states)
        for (const EventHandler& e : st.events)
        {
          if (e.name != QLatin1String("listen") || e.params.size() != 4) continue;
          Use u;
          use(*e.body, u);
          if (u.names.contains(e.params[1].name) || u.names.contains(e.params[2].name)) continue;
          // functions called from the handler count as part of it (one level)
          QString does;
          if (u.rlv) does = "sends RLV commands";
          else if (u.state) does = "changes state";
          for (const QString& name : strong)
            if (does.isEmpty() && u.calls.contains(name)) does = "calls " + name;
          if (does.isEmpty())
            for (const QString& called : u.calls)
              if (const Function* f = m_functions.value(called))
              {
                Use inner;
                use(*f->body, inner);
                if (inner.rlv) does = "sends RLV commands (in " + called + ")";
                for (const QString& name : strong)
                  if (does.isEmpty() && inner.calls.contains(name)) does = "calls " + name + " (in " + called + ")";
                if (!does.isEmpty()) break;
              }
          if (does.isEmpty()) continue;
          warn(e.line, e.column, "listen-no-sender-check",
               "The listen handler " + does + " but never looks at who spoke (" + e.params[1].name + " or " + e.params[2].name +
               "), and llListen does not filter by key: anyone, or any object, on that channel can control the script. "
               "Check llGetOwnerKey(" + e.params[2].name + ") == llGetOwner(), or give llListen the speaker's key.");
        }
    }

    // 18 Dec 2026, the owner's third chat log: a locked cuff told its key holder "removed while locked" after each relog,
    // with no detach. Which side of a condition on the attach handler's key means "detached": +1 when the condition is
    // true for NULL_KEY (id == NULL_KEY), -1 when it is true for an avatar (id, id != NULL_KEY), 0 when unknown
    static int detachSide(const Expr& c, const QString& id)
    {
      auto isId = [&](const Expr& e) { return e.kind == ExprKind::Name && e.name == id; };
      auto isNull = [](const Expr& e)
      {
        return (e.kind == ExprKind::Name && e.name == QLatin1String("NULL_KEY")) ||
               (e.kind == ExprKind::Literal && (e.value.s.isEmpty() || e.value.s == QLatin1String("00000000-0000-0000-0000-000000000000")));
      };
      if (isId(c)) return -1;
      if (c.kind == ExprKind::Binary && c.args.size() == 2 && (c.op == QLatin1String("==") || c.op == QLatin1String("!=")))
      {
        const bool pair = (isId(*c.args[0]) && isNull(*c.args[1])) || (isNull(*c.args[0]) && isId(*c.args[1]));
        if (pair) return c.op == QLatin1String("==") ? 1 : -1;
      }
      return 0;
    }

    // the statements of the detach branches of a handler (if (id == NULL_KEY) ... / if (id) ... else ...)
    static void detachBranches(const Stmt& s, const QString& id, std::vector<const Stmt*>& out)
    {
      if (s.kind == StmtKind::If && s.expr)
      {
        const int side = detachSide(*s.expr, id);
        if (side > 0 && !s.body.empty()) out.push_back(s.body[0].get());
        if (side < 0 && s.body.size() > 1) out.push_back(s.body[1].get());
        if (side != 0) return;
      }
      for (const auto& b : s.body) detachBranches(*b, id, out);
    }

    // the first call in s (and in the functions it calls, two levels deep) that tells someone else: an instant message
    // or llRegionSayTo, an e-mail or an HTTP request; "" when there is none
    QString tellsOthers(const Expr& e, const QString& in, int depth) const
    {
      if (e.kind == ExprKind::Call)
      {
        const bool toSomeone = e.name == QLatin1String("llInstantMessage") || e.name == QLatin1String("llRegionSayTo");
        if (toSomeone || e.name == QLatin1String("llEmail") || e.name == QLatin1String("llHTTPRequest"))
          return "calls " + e.name + (in.isEmpty() ? QString() : " (in " + in + ")");
        if (depth < 2)
          if (const Function* f = m_functions.value(e.name))
          {
            const QString found = tellsOthers(*f->body, e.name, depth + 1);
            if (!found.isEmpty()) return found;
          }
      }
      for (const auto& a : e.args)
      {
        const QString found = tellsOthers(*a, in, depth);
        if (!found.isEmpty()) return found;
      }
      return QString();
    }

    QString tellsOthers(const Stmt& s, const QString& in, int depth) const
    {
      if (s.expr)
      {
        const QString found = tellsOthers(*s.expr, in, depth);
        if (!found.isEmpty()) return found;
      }
      for (const auto& e : s.init)
      {
        const QString found = tellsOthers(*e, in, depth);
        if (!found.isEmpty()) return found;
      }
      for (const auto& e : s.step)
      {
        const QString found = tellsOthers(*e, in, depth);
        if (!found.isEmpty()) return found;
      }
      for (const auto& b : s.body)
      {
        const QString found = tellsOthers(*b, in, depth);
        if (!found.isEmpty()) return found;
      }
      return QString();
    }

    // an attach handler whose detach branch tells someone (an instant message, llRegionSayTo, an e-mail or an HTTP request)
    // without ever asking whether the wearer is still in the region: attach(NULL_KEY) may come at a logout as well (the
    // Second Life wiki: scripts should expect it), and an unfinished detach event finishes at the next login, so the key
    // holder gets a false "removed while locked"
    void logoutChecks()
    {
      static const QStringList presence = {"llGetAgentSize", "llGetAgentInfo", "llGetAgentList", "llRequestAgentData", "llGetObjectDetails"};
      for (const State& st : m_script.states)
        for (const EventHandler& e : st.events)
        {
          if (e.name != QLatin1String("attach") || e.params.size() != 1) continue;
          std::vector<const Stmt*> branches;
          detachBranches(*e.body, e.params[0].name, branches);
          if (branches.empty()) continue;
          Use all;
          use(*e.body, all);
          for (const QString& called : all.calls.values())
            if (const Function* f = m_functions.value(called)) use(*f->body, all);
          bool checks = false;
          for (const QString& name : presence) checks = checks || all.calls.contains(name);
          if (checks) continue;
          QString does;
          for (const Stmt* b : branches)
          {
            does = tellsOthers(*b, QString(), 0);
            if (!does.isEmpty()) break;
          }
          if (does.isEmpty()) continue;
          warn(e.line, e.column, "attach-logout",
               "When the object is taken off, the attach handler " + does + ", but it never checks whether the wearer is still in the "
               "region. attach(NULL_KEY) can also come at a logout, and an unfinished detach event finishes at the next login, so a "
               "locked restraint may tell its key holder \"removed while locked\" after a relog. Check llGetAgentSize(llGetOwner()) != "
               "ZERO_VECTOR first, or remember the lock and decide at the next attach.");
        }
    }

    // ------------------------------------------------ the whole-script facts (pre-pass)

    void scanExpr(const Expr& e)
    {
      if ((e.kind == ExprKind::Assign || e.kind == ExprKind::IncDec) && !e.args.empty()) m_assigned.insert(e.args[0]->name);
      if (e.kind == ExprKind::Call) m_calledAnywhere.insert(e.name);
      if (e.kind == ExprKind::Assign && e.op == QLatin1String("=") && e.args.size() == 2 && e.args[0]->kind == ExprKind::Name &&
          isEmptyText(*e.args[1]))
        m_emptyAssigned.insert(e.args[0]->name);
      if (e.kind == ExprKind::Binary && (e.op == "==" || e.op == "!=") && e.args.size() == 2)
        for (int side = 0; side < 2; ++side)
          if (e.args[size_t(side)]->kind == ExprKind::Name && isEmptyText(*e.args[size_t(1 - side)]))
            m_emptyComparedAnywhere.insert(e.args[size_t(side)]->name);
      for (const auto& a : e.args) scanExpr(*a);
    }

    void scanStmt(const Stmt& s)
    {
      if (s.kind == StmtKind::State) m_changesState = true;
      // a local of the same name as a global hides it; assigning the local must not make the global look changed,
      // but a name that is declared again is simply not treated as a constant (safe side)
      if (s.kind == StmtKind::Declare) m_assigned.insert(s.name);
      if (s.expr) scanExpr(*s.expr);
      for (const auto& e : s.init) scanExpr(*e);
      for (const auto& e : s.step) scanExpr(*e);
      for (const auto& b : s.body) scanStmt(*b);
    }

    // the value of an expression the script can never change: a literal, an LSL constant (PUBLIC_CHANNEL, NULL_KEY),
    // a minus before one, or a global that is never assigned after its start value
    bool constValue(const Expr& e, Value& out, int depth = 0) const
    {
      if (depth > 8) return false;
      switch (e.kind)
      {
        case ExprKind::Literal:
          out = e.value;
          return true;
        case ExprKind::Name:
        {
          if (const Variable* v = const_cast<Linter*>(this)->find(e.name))
          {
            if (v->kind != Kind::Global) return false;
            const auto it = m_constGlobals.constFind(e.name);
            return it != m_constGlobals.constEnd() && constValue(**it, out, depth + 1);
          }
          if (const BuiltinConstant* c = Builtins::constant(e.name)) { out = c->value; return true; }
          return false;
        }
        case ExprKind::Unary:
          if (e.op == "-" && constValue(*e.args[0], out, depth + 1))
          {
            if (out.type == Type::Integer) { out.i = -out.i; return true; }
            if (out.type == Type::Float) { out.f[0] = -out.f[0]; return true; }
          }
          return false;
        default:
          return false;
      }
    }

    // the entries of a list the script can never change: a [ ... ] literal, or a global that is one and is never assigned
    const Expr* constList(const Expr& e) const
    {
      if (e.kind == ExprKind::ListLit) return &e;
      if (e.kind != ExprKind::Name) return nullptr;
      const Variable* v = const_cast<Linter*>(this)->find(e.name);
      if (!v || v->kind != Kind::Global) return nullptr;
      const auto it = m_constGlobals.constFind(e.name);
      return it != m_constGlobals.constEnd() && (*it)->kind == ExprKind::ListLit ? *it : nullptr;
    }

    static double number(const Value& v) { return v.type == Type::Integer ? double(v.i) : double(v.f[0]); }

    static QString numberText(double d) { return QString::number(d, 'g', 6); }

    // ------------------------------------------------ the checks for common Second Life mistakes (job 2 of the 6 Dec list)

    void dialogChecks(const Expr& e)
    {
      if (e.args.size() != 4) return;
      Value message;
      if (constValue(*e.args[1], message) && message.type == Type::String && message.s.isEmpty())
        warn(e.args[1]->line, e.args[1]->column, "dialog-message",
             "llDialog with an empty message: Second Life shows the error \"llDialog: must supply a message\" instead of the menu.");
      const Expr* list = constList(*e.args[2]);
      if (!list) return;
      if (list->args.size() > 12)
        warn(e.args[2]->line, e.args[2]->column, "dialog-buttons",
             QString("llDialog gets %1 buttons; Second Life allows at most 12 and shows the error \"button list too long\" instead of the menu.")
               .arg(list->args.size()));
      for (size_t i = 0; i < list->args.size(); ++i)
      {
        const Expr& item = *list->args[i];
        Value v;
        if (!constValue(item, v)) continue;
        QString why;
        if (v.type != Type::String) why = QString("button %1 is not text").arg(i + 1);
        else if (v.s.isEmpty()) why = QString("button %1 is empty").arg(i + 1);
        else if (v.s.toUtf8().size() > 24)
          why = QString("the button \"%1\" is %2 bytes long, more than 24").arg(shorten(v.s)).arg(v.s.toUtf8().size());
        if (why.isEmpty()) continue;
        warn(item.line, item.column, "dialog-button-label",
             "In llDialog " + why + ": Second Life refuses the whole menu and shows a script error.");
        break;   // Second Life stops at the first bad button too
      }
    }

    void listenChecks(const Expr& e)
    {
      if (e.args.size() != 4) return;
      Value channel, name, id;
      if (constValue(*e.args[0], channel) && channel.type == Type::Integer && channel.i == 0 &&
          constValue(*e.args[1], name) && name.s.isEmpty() &&
          constValue(*e.args[2], id) && (id.s.isEmpty() || id.s == QLatin1String("00000000-0000-0000-0000-000000000000")))
        warn(e.line, e.column, "listen-channel-zero",
             "llListen on channel 0 (public chat) with no name or key filter hears every word said nearby, which costs the region time. "
             "Use a private channel, or give the speaker's key.");
      // a listener opened in an event that runs again and again, in a script that never removes one: each run adds one
      // until the limit of 65, then the script stops with an error
      static const QSet<QString> once = {"state_entry", "state_exit", "on_rez", "attach"};
      if (m_listenLeakWarned || m_event.isEmpty() || once.contains(m_event)) return;
      if (m_calledAnywhere.contains(QStringLiteral("llListenRemove")) || m_calledAnywhere.contains(QStringLiteral("llResetScript")) || m_changesState) return;
      m_listenLeakWarned = true;
      warn(e.line, e.column, "listen-leak",
           "llListen in " + m_event + " opens a new listener every time it runs, and the script never calls llListenRemove: "
           "after 65 listeners the script stops with an error. Keep the handle and remove it, or open the listener once in state_entry.");
    }

    void timerChecks(const Expr& e)
    {
      Value v;
      if (e.name == QLatin1String("llSetTimerEvent") && e.args.size() == 1 && constValue(*e.args[0], v) &&
          (v.type == Type::Integer || v.type == Type::Float) && number(v) > 0.0 && number(v) < 0.05)
        warn(e.line, e.column, "timer-too-fast",
             "llSetTimerEvent(" + numberText(number(v)) + "): Second Life runs a script at most about 45 times a second, so a timer under "
             "0.05 seconds cannot keep up and only adds load. Use 0.1 seconds or more if you can.");
      if (e.name == QLatin1String("llSensorRepeat") && e.args.size() == 6 && constValue(*e.args[5], v) &&
          (v.type == Type::Integer || v.type == Type::Float) && number(v) > 0.0 && number(v) < 1.0)
        warn(e.args[5]->line, e.args[5]->column, "sensor-too-fast",
             "llSensorRepeat every " + numberText(number(v)) + " seconds: a sensor is one of the heaviest calls, and under 1 second it slows "
             "the region. Use 1 second or more, or llGetAgentList to find avatars.");
    }

    // Plan "scriptgrense" S5 (19 Dec 2026): a script whose only event besides state_entry is link_message just waits for
    // another script of the same object. Every script takes a script slot of the region, so such helpers are the first to
    // merge into the script that sends the messages. Information only: a helper kept for its own memory or for a delay
    // (a script sleeps alone) is a fine reason, which is why this is judged on the events and nothing else.
    void economyCheck()
    {
      const EventHandler* link = nullptr;
      for (const State& s : m_script.states)
        for (const EventHandler& e : s.events)
        {
          if (e.name == QLatin1String("link_message")) { if (!link) link = &e; }
          else if (e.name != QLatin1String("state_entry")) return;
        }
      if (!link) return;
      // a helper that is split off on purpose (its own memory, a script that must not wait for another) says so in a comment
      if (m_source.contains(QLatin1String("pinglyscript-ignore: script-economy"))) return;
      warn(link->line, link->column, "script-economy",
           "This script only waits for link messages from another script. Every script uses one of the region's script slots: "
           "if the object holds several scripts like this, merge them into the script that sends the messages.");
    }

    // A call used as a statement whose answer is thrown away, when the function only gives back a value:
    // llListInsertList(l, x, -1); changes nothing, the new list is lost. Only pure functions of the definitions.
    void mustUse(const Expr& e)
    {
      if (e.kind != ExprKind::Call || m_functions.contains(e.name) || !lintFlags().pure.contains(e.name)) return;
      warn(e.line, e.column, "must-use-result",
           e.name + " only gives back a new value and changes nothing, so the call does nothing when the answer is thrown away. "
           "Put the result in a variable: x = " + e.name + "(...);");
    }

    // A block with no statement and no comment. A comment is looked for in the source text, from the { to its }.
    bool emptyBlock(const Stmt& block) const
    {
      if (!block.body.empty()) return false;
      if (m_source.isEmpty()) return true;
      // the offset of line/column (1-based)
      int offset = 0;
      for (int l = 1; l < block.line; ++l)
      {
        offset = m_source.indexOf(QLatin1Char('\n'), offset);
        if (offset < 0) return true;
        ++offset;
      }
      offset += block.column - 1;
      const int close = m_source.indexOf(QLatin1Char('}'), offset);
      if (close < 0 || offset >= m_source.size()) return true;
      const QString inside = m_source.mid(offset, close - offset);
      return !inside.contains(QLatin1String("//")) && !inside.contains(QLatin1String("/*"));
    }

    void body(const Stmt& s, const QString& what)
    {
      if (s.kind == StmtKind::Empty)
        warn(s.line, s.column, "empty-body", "The " + what + " has an empty body: the ; right after it ends it.");
      stmt(s);
    }

    void stmt(const Stmt& s)
    {
      switch (s.kind)
      {
        case StmtKind::Block:
          block(s, true);
          break;
        case StmtKind::Declare:
          if (s.expr) expr(*s.expr);
          declare(s.name, s.line, s.column, Kind::Local, s.declType == Type::Key && !s.expr);
          if (s.expr) m_scopes.back().back().written = true;
          break;
        case StmtKind::Expression:
          expr(*s.expr);
          mustUse(*s.expr);
          break;
        case StmtKind::If:
        {
          // OpenCollar test round 3: "if (a != b) return FALSE;" is the usual quick check that two lists have the same
          // length before their items are compared, so list-compare stays quiet for it
          const Stmt* then = s.body[0].get();
          while (then && then->kind == StmtKind::Block && !then->body.empty()) then = then->body[0].get();
          m_lengthCheck = s.expr->kind == ExprKind::Binary && s.expr->op == QLatin1String("!=") && then && then->kind == StmtKind::Return;
          condition(*s.expr);
          m_lengthCheck = false;
          body(*s.body[0], "if");
          if (s.body[0]->kind == StmtKind::Block && emptyBlock(*s.body[0]))
            warn(s.body[0]->line, s.body[0]->column, "empty-if-body", "The if has an empty block: nothing happens when the condition is true.");
          if (s.body.size() > 1)
          {
            if (s.body[1]->kind == StmtKind::Block && emptyBlock(*s.body[1]))
              warn(s.body[1]->line, s.body[1]->column, "empty-else-body", "The else has an empty block: remove it.");
            stmt(*s.body[1]);
          }
          break;
        }
        case StmtKind::While:
          condition(*s.expr);
          body(*s.body[0], "while loop");
          break;
        case StmtKind::DoWhile:
          stmt(*s.body[0]);
          condition(*s.expr);
          break;
        case StmtKind::For:
          for (const auto& e : s.init) expr(*e);
          if (s.expr) condition(*s.expr);
          for (const auto& e : s.step) expr(*e);
          body(*s.body[0], "for loop");
          break;
        case StmtKind::Return:
          if (s.expr) expr(*s.expr);
          break;
        case StmtKind::State:
        case StmtKind::Jump:
        case StmtKind::Label:
        case StmtKind::Empty:
          break;
      }
    }

    static bool isZero(const Expr& e)
    {
      if (e.kind != ExprKind::Literal) return false;
      if (e.value.type == Type::Integer) return e.value.i == 0;
      if (e.value.type == Type::Float) return e.value.f[0] == 0.0f;
      return false;
    }

    static bool isEmptyList(const Expr& e) { return e.kind == ExprKind::ListLit && e.args.empty(); }

    void target(const Expr& t, bool alsoRead)
    {
      if (Variable* v = find(t.name))
      {
        v->written = true;
        if (alsoRead) v->read = true;
      }
    }

    void expr(const Expr& e)
    {
      switch (e.kind)
      {
        case ExprKind::Literal:
          break;
        case ExprKind::Name:
        case ExprKind::Member:
          if (Variable* v = find(e.name)) v->read = true;
          break;
        case ExprKind::Assign:
        {
          const Expr& t = *e.args[0];
          const Expr& value = *e.args[1];
          expr(value);
          // a.x = 1 keeps the other parts of a, so it counts as using a
          target(t, e.op != "=" || t.kind == ExprKind::Member);
          if (e.op == "=" && t.kind == value.kind && (t.kind == ExprKind::Name || t.kind == ExprKind::Member) &&
              t.name == value.name && t.member == value.member)
            warn(e.line, e.column, "self-assign", t.name + " is set to itself, which does nothing.");
          // 29 Dec 2026: the one compound assignment the compiler lets through although an integer cannot hold a float (Linden
          // Lab's own script checker tailslide warns about it, W_INT_FLOAT_MUL_ASSIGN, and says why)
          if (e.op == "*=" && t.type == Type::Integer && value.type == Type::Float)
            warn(e.line, e.column, "integer-times-float",
                 t.name + " is an integer: *= with a float compiles, but it does not work as you would expect, and in Second Life the script "
                 "stops with an error if the answer of this *= is used. Write " + t.name + " = (integer)(" + t.name + " * ...);");
          if ((e.op == "/=" || e.op == "%=") && isZero(value))
            warn(e.line, e.column, "divide-by-zero", "Dividing by zero stops the script with a math error.");
          break;
        }
        case ExprKind::IncDec:
          target(*e.args[0], true);
          break;
        case ExprKind::Binary:
        {
          QSet<QString> saved;
          const bool chain = e.op == "||" || e.op == "&&";
          if (chain)
          {
            saved = m_emptyGuarded;
            collectEmptyCompared(e, e.op);
          }
          for (const auto& a : e.args) expr(*a);
          if (chain) m_emptyGuarded = saved;
          if ((e.op == "==" || e.op == "!=") && e.args[0]->type == Type::List && e.args[1]->type == Type::List &&
              !isEmptyList(*e.args[0]) && !isEmptyList(*e.args[1]) && !(m_lengthCheck && e.op == QLatin1String("!=")))
            warn(e.line, e.column, "list-compare", e.op + " between two lists only compares their lengths, not what they hold.");
          if (e.op == "==" || e.op == "!=") keyAgainstNull(e);
          if ((e.op == "/" || e.op == "%") && isZero(*e.args[1]) &&
              (e.args[0]->type == Type::Integer || e.args[0]->type == Type::Float || e.args[0]->type == Type::Vector ||
               e.args[0]->type == Type::Rotation))
            warn(e.line, e.column, "divide-by-zero", "Dividing by zero stops the script with a math error.");
          break;
        }
        case ExprKind::Call:
          for (const auto& a : e.args) expr(*a);
          call(e);
          break;
        case ExprKind::VectorLit:
        case ExprKind::RotationLit:
        case ExprKind::ListLit:
        case ExprKind::Unary:
        case ExprKind::Cast:
          for (const auto& a : e.args) expr(*a);
          break;
      }
    }

    static bool isEmptyText(const Expr& e)
    {
      return e.kind == ExprKind::Literal && (e.value.type == Type::String || e.value.type == Type::Key) && e.value.s.isEmpty();
    }

    // the names compared with "" (== or !=) anywhere in this chain of the same || or && operator
    void collectEmptyCompared(const Expr& e, const QString& chainOp)
    {
      if (e.kind != ExprKind::Binary || e.args.size() != 2) return;
      if (e.op == chainOp)
      {
        collectEmptyCompared(*e.args[0], chainOp);
        collectEmptyCompared(*e.args[1], chainOp);
        return;
      }
      if (e.op != "==" && e.op != "!=") return;
      for (int side = 0; side < 2; ++side)
        if (e.args[size_t(side)]->kind == ExprKind::Name && isEmptyText(*e.args[size_t(1 - side)]))
          m_emptyGuarded.insert(e.args[size_t(side)]->name);
    }

    // OpenCollar stress test, 6 Dec 2026 (new warning 1): "key k;" starts as the empty key "", not NULL_KEY, so
    // k == NULL_KEY is FALSE and k != NULL_KEY is TRUE until k is set; "if (k)" is FALSE for both
    void keyAgainstNull(const Expr& e)
    {
      for (int side = 0; side < 2; ++side)
      {
        const Expr& a = *e.args[size_t(side)];
        const Expr& b = *e.args[size_t(1 - side)];
        if (a.kind != ExprKind::Name || b.kind != ExprKind::Name || b.name != QLatin1String("NULL_KEY")) continue;
        Variable* v = find(a.name);
        const bool setEmpty = m_emptyAssigned.contains(a.name);
        if (!v || !v->emptyKey || v->keyWarned || m_emptyGuarded.contains(a.name) || (m_emptyComparedAnywhere.contains(a.name) && !setEmpty))
          continue;
        v->keyWarned = true;
        const QString value = e.op == QLatin1String("==") ? QStringLiteral("FALSE") : QStringLiteral("TRUE");
        if (setEmpty)
          warn(e.line, e.column, "key-not-null",
               QString("%1 has no start value and the script also sets it to \"\" (%1 = \"\"), so it can be an empty key, not "
                       "NULL_KEY: then %1 %2 NULL_KEY is %3. Use one empty value everywhere (NULL_KEY), or test it with if (%1), "
                       "which is FALSE for both.")
                 .arg(a.name, e.op, value));
        else
          warn(e.line, e.column, "key-not-null",
               QString("%1 has no start value, so it starts as an empty key (\"\"), not NULL_KEY: until it is set, %1 %2 NULL_KEY is %3. "
                       "Declare it as key %1 = NULL_KEY; or test it with if (%1), which is FALSE for both.")
                 .arg(a.name, e.op, value));
      }
    }

    void call(const Expr& e)
    {
      if (m_functions.contains(e.name))
      {
        // a function that only calls itself is still never called
        if (e.name != m_function) m_called.insert(e.name);
        return;
      }
      const BuiltinFunction* b = Builtins::function(e.name);
      if (!b) return;
      const LintFlags& flags = lintFlags();
      const auto dep = flags.deprecated.constFind(e.name);
      if ((b->deprecated || dep != flags.deprecated.constEnd()) && !m_deprecatedSeen.contains(e.name))
      {
        m_deprecatedSeen.insert(e.name);
        const QString use = dep != flags.deprecated.constEnd() ? dep.value() : QString();
        warn(e.line, e.column, "deprecated",
             e.name + " is deprecated in Second Life" + (use.isEmpty() ? QString(".") : "; use " + use + " instead."));
      }
      // only a Linden or a god can use these: in Second Life the call does nothing for anyone else
      if (flags.god.contains(e.name) && !m_godSeen.contains(e.name))
      {
        m_godSeen.insert(e.name);
        warn(e.line, e.column, "god-mode",
             e.name + " works only for a Linden or a god: in a normal region the call does nothing (the script still compiles).");
      }
      if (e.name == QLatin1String("llOwnerSay") && e.args.size() == 1) rlv(*e.args[0]);
      if (e.name == QLatin1String("llDialog")) dialogChecks(e);
      if (e.name == QLatin1String("llListen")) listenChecks(e);
      if (e.name == QLatin1String("llSetTimerEvent") || e.name == QLatin1String("llSensorRepeat")) timerChecks(e);
    }

    // The constant start of a string expression: a literal, or literals joined with +.
    // complete is true when the whole expression is constant.
    static void constantPrefix(const Expr& e, QString& out, bool& complete)
    {
      if (e.kind == ExprKind::Literal && e.value.type == Type::String)
      {
        out += e.value.s;
        complete = true;
      }
      else if (e.kind == ExprKind::Binary && e.op == "+" && e.type == Type::String)
      {
        constantPrefix(*e.args[0], out, complete);
        if (complete && out.size() <= MAX_CONSTANT_TEXT) constantPrefix(*e.args[1], out, complete);
        else complete = false;
      }
      else
        complete = false;
    }

    void rlv(const Expr& arg)
    {
      QString text;
      bool complete = false;
      constantPrefix(arg, text, complete);
      if (!text.startsWith(QLatin1Char('@')) || text.size() > MAX_CONSTANT_TEXT) return;
      // the place of the text: its first part, not the + between the parts
      const Expr* first = &arg;
      while (first->kind == ExprKind::Binary) first = first->args[0].get();
      const int line = first->line;
      const int column = first->column;

      if (complete)
      {
        const Rlv::ParseResult parsed = Rlv::parseLine(text);
        if (!parsed.ok())
        {
          warn(line, column, "rlv-syntax", "RLV text \"" + shorten(text) + "\": " + parsed.error + ".");
          return;
        }
        for (const Rlv::Command& c : parsed.commands) rlvCommand(c, line, column);
        return;
      }

      // only the start is constant: check the commands that are complete, and the
      // behaviour name of the last one when it ends before the changing part
      const QStringList pieces = text.mid(1).toLower().split(QLatin1Char(','));
      for (int i = 0; i + 1 < pieces.size(); ++i)
        if (!pieces[i].isEmpty()) rlvCommand(Rlv::parseCommand(pieces[i]), line, column);
      const QString last = pieces.last();
      int end = -1;
      for (int i = 0; i < last.size() && end < 0; ++i)
        if (last[i] == QLatin1Char(':') || last[i] == QLatin1Char('=')) end = i;
      if (end > 0)
      {
        const QString behaviour = last.left(end);
        if (behaviour != QLatin1String("clear") && !Rlv::findBehaviour(behaviour))
        {
          const QString near = Rlv::nearestName(behaviour);
          warn(line, column, "rlv-unknown", "@" + shorten(last) + "...: " + shorten(behaviour) + " is not an RLV command. "
                                              + (near.isEmpty() ? QStringLiteral("Check the spelling.") : "Did you mean " + near + "?"));
        }
      }
    }

    void rlvCommand(const Rlv::Command& c, int line, int column)
    {
      if (c.valid && c.type == Rlv::ParamType::Clear) return;
      const Rlv::Behaviour* b = c.valid ? Rlv::findBehaviour(c.behaviour) : nullptr;
      // judge it in the viewer family that knows it: RLVa (the default standard), RLV-only names in plain RLV
      const Rlv::Mode mode = b && b->dialect == Rlv::Dialect::RlvOnly ? Rlv::Mode::Rlv : Rlv::Mode::Rlva;
      // plain words with a fix, starting with "@<command>: " (lane 1, job R3)
      QString message = Rlv::plainProblem(c, mode);
      if (message.isEmpty())
      {
        // accepted as the null key, but it blocks nothing (OpenCollar stress test, 6 Dec 2026, item 13)
        const QString noKey = Rlv::nullKeyNote(c, mode);
        if (!noKey.isEmpty()) warn(line, column, "rlv-no-key", noKey);
        return;
      }
      const QString head = QStringLiteral("@") + c.text;
      if (c.text.size() > 60 && message.startsWith(head)) message = QStringLiteral("@") + shorten(c.text) + message.mid(head.size());
      const char* id = !c.valid ? "rlv-syntax" : !b ? "rlv-unknown" : "rlv-param";
      warn(line, column, id, message);
    }

    static QString shorten(const QString& text)
    {
      return text.size() > 60 ? text.left(60) + "..." : text;
    }
};

} // namespace

namespace Lint
{

std::vector<LintWarning> lintScript(const Script& script, const QString& source)
{
  Linter linter(script, source);
  return linter.run();
}

Result lint(const QString& source)
{
  Result result;
  Parser::Result parsed = Parser::parse(source);
  result.errors = std::move(parsed.errors);
  if (parsed.script && result.errors.empty()) result.warnings = lintScript(*parsed.script, source);
  return result;
}

QStringList ids()
{
  return {"unused-local",   "unused-param", "unused-global", "unused-function", "shadowed",  "unreachable",
          "assign-in-condition", "empty-body", "self-assign", "list-compare", "divide-by-zero", "deprecated",
          "rlv-syntax", "rlv-unknown", "rlv-param", "rlv-no-key", "dialog-buttons", "dialog-button-label", "dialog-message",
          "listen-channel-zero", "listen-leak", "timer-too-fast", "sensor-too-fast", "key-not-null", "listen-no-sender-check",
          "attach-logout", "must-use-result", "god-mode", "script-economy", "integer-times-float", "empty-if-body", "empty-else-body"};
}

} // namespace Lint

} // namespace lsl
