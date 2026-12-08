/*
 * PinglyMotion Script Lab - LSL interpreter: statements, expressions and calls
 *
 * Part of the class Interpreter (interp.h); interp.cpp has the limits, variables, events and the run.
 * Behaviour follows Second Life's LSL (Mono) as described on the Second Life wiki and by
 * OpenSimulator (BSD); written from that description, no code copied. Kept on purpose: the right
 * operand of a binary operator is evaluated first, && and || do not short-circuit, integers wrap
 * around, and division by zero stops the script with a math error.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <algorithm>
#include <cmath>
#include <limits>

#include "builtins.h"
#include "coverage_hook.h"
#include "interp.h"
#include "../lua/sluahost.h"

namespace lsl
{

namespace
{

  qint32 wrapAdd(qint32 a, qint32 b) { return qint32(quint32(a) + quint32(b)); }
  qint32 wrapSub(qint32 a, qint32 b) { return qint32(quint32(a) - quint32(b)); }
  qint32 wrapMul(qint32 a, qint32 b) { return qint32(quint32(a) * quint32(b)); }

  float asFloat(const Value& v) { return v.type == Type::Integer ? float(v.i) : v.f[0]; }

  // Second Life's rotation product: a * b applies a, then b
  Value rotMul(const Value& a, const Value& b)
  {
    const float ax = a.f[0], ay = a.f[1], az = a.f[2], aw = a.f[3];
    const float bx = b.f[0], by = b.f[1], bz = b.f[2], bw = b.f[3];
    return Value::rotation(bw * ax + bx * aw + by * az - bz * ay,
                           bw * ay + by * aw + bz * ax - bx * az,
                           bw * az + bz * aw + bx * ay - by * ax,
                           bw * aw - bx * ax - by * ay - bz * az);
  }

  Value conjugate(const Value& q) { return Value::rotation(-q.f[0], -q.f[1], -q.f[2], q.f[3]); }

  Value rotateVector(const Value& v, const Value& q)
  {
    const float qx = q.f[0], qy = q.f[1], qz = q.f[2], qw = q.f[3];
    const float vx = v.f[0], vy = v.f[1], vz = v.f[2];
    const float rw = -qx * vx - qy * vy - qz * vz;
    const float rx = qw * vx + qy * vz - qz * vy;
    const float ry = qw * vy + qz * vx - qx * vz;
    const float rz = qw * vz + qx * vy - qy * vx;
    return Value::vector(-rw * qx + rx * qw - ry * qz + rz * qy,
                         -rw * qy + ry * qw - rz * qx + rx * qz,
                         -rw * qz + rz * qw - rx * qy + ry * qx);
  }

  struct DepthGuard
  {
    explicit DepthGuard(int& d) : depth(d) { ++depth; }
    ~DepthGuard() { --depth; }
    int& depth;
  };
}

// ---------------------------------------------------------------- statements

Interpreter::Flow Interpreter::execBlock(const Stmt& block)
{
  DepthGuard guard(m_evalDepth);
  step(block.line, block.column);
  if (t_coverageSink) t_coverageSink->statement(m_script, block);
  m_frames.back().scopes.emplace_back();
  std::vector<size_t> declaredBefore(block.body.size(), 0);
  size_t i = 0;
  while (i < block.body.size())
  {
    declaredBefore[i] = m_frames.back().scopes.back().size();
    const Flow flow = exec(*block.body[i]);
    if (flow == Flow::Normal) { ++i; continue; }
    if (flow == Flow::Jump)
    {
      size_t target = block.body.size();
      for (size_t k = 0; k < block.body.size(); ++k)
        if (block.body[k]->kind == StmtKind::Label && block.body[k]->name == m_jumpLabel) target = k;
      if (target < block.body.size())
      {
        // jumping back: the variables declared after the label are declared again when their lines run
        if (target <= i)
        {
          Scope& scope = m_frames.back().scopes.back();
          while (scope.size() > declaredBefore[target])
          {
            m_memory -= scope.back().value.bytes();
            scope.pop_back();
          }
        }
        i = target + 1;
        continue;
      }
    }
    popScope();
    return flow;
  }
  popScope();
  return Flow::Normal;
}

Interpreter::Flow Interpreter::exec(const Stmt& s)
{
  DepthGuard guard(m_evalDepth);
  step(s.line, s.column);
  // a block reports itself in execBlock (a handler's body runs there without exec)
  if (t_coverageSink && s.kind != StmtKind::Block) t_coverageSink->statement(m_script, s);
  switch (s.kind)
  {
    case StmtKind::Block:
      return execBlock(s);
    case StmtKind::Declare:
    {
      const Value v = s.expr ? coerce(eval(*s.expr), s.declType) : Value::defaultFor(s.declType);
      declare(s.name, s.declType, v);
      return Flow::Normal;
    }
    case StmtKind::Expression:
      // the value of a statement like "l += [x];" is not used, so the list is not copied for it
      m_discardResult = s.expr->kind == ExprKind::Assign;
      eval(*s.expr);
      m_discardResult = false;
      return Flow::Normal;
    case StmtKind::If:
    {
      const bool taken = isTrue(eval(*s.expr));
      if (t_coverageSink) t_coverageSink->branch(m_script, s, taken);
      if (taken) return exec(*s.body[0]);
      if (s.body.size() > 1) return exec(*s.body[1]);
      return Flow::Normal;
    }
    case StmtKind::While:
      while (true)
      {
        step(s.line, s.column);
        const bool taken = isTrue(eval(*s.expr));
        if (t_coverageSink) t_coverageSink->branch(m_script, s, taken);
        if (!taken) return Flow::Normal;
        const Flow flow = exec(*s.body[0]);
        if (flow != Flow::Normal) return flow;
      }
    case StmtKind::DoWhile:
      while (true)
      {
        step(s.line, s.column);
        const Flow flow = exec(*s.body[0]);
        if (flow != Flow::Normal) return flow;
        const bool taken = isTrue(eval(*s.expr));
        if (t_coverageSink) t_coverageSink->branch(m_script, s, taken);
        if (!taken) return Flow::Normal;
      }
    case StmtKind::For:
      for (const auto& e : s.init) eval(*e);
      while (true)
      {
        step(s.line, s.column);
        if (s.expr)
        {
          const bool taken = isTrue(eval(*s.expr));
          if (t_coverageSink) t_coverageSink->branch(m_script, s, taken);
          if (!taken) return Flow::Normal;
        }
        const Flow flow = exec(*s.body[0]);
        if (flow != Flow::Normal) return flow;
        for (const auto& e : s.step) eval(*e);
      }
    case StmtKind::Return:
      m_returnValue = s.expr ? eval(*s.expr) : Value();
      return Flow::Return;
    case StmtKind::State:
      if (t_coverageSink && s.name != currentState()) t_coverageSink->stateChange(m_script, currentState(), s.name);
      m_nextState = s.name;
      return Flow::State;
    case StmtKind::Jump:
      m_jumpLabel = s.name;
      return Flow::Jump;
    case StmtKind::Label:
    case StmtKind::Empty:
      return Flow::Normal;
  }
  return Flow::Normal;
}

// ---------------------------------------------------------------- expressions

Value Interpreter::eval(const Expr& e)
{
  DepthGuard guard(m_evalDepth);
  step(e.line, e.column);
  Value v = evalInner(e);
  if ((v.type == Type::String || v.type == Type::Key) && v.s.size() > m_limits.maxStringChars)
    failAt("limit", QString("A string grew longer than %1 characters; the script was stopped.").arg(m_limits.maxStringChars));
  if (v.type == Type::List && int(v.list.size()) > m_limits.maxListLength)
    failAt("limit", QString("A list grew longer than %1 entries; the script was stopped.").arg(m_limits.maxListLength));
  return v;
}

Value Interpreter::evalInner(const Expr& e)
{
  switch (e.kind)
  {
    case ExprKind::Literal:
      return e.value;
    case ExprKind::Name:
    {
      if (const BuiltinConstant* c = Builtins::constant(e.name)) return c->value;
      Var* var = find(e.name);
      if (!var) fail("The variable " + e.name + " is used before its declaration ran (a jump skipped it).");
      return var->value;
    }
    case ExprKind::Member:
    {
      Var* var = find(e.name);
      if (!var) fail("The variable " + e.name + " is used before its declaration ran (a jump skipped it).");
      return Value::number(var->value.f[qBound(0, e.member, 3)]);
    }
    case ExprKind::VectorLit:
    case ExprKind::RotationLit:
    {
      float c[4] = {0.0f, 0.0f, 0.0f, 0.0f};
      for (size_t i = 0; i < e.args.size() && i < 4; ++i) c[i] = asFloat(eval(*e.args[i]));
      return e.kind == ExprKind::VectorLit ? Value::vector(c[0], c[1], c[2]) : Value::rotation(c[0], c[1], c[2], c[3]);
    }
    case ExprKind::ListLit:
    {
      std::vector<Value> items;
      items.reserve(e.args.size());
      for (const auto& item : e.args) items.push_back(listElement(eval(*item)));
      return Value::makeList(std::move(items));
    }
    case ExprKind::Call:
      return call(e);
    case ExprKind::Unary:
    {
      const Value v = eval(*e.args[0]);
      if (e.op == "!") return Value::integer(v.i == 0 ? 1 : 0);
      if (e.op == "~") return Value::integer(~v.i);
      switch (v.type)
      {
        case Type::Integer: return Value::integer(qint32(0u - quint32(v.i)));
        case Type::Float: return Value::number(-v.f[0]);
        case Type::Vector: return Value::vector(-v.f[0], -v.f[1], -v.f[2]);
        case Type::Rotation: return Value::rotation(-v.f[0], -v.f[1], -v.f[2], -v.f[3]);
        default: fail("Cannot use - on this value.");
      }
    }
    case ExprKind::Binary:
    {
      if (wideOperands(e))
      {
        const QString& op = e.op;
        if (op == "+" || op == "-" || op == "*" || op == "/") return Value::number(float(wideBinary(e)));
        // a comparison of floats: both sides as wide as Mono holds them (right side first)
        const double r = evalWide(*e.args[1]);
        const double l = evalWide(*e.args[0]);
        bool result = false;
        if (op == "==") result = l == r;
        else if (op == "!=") result = l != r;
        else if (op == "<") result = l < r;
        else if (op == "<=") result = l <= r;
        else if (op == ">") result = l > r;
        else result = l >= r;
        return Value::integer(result ? 1 : 0);
      }
      // LSL evaluates the right side first
      const Value r = eval(*e.args[1]);
      const Value l = eval(*e.args[0]);
      return binary(e.op, l, r);
    }
    case ExprKind::Assign:
    {
      const bool discard = m_discardResult;
      m_discardResult = false;
      const Expr& target = *e.args[0];
      const Value rhs = eval(*e.args[1]);
      Var* var = find(target.name);
      if (!var) fail("The variable " + target.name + " is used before its declaration ran (a jump skipped it).");
      // list += value and string += string change the variable in place
      if (e.op == "+=" && target.kind == ExprKind::Name && var->value.type == Type::List)
      {
        const qint64 before = var->value.bytes();
        std::vector<Value>& list = var->value.list;
        const size_t added = rhs.type == Type::List ? rhs.list.size() : 1;
        if (list.size() + added > size_t(m_limits.maxListLength))
          failAt("limit", QString("A list grew longer than %1 entries; the script was stopped.").arg(m_limits.maxListLength));
        if (rhs.type == Type::List) list.insert(list.end(), rhs.list.begin(), rhs.list.end());
        else list.push_back(listElement(rhs));
        m_memory += var->value.bytes() - before;
        notePeak();
        if (m_memory > memoryCap())
          failMemory("The script used more memory than allowed and was stopped (Stack-Heap Collision in Second Life).");
        return discard ? Value() : var->value;
      }
      if (e.op == "+=" && target.kind == ExprKind::Name && var->value.type == Type::String && rhs.type == Type::String)
      {
        if (var->value.s.size() + rhs.s.size() > m_limits.maxStringChars)
          failAt("limit", QString("A string grew longer than %1 characters; the script was stopped.").arg(m_limits.maxStringChars));
        var->value.s += rhs.s;
        m_memory += 2 * qint64(rhs.s.size());
        notePeak();
        if (m_memory > memoryCap())
          failMemory("The script used more memory than allowed and was stopped (Stack-Heap Collision in Second Life).");
        return discard ? Value() : var->value;
      }
      Value current = target.kind == ExprKind::Member ? Value::number(var->value.f[qBound(0, target.member, 3)]) : var->value;
      Value result;
      if (e.op == "=") result = coerce(rhs, current.type);
      else
      {
        result = binary(e.op.left(1), current, rhs);
        if (current.type == Type::Integer && result.type == Type::Float) result = Value::integer(floatToInteger(result.f[0]));
        result = coerce(result, current.type);
      }
      checkSize(result);
      if (target.kind == ExprKind::Member)
      {
        Value whole = var->value;
        whole.f[qBound(0, target.member, 3)] = asFloat(result);
        assign(*var, whole);
        return Value::number(asFloat(result));
      }
      assign(*var, result);
      return result;
    }
    case ExprKind::IncDec:
    {
      const Expr& target = *e.args[0];
      Var* var = find(target.name);
      if (!var) fail("The variable " + target.name + " is used before its declaration ran (a jump skipped it).");
      const int delta = e.op == "++" ? 1 : -1;
      if (target.kind == ExprKind::Member)
      {
        Value whole = var->value;
        const int m = qBound(0, target.member, 3);
        const float before = whole.f[m];
        whole.f[m] = before + float(delta);
        assign(*var, whole);
        return Value::number(e.prefix ? whole.f[m] : before);
      }
      const Value before = var->value;
      Value after = before;
      if (before.type == Type::Integer) after.i = wrapAdd(before.i, delta);
      else after.f[0] = before.f[0] + float(delta);
      assign(*var, after);
      return e.prefix ? after : before;
    }
    case ExprKind::Cast:
      return castValue(eval(*e.args[0]), e.castType);
  }
  return Value();
}

// Second Life's Mono keeps the result of float arithmetic in double precision on its stack and rounds it to a
// 32-bit float only when it is stored (a variable, a list, a function's argument). So 0.1 + 0.2 == 0.3 is FALSE
// there (measured in Firestorm on 4 Dec 2026), while 32-bit floats would make it TRUE. The sandbox follows that
// for + - * / of numbers and for comparisons of floats; every other use gets the 32-bit value.
bool Interpreter::wideOperands(const Expr& e) const
{
  static const QStringList ops = {"+", "-", "*", "/", "==", "!=", "<", "<=", ">", ">="};
  if (e.kind != ExprKind::Binary || e.args.size() != 2 || !ops.contains(e.op)) return false;
  const Type a = e.args[0]->type, b = e.args[1]->type;
  const bool numbers = (a == Type::Integer || a == Type::Float) && (b == Type::Integer || b == Type::Float);
  return numbers && (a == Type::Float || b == Type::Float);
}

double Interpreter::wideBinary(const Expr& e)
{
  const double r = evalWide(*e.args[1]);   // LSL evaluates the right side first
  const double l = evalWide(*e.args[0]);
  if (e.op == "+") return l + r;
  if (e.op == "-") return l - r;
  if (e.op == "*") return l * r;
  if (float(r) == 0.0f) fail("Math error: division by zero.");
  return l / r;
}

double Interpreter::evalWide(const Expr& e)
{
  if (wideOperands(e) && (e.op == "+" || e.op == "-" || e.op == "*" || e.op == "/"))
  {
    DepthGuard guard(m_evalDepth);
    step(e.line, e.column);
    return wideBinary(e);
  }
  if (e.kind == ExprKind::Unary && e.op == "-" && e.type == Type::Float && !e.args.empty() && e.args[0]->type == Type::Float)
  {
    DepthGuard guard(m_evalDepth);
    step(e.line, e.column);
    return -evalWide(*e.args[0]);
  }
  const Value v = eval(e);
  return v.type == Type::Integer ? double(float(v.i)) : double(v.f[0]);
}

Value Interpreter::binary(const QString& op, const Value& l, const Value& r)
{
  const bool ints = l.type == Type::Integer && r.type == Type::Integer;
  const bool nums = (l.type == Type::Integer || l.type == Type::Float) && (r.type == Type::Integer || r.type == Type::Float);
  const QChar c0 = op[0];
  const QChar c1 = op.size() > 1 ? op[1] : QChar();

  if (op == "&&") return Value::integer((l.i != 0 && r.i != 0) ? 1 : 0);
  if (op == "||") return Value::integer((l.i != 0 || r.i != 0) ? 1 : 0);
  if (op == "&") return Value::integer(l.i & r.i);
  if (op == "|") return Value::integer(l.i | r.i);
  if (op == "^") return Value::integer(l.i ^ r.i);
  if (op == "<<") return Value::integer(qint32(quint32(l.i) << (quint32(r.i) & 31u)));
  if (op == ">>") return Value::integer(l.i >> (quint32(r.i) & 31u));

  if (op == "==" || op == "!=")
  {
    const bool eq = c0 == '=';
    if (l.type == Type::List && r.type == Type::List)
    {
      // LSL compares the lengths only; != gives the difference
      const qint32 diff = qint32(l.list.size()) - qint32(r.list.size());
      return Value::integer(eq ? (diff == 0 ? 1 : 0) : diff);
    }
    bool same = false;
    if (ints) same = l.i == r.i;
    else if (nums) same = asFloat(l) == asFloat(r);
    else if ((l.type == Type::String || l.type == Type::Key) && (r.type == Type::String || r.type == Type::Key)) same = l.s == r.s;
    else if (l.type == Type::Vector) same = l.f[0] == r.f[0] && l.f[1] == r.f[1] && l.f[2] == r.f[2];
    else if (l.type == Type::Rotation) same = l.f[0] == r.f[0] && l.f[1] == r.f[1] && l.f[2] == r.f[2] && l.f[3] == r.f[3];
    return Value::integer(same == eq ? 1 : 0);
  }
  if (c0 == '<' || c0 == '>')
  {
    bool result;
    if (ints) result = c0 == '<' ? (c1 == '=' ? l.i <= r.i : l.i < r.i) : (c1 == '=' ? l.i >= r.i : l.i > r.i);
    else
    {
      const float a = asFloat(l), b = asFloat(r);
      result = c0 == '<' ? (c1 == '=' ? a <= b : a < b) : (c1 == '=' ? a >= b : a > b);
    }
    return Value::integer(result ? 1 : 0);
  }

  if (op == "+")
  {
    if (l.type == Type::List || r.type == Type::List)
    {
      std::vector<Value> items;
      if (l.type == Type::List) items = l.list; else items.push_back(listElement(l));
      if (r.type == Type::List) items.insert(items.end(), r.list.begin(), r.list.end()); else items.push_back(listElement(r));
      Value out = Value::makeList(std::move(items));
      checkSize(out);
      return out;
    }
    if (ints) return Value::integer(wrapAdd(l.i, r.i));
    if (nums) return Value::number(asFloat(l) + asFloat(r));
    if (l.type == Type::String || l.type == Type::Key)
    {
      if (l.s.size() + r.s.size() > m_limits.maxStringChars)
        failAt("limit", QString("A string grew longer than %1 characters; the script was stopped.").arg(m_limits.maxStringChars));
      return Value::string(l.s + r.s);
    }
    if (l.type == Type::Vector) return Value::vector(l.f[0] + r.f[0], l.f[1] + r.f[1], l.f[2] + r.f[2]);
    if (l.type == Type::Rotation) return Value::rotation(l.f[0] + r.f[0], l.f[1] + r.f[1], l.f[2] + r.f[2], l.f[3] + r.f[3]);
  }
  if (op == "-")
  {
    if (ints) return Value::integer(wrapSub(l.i, r.i));
    if (nums) return Value::number(asFloat(l) - asFloat(r));
    if (l.type == Type::Vector) return Value::vector(l.f[0] - r.f[0], l.f[1] - r.f[1], l.f[2] - r.f[2]);
    if (l.type == Type::Rotation) return Value::rotation(l.f[0] - r.f[0], l.f[1] - r.f[1], l.f[2] - r.f[2], l.f[3] - r.f[3]);
  }
  if (op == "*")
  {
    if (ints) return Value::integer(wrapMul(l.i, r.i));
    if (nums) return Value::number(asFloat(l) * asFloat(r));
    if (l.type == Type::Vector && r.type == Type::Vector) return Value::number(l.f[0] * r.f[0] + l.f[1] * r.f[1] + l.f[2] * r.f[2]);
    if (l.type == Type::Vector && (r.type == Type::Integer || r.type == Type::Float))
    {
      const float k = asFloat(r);
      return Value::vector(l.f[0] * k, l.f[1] * k, l.f[2] * k);
    }
    if (r.type == Type::Vector && (l.type == Type::Integer || l.type == Type::Float))
    {
      const float k = asFloat(l);
      return Value::vector(r.f[0] * k, r.f[1] * k, r.f[2] * k);
    }
    if (l.type == Type::Vector && r.type == Type::Rotation) return rotateVector(l, r);
    if (l.type == Type::Rotation && r.type == Type::Rotation) return rotMul(l, r);
  }
  if (op == "/")
  {
    if (ints)
    {
      if (r.i == 0) fail("Math error: division by zero.");
      if (l.i == std::numeric_limits<qint32>::min() && r.i == -1) return Value::integer(l.i);
      return Value::integer(l.i / r.i);
    }
    if (nums)
    {
      if (asFloat(r) == 0.0f) fail("Math error: division by zero.");
      return Value::number(asFloat(l) / asFloat(r));
    }
    if (l.type == Type::Vector && (r.type == Type::Integer || r.type == Type::Float))
    {
      const float k = asFloat(r);
      if (k == 0.0f) fail("Math error: division by zero.");
      return Value::vector(l.f[0] / k, l.f[1] / k, l.f[2] / k);
    }
    if (l.type == Type::Vector && r.type == Type::Rotation) return rotateVector(l, conjugate(r));
    if (l.type == Type::Rotation && r.type == Type::Rotation) return rotMul(l, conjugate(r));
  }
  if (op == "%")
  {
    if (ints)
    {
      if (r.i == 0) fail("Math error: modulo by zero.");
      if (r.i == -1) return Value::integer(0);
      return Value::integer(l.i % r.i);
    }
    if (l.type == Type::Vector && r.type == Type::Vector)
      return Value::vector(l.f[1] * r.f[2] - l.f[2] * r.f[1], l.f[2] * r.f[0] - l.f[0] * r.f[2], l.f[0] * r.f[1] - l.f[1] * r.f[0]);
  }
  fail("Cannot use " + op + " between a " + typeName(l.type) + " and a " + typeName(r.type) + ".");
}

// ---------------------------------------------------------------- calls

Value Interpreter::call(const Expr& e)
{
  std::vector<Value> args;
  args.reserve(e.args.size());
  for (const auto& a : e.args) args.push_back(eval(*a));
  m_line = e.line;
  m_column = e.column;
  for (const Function& f : m_script.functions)
    if (f.name == e.name) return callUser(f, args);
  const BuiltinFunction* b = Builtins::function(e.name);
  if (!b) fail("There is no function named " + e.name + ".");
  if (args.size() != b->args.size()) fail(e.name + " got the wrong number of arguments.");
  for (size_t i = 0; i < args.size(); ++i) args[i] = coerce(args[i], b->args[i]);
  if (!b->supported)
    failAt("unsupported", e.name + " is not supported yet in the Script Lab sandbox, so the script was stopped here.");
  return callBuiltin(e.name, args);
}

Value Interpreter::callUser(const Function& f, std::vector<Value>& args)
{
  if (m_callDepth >= m_limits.maxCallDepth)
    failAt("limit", QString("Function calls nested deeper than %1 (endless recursion?); the script was stopped.").arg(m_limits.maxCallDepth));
  ++m_callDepth;
  m_frames.push_back(Frame());
  m_frames.back().scopes.emplace_back();
  for (size_t i = 0; i < f.params.size() && i < args.size(); ++i)
    declare(f.params[i].name, f.params[i].type, coerce(args[i], f.params[i].type));
  const Flow flow = execBlock(*f.body);
  while (!m_frames.back().scopes.empty()) popScope();
  m_frames.pop_back();
  --m_callDepth;
  if (f.returnType == Type::Void) return Value();
  if (flow == Flow::Return) return coerce(m_returnValue, f.returnType);
  return Value::defaultFor(f.returnType);
}

} // namespace lsl
