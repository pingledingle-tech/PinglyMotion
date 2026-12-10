/*
 * PinglyMotion Script Lab - LSL interpreter: the checker
 *
 * Resolves names and types the way the Second Life compiler does (split out of
 * parser.cpp, behaviour unchanged). The syntax parser stays in parser.cpp.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QHash>
#include <QSet>

#include "builtins.h"
#include "parser.h"
#include "parser_internal.h"

namespace lsl
{

namespace
{

// "an integer", "a float", ...
QString aType(Type type)
{
  const QString name = typeName(type);
  if (name.isEmpty()) return "nothing";
  return (name[0] == 'i' ? "an " : "a ") + name;
}

// ================================================================ checker

class Checker
{
  public:
    Checker(Script& script, std::vector<Diagnostic>& errors, std::vector<Diagnostic>& warnings)
      : m_script(script), m_errors(errors), m_warnings(warnings) {}

    void run()
    {
      // functions first: they may be called before they are defined
      for (const Function& f : m_script.functions)
      {
        if (Builtins::function(f.name) || Builtins::constant(f.name))
          error(f.line, f.column, "\"" + f.name + "\" is a built-in LSL name and cannot be used for a function.");
        else if (m_functions.contains(f.name))
          error(f.line, f.column, "The function " + f.name + " is defined twice.");
        else
          m_functions.insert(f.name, &f);
      }
      for (const State& s : m_script.states)
      {
        if (m_states.contains(s.name)) error(s.line, s.column, "The state " + s.name + " is defined twice.");
        m_states.insert(s.name);
      }

      for (Global& g : m_script.globals)
      {
        if (Builtins::constant(g.name) || Builtins::function(g.name))
          error(g.line, g.column, "\"" + g.name + "\" is a built-in LSL name and cannot be used for a variable.");
        else if (m_globals.contains(g.name) || m_functions.contains(g.name))
          error(g.line, g.column, "The name " + g.name + " is already used.");
        if (g.init)
        {
          m_inGlobalInit = true;
          const Type t = check(*g.init);
          m_inGlobalInit = false;
          if (t != Type::Void && !assignable(t, g.type))
            error(g.init->line, g.init->column, "Cannot set the " + typeName(g.type) + " " + g.name + " to " + aType(t) + ".");
        }
        m_globals.insert(g.name, g.type);
      }

      for (Function& f : m_script.functions)
      {
        m_returnType = f.returnType;
        m_inFunction = true;
        m_scopes.clear();
        m_labels.clear();
        collectLabels(*f.body, f.body.get());
        pushScope();
        for (const Param& p : f.params) declare(p.name, p.type, f.line, f.column);
        checkStmt(*f.body);
        popScope();
        if (f.returnType != Type::Void && !alwaysReturns(*f.body))
          error(f.line, f.column, "The function " + f.name + " does not return a value on every path.");
      }

      for (State& s : m_script.states)
      {
        QSet<QString> seen;
        if (s.events.empty())
          error(s.line, s.column, "The state " + s.name + " has no events; LSL needs at least one.");
        for (EventHandler& e : s.events)
        {
          const BuiltinEvent* info = Builtins::event(e.name);
          if (!info)
            error(e.line, e.column, "\"" + e.name + "\" is not an LSL event.");
          else
          {
            bool match = info->args.size() == e.params.size();
            for (size_t i = 0; match && i < e.params.size(); ++i) match = info->args[i] == e.params[i].type;
            if (!match)
            {
              QStringList want;
              for (Type t : info->args) want << typeName(t);
              error(e.line, e.column, "The event " + e.name + " takes (" + want.join(", ") + ").");
            }
            if (!Parser::eventIsRaised(e.name))
              warning(e.line, e.column, "The event " + e.name + " is valid LSL, but the Script Lab sandbox does not raise it yet.");
          }
          if (seen.contains(e.name)) error(e.line, e.column, "The event " + e.name + " is defined twice in the state " + s.name + ".");
          seen.insert(e.name);

          m_returnType = Type::Void;
          m_inFunction = false;
          m_scopes.clear();
          m_labels.clear();
          collectLabels(*e.body, e.body.get());
          pushScope();
          for (const Param& p : e.params) declare(p.name, p.type, e.line, e.column);
          checkStmt(*e.body);
          popScope();
        }
      }
    }

  private:
    Script& m_script;
    std::vector<Diagnostic>& m_errors;
    std::vector<Diagnostic>& m_warnings;
    QHash<QString, const Function*> m_functions;
    QSet<QString> m_states;
    QHash<QString, Type> m_globals;
    std::vector<QHash<QString, Type>> m_scopes;
    // label name -> the blocks that contain it (where a jump to it may come from)
    QHash<QString, const Stmt*> m_labels;
    std::vector<const Stmt*> m_blocks;     // blocks around the statement being checked
    Type m_returnType = Type::Void;
    bool m_inFunction = false;
    bool m_inGlobalInit = false;
    QSet<QString> m_warnedFunctions;

    void error(int line, int column, const QString& message)
    {
      if (int(m_errors.size()) < Parser::MAX_ERRORS) m_errors.push_back(Diagnostic{line, column, message});
    }
    void warning(int line, int column, const QString& message)
    {
      if (int(m_warnings.size()) < Parser::MAX_ERRORS) m_warnings.push_back(Diagnostic{line, column, message});
    }

    void pushScope() { m_scopes.emplace_back(); }
    void popScope() { m_scopes.pop_back(); }

    void declare(const QString& name, Type type, int line, int column)
    {
      if (Builtins::constant(name) || Builtins::function(name))
        error(line, column, "\"" + name + "\" is a built-in LSL name and cannot be used for a variable.");
      else if (m_scopes.back().contains(name))
        error(line, column, "The variable " + name + " is declared twice in the same block.");
      m_scopes.back().insert(name, type);
    }

    bool lookup(const QString& name, Type& type) const
    {
      for (auto it = m_scopes.rbegin(); it != m_scopes.rend(); ++it)
        if (it->contains(name)) { type = it->value(name); return true; }
      if (m_globals.contains(name)) { type = m_globals.value(name); return true; }
      return false;
    }

    void collectLabels(const Stmt& s, const Stmt* block)
    {
      if (s.kind == StmtKind::Label)
      {
        if (m_labels.contains(s.name)) error(s.line, s.column, "The label " + s.name + " is used twice.");
        if (!block) error(s.line, s.column, "The sandbox needs a label to stand directly in a block { }.");
        m_labels.insert(s.name, block);
      }
      for (const auto& child : s.body)
        if (child) collectLabels(*child, s.kind == StmtKind::Block ? &s : nullptr);
    }

    static bool assignable(Type from, Type to)
    {
      if (from == to) return true;
      if (from == Type::Integer && to == Type::Float) return true;
      if ((from == Type::String && to == Type::Key) || (from == Type::Key && to == Type::String)) return true;
      return false;
    }

    static bool alwaysReturns(const Stmt& s)
    {
      switch (s.kind)
      {
        case StmtKind::Return: return true;
        case StmtKind::Block:
          for (const auto& child : s.body) if (alwaysReturns(*child)) return true;
          return false;
        case StmtKind::If:
          return s.body.size() == 2 && alwaysReturns(*s.body[0]) && alwaysReturns(*s.body[1]);
        default:
          return false;
      }
    }

    void checkCondition(Expr& e)
    {
      if (check(e) == Type::Void) error(e.line, e.column, "This condition has no value.");
    }

    void checkStmt(Stmt& s)
    {
      switch (s.kind)
      {
        case StmtKind::Block:
          m_blocks.push_back(&s);
          pushScope();
          for (auto& child : s.body) checkStmt(*child);
          popScope();
          m_blocks.pop_back();
          break;
        case StmtKind::Declare:
          if (s.expr)
          {
            const Type t = check(*s.expr);
            if (t != Type::Void && !assignable(t, s.declType))
              error(s.expr->line, s.expr->column, "Cannot set the " + typeName(s.declType) + " " + s.name + " to " + aType(t) + ".");
            else if (t == Type::Void)
              error(s.expr->line, s.expr->column, "This has no value to put in " + s.name + ".");
          }
          declare(s.name, s.declType, s.line, s.column);
          break;
        case StmtKind::Expression:
          check(*s.expr);
          break;
        case StmtKind::If:
          checkCondition(*s.expr);
          for (auto& child : s.body) checkStmt(*child);
          break;
        case StmtKind::While:
        case StmtKind::DoWhile:
          checkCondition(*s.expr);
          checkStmt(*s.body[0]);
          break;
        case StmtKind::For:
          for (auto& e : s.init) check(*e);
          if (s.expr) checkCondition(*s.expr);
          for (auto& e : s.step) check(*e);
          checkStmt(*s.body[0]);
          break;
        case StmtKind::Return:
          if (s.expr)
          {
            const Type t = check(*s.expr);
            if (m_returnType == Type::Void)
              error(s.line, s.column, m_inFunction ? "This function has no return type, so it cannot return a value."
                                                   : "An event cannot return a value.");
            else if (!assignable(t, m_returnType))
              error(s.expr->line, s.expr->column, "This returns " + aType(t) + ", but the function returns " + typeName(m_returnType) + ".");
          }
          else if (m_returnType != Type::Void)
            error(s.line, s.column, "This function must return " + aType(m_returnType) + ".");
          break;
        case StmtKind::State:
          if (m_inFunction) error(s.line, s.column, "A function cannot change the state; change it in an event.");
          else if (!m_states.contains(s.name)) error(s.line, s.column, "There is no state named " + s.name + ".");
          break;
        case StmtKind::Jump:
        {
          if (!m_labels.contains(s.name)) { error(s.line, s.column, "There is no label @" + s.name + " to jump to."); break; }
          const Stmt* target = m_labels.value(s.name);
          bool reachable = false;
          for (const Stmt* b : m_blocks) if (b == target) reachable = true;
          if (!reachable)
            error(s.line, s.column, "The sandbox can only jump to a label in the same block or a block around the jump.");
          break;
        }
        case StmtKind::Label:
        case StmtKind::Empty:
          break;
      }
    }

    static bool numeric(Type t) { return t == Type::Integer || t == Type::Float; }
    static bool stringy(Type t) { return t == Type::String || t == Type::Key; }

  public:
    // the type of a binary operation; Void when LSL does not allow it
    static Type binaryType(const QString& op, Type l, Type r)
    {
      if (l == Type::Void || r == Type::Void) return Type::Void;
      if (op == "&&" || op == "||" || op == "&" || op == "|" || op == "^" || op == "<<" || op == ">>")
        return (l == Type::Integer && r == Type::Integer) ? Type::Integer : Type::Void;
      if (op == "==" || op == "!=")
      {
        if (numeric(l) && numeric(r)) return Type::Integer;
        if (stringy(l) && stringy(r)) return Type::Integer;
        if (l == r) return Type::Integer;   // vector, rotation, list
        return Type::Void;
      }
      if (op == "<" || op == ">" || op == "<=" || op == ">=")
        return (numeric(l) && numeric(r)) ? Type::Integer : Type::Void;
      if (op == "+")
      {
        if (l == Type::List || r == Type::List) return Type::List;
        if (l == Type::Integer && r == Type::Integer) return Type::Integer;
        if (numeric(l) && numeric(r)) return Type::Float;
        if (l == Type::String && r == Type::String) return Type::String;
        if (l == Type::Vector && r == Type::Vector) return Type::Vector;
        if (l == Type::Rotation && r == Type::Rotation) return Type::Rotation;
        return Type::Void;
      }
      if (op == "-")
      {
        if (l == Type::Integer && r == Type::Integer) return Type::Integer;
        if (numeric(l) && numeric(r)) return Type::Float;
        if (l == Type::Vector && r == Type::Vector) return Type::Vector;
        if (l == Type::Rotation && r == Type::Rotation) return Type::Rotation;
        return Type::Void;
      }
      if (op == "*")
      {
        if (l == Type::Integer && r == Type::Integer) return Type::Integer;
        if (numeric(l) && numeric(r)) return Type::Float;
        if (l == Type::Vector && r == Type::Vector) return Type::Float;   // dot product
        if ((l == Type::Vector && numeric(r)) || (numeric(l) && r == Type::Vector)) return Type::Vector;
        if (l == Type::Vector && r == Type::Rotation) return Type::Vector;
        if (l == Type::Rotation && r == Type::Rotation) return Type::Rotation;
        return Type::Void;
      }
      if (op == "/")
      {
        if (l == Type::Integer && r == Type::Integer) return Type::Integer;
        if (numeric(l) && numeric(r)) return Type::Float;
        if (l == Type::Vector && numeric(r)) return Type::Vector;
        if (l == Type::Vector && r == Type::Rotation) return Type::Vector;
        if (l == Type::Rotation && r == Type::Rotation) return Type::Rotation;
        return Type::Void;
      }
      if (op == "%")
      {
        if (l == Type::Integer && r == Type::Integer) return Type::Integer;
        if (l == Type::Vector && r == Type::Vector) return Type::Vector;   // cross product
        return Type::Void;
      }
      return Type::Void;
    }

    static bool castAllowed(Type from, Type to)
    {
      if (from == Type::Void) return false;
      if (from == to) return true;
      switch (to)
      {
        case Type::String:
        case Type::List: return true;
        case Type::Integer:
        case Type::Float: return numeric(from) || from == Type::String;
        case Type::Key: return stringy(from);
        case Type::Vector:
        case Type::Rotation: return from == Type::String;
        case Type::Void: return false;
      }
      return false;
    }

  private:
    Type checkTarget(const Expr& target)
    {
      Type t = Type::Void;
      if (Builtins::constant(target.name))
      {
        error(target.line, target.column, target.name + " is a constant and cannot be changed.");
        return Type::Void;
      }
      if (!lookup(target.name, t))
      {
        error(target.line, target.column, "The variable " + target.name + " is not declared.");
        return Type::Void;
      }
      if (target.kind == ExprKind::Member)
      {
        if (t != Type::Vector && t != Type::Rotation)
        {
          error(target.line, target.column, target.name + " is " + aType(t) + "; only vectors and rotations have .x .y .z.");
          return Type::Void;
        }
        if (t == Type::Vector && target.member == 3)
        {
          error(target.line, target.column, "A vector has no .s; only rotations do.");
          return Type::Void;
        }
        return Type::Float;
      }
      return t;
    }

    Type check(Expr& e)
    {
      e.type = checkInner(e);
      return e.type;
    }

    Type checkInner(Expr& e)
    {
      switch (e.kind)
      {
        case ExprKind::Literal:
          return e.value.type;
        case ExprKind::Name:
        {
          if (const BuiltinConstant* c = Builtins::constant(e.name)) return c->value.type;
          Type t;
          if (!lookup(e.name, t))
          {
            if (m_functions.contains(e.name) || Builtins::function(e.name))
              error(e.line, e.column, e.name + " is a function; call it with ( ).");
            else
              error(e.line, e.column, "The variable " + e.name + " is not declared.");
            return Type::Void;
          }
          return t;
        }
        case ExprKind::Member:
        {
          Type t;
          if (!lookup(e.name, t)) { error(e.line, e.column, "The variable " + e.name + " is not declared."); return Type::Void; }
          if (t != Type::Vector && t != Type::Rotation)
          {
            error(e.line, e.column, e.name + " is " + aType(t) + "; only vectors and rotations have .x .y .z.");
            return Type::Void;
          }
          if (t == Type::Vector && e.member == 3) { error(e.line, e.column, "A vector has no .s; only rotations do."); return Type::Void; }
          return Type::Float;
        }
        case ExprKind::VectorLit:
        case ExprKind::RotationLit:
          for (auto& part : e.args)
          {
            const Type t = check(*part);
            if (!numeric(t)) error(part->line, part->column, "Each part of a vector or rotation must be a number.");
          }
          return e.kind == ExprKind::VectorLit ? Type::Vector : Type::Rotation;
        case ExprKind::ListLit:
          for (auto& item : e.args)
          {
            const Type t = check(*item);
            if (t == Type::List) error(item->line, item->column, "A list cannot hold another list.");
            else if (t == Type::Void) error(item->line, item->column, "This has no value to put in a list.");
          }
          return Type::List;
        case ExprKind::Call:
        {
          std::vector<Type> args;
          for (auto& a : e.args) args.push_back(check(*a));
          if (m_inGlobalInit)
          {
            error(e.line, e.column, "A global variable can only start with a constant value, not a function call.");
            return Type::Void;
          }
          std::vector<Type> want;
          Type result = Type::Void;
          if (const Function* f = m_functions.value(e.name, nullptr))
          {
            for (const Param& p : f->params) want.push_back(p.type);
            result = f->returnType;
          }
          else if (const BuiltinFunction* b = Builtins::function(e.name))
          {
            want = b->args;
            result = b->returnType;
            if (!b->supported && !m_warnedFunctions.contains(e.name))
            {
              m_warnedFunctions.insert(e.name);
              warning(e.line, e.column, e.name + " is not supported yet in the Script Lab sandbox; the script stops when it calls it.");
            }
            else if (b->deprecated && !m_warnedFunctions.contains(e.name))
            {
              m_warnedFunctions.insert(e.name);
              warning(e.line, e.column, e.name + " is deprecated in Second Life.");
            }
          }
          else
          {
            error(e.line, e.column, "There is no function named " + e.name + ".");
            return Type::Void;
          }
          if (want.size() != args.size())
          {
            error(e.line, e.column, QString("%1 takes %2 argument%3, not %4.").arg(e.name).arg(want.size()).arg(want.size() == 1 ? "" : "s").arg(args.size()));
            return result;
          }
          for (size_t i = 0; i < args.size(); ++i)
            if (args[i] != Type::Void && !assignable(args[i], want[i]))
              error(e.args[i]->line, e.args[i]->column,
                    QString("Argument %1 of %2 must be %3, not %4.").arg(i + 1).arg(e.name, aType(want[i]), aType(args[i])));
            else if (args[i] == Type::Void && e.args[i]->kind == ExprKind::Call)
              error(e.args[i]->line, e.args[i]->column, QString("Argument %1 of %2 has no value.").arg(i + 1).arg(e.name));
          return result;
        }
        case ExprKind::Unary:
        {
          const Type t = check(*e.args[0]);
          if (m_inGlobalInit && e.op != "-")
            error(e.line, e.column, "A global variable can only start with a constant value, not a calculation.");
          if (e.op == "-")
          {
            if (t == Type::Integer || t == Type::Float || t == Type::Vector || t == Type::Rotation) return t;
            error(e.line, e.column, "Cannot use - on " + aType(t) + ".");
            return Type::Void;
          }
          if (t != Type::Integer) { error(e.line, e.column, e.op + " needs an integer, not " + aType(t) + "."); return Type::Void; }
          return Type::Integer;
        }
        case ExprKind::Binary:
        {
          const Type l = check(*e.args[0]);
          const Type r = check(*e.args[1]);
          if (m_inGlobalInit)
            error(e.line, e.column, "A global variable can only start with a constant value, not a calculation.");
          if (l == Type::Void || r == Type::Void) { error(e.line, e.column, e.op + " needs a value on both sides."); return Type::Void; }
          const Type t = binaryType(e.op, l, r);
          if (t == Type::Void) error(e.line, e.column, "Cannot use " + e.op + " between " + aType(l) + " and " + aType(r) + ".");
          return t;
        }
        case ExprKind::Assign:
        {
          if (m_inGlobalInit) { error(e.line, e.column, "A global variable can only start with a constant value."); return Type::Void; }
          const Type target = checkTarget(*e.args[0]);
          e.args[0]->type = target;
          const Type value = check(*e.args[1]);
          if (target == Type::Void) return Type::Void;
          if (value == Type::Void) { error(e.args[1]->line, e.args[1]->column, "This has no value to assign."); return Type::Void; }
          if (e.op == "=")
          {
            if (!assignable(value, target))
              error(e.line, e.column, "Cannot set " + aType(target) + " to " + aType(value) + ".");
            return target;
          }
          const QString op = e.op.left(1);
          const Type result = binaryType(op, target, value);
          // integer *= float is allowed in LSL (the result is cut to an integer)
          if (result == Type::Void || (!assignable(result, target) && !(target == Type::Integer && result == Type::Float && op == "*")))
            error(e.line, e.column, "Cannot use " + e.op + " with " + aType(target) + " and " + aType(value) + ".");
          return target;
        }
        case ExprKind::IncDec:
        {
          if (m_inGlobalInit) { error(e.line, e.column, "A global variable can only start with a constant value."); return Type::Void; }
          const Type t = checkTarget(*e.args[0]);
          e.args[0]->type = t;
          if (t != Type::Void && !numeric(t)) { error(e.line, e.column, e.op + " needs an integer or float variable."); return Type::Void; }
          return t;
        }
        case ExprKind::Cast:
        {
          const Type t = check(*e.args[0]);
          if (m_inGlobalInit)
            error(e.line, e.column, "A global variable can only start with a constant value, not a cast.");
          if (t != Type::Void && !castAllowed(t, e.castType))
            error(e.line, e.column, "Cannot turn " + aType(t) + " into " + aType(e.castType) + ".");
          return e.castType;
        }
      }
      return Type::Void;
    }
};

} // namespace

void runChecker(Script& script, std::vector<Diagnostic>& errors, std::vector<Diagnostic>& warnings)
{
  Checker checker(script, errors, warnings);
  checker.run();
}

} // namespace lsl
