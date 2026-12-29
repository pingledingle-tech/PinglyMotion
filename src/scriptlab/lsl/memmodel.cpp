/*
 * PinglyMotion Script Lab - LSL interpreter: the estimated code size of a script (memmodel.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "memmodel.h"

#include <QSet>

namespace lsl
{

namespace
{
  bool isText(Type type) { return type == Type::String || type == Type::Key || type == Type::List; }

  // walks the code of one function or event handler and adds what it costs
  class Counter
  {
    public:
      Counter(const QSet<QString>& ownFunctions, QSet<QString>& usedBuiltins, QSet<QString>& texts, CodeSize& size)
        : m_own(ownFunctions), m_usedBuiltins(usedBuiltins), m_texts(texts), m_size(size) {}

      bool callsBuiltin = false;
      int places = 0;   // places of the local variables

      void stmt(const Stmt& s)
      {
        switch (s.kind)
        {
          case StmtKind::Block:
          case StmtKind::Label:
          case StmtKind::Empty:
            break;
          case StmtKind::Declare:
            places += stackSlots(s.declType);
            if (s.expr && !isBuiltinCall(*s.expr)) m_size.lines += CodeModel::LINE;
            break;
          case StmtKind::Expression:
            // a statement that is only a built-in call costs the call
            if (!s.expr || !isBuiltinCall(*s.expr)) m_size.lines += CodeModel::LINE;
            break;
          default:
            m_size.lines += CodeModel::LINE;
            break;
        }
        if (s.expr) expr(*s.expr);
        for (const auto& e : s.init)
          if (e) expr(*e);
        for (const auto& e : s.step)
          if (e) expr(*e);
        for (const auto& b : s.body)
          if (b) stmt(*b);
      }

      void expr(const Expr& e)
      {
        if (e.kind == ExprKind::Literal && (e.value.type == Type::String || e.value.type == Type::Key) && !m_texts.contains(e.value.s))
        {
          m_texts.insert(e.value.s);
          m_size.texts += CodeModel::TEXT_PER_CHAR * qint64(e.value.s.size());
        }
        if (isOperator(e)) m_size.operators += CodeModel::OPERATOR;
        if (isBuiltinCall(e))
        {
          callsBuiltin = true;
          int texts = 0;
          for (const auto& a : e.args)
            if (a && isText(a->type)) ++texts;
          m_size.builtinCalls += texts >= 2 ? CodeModel::BUILTIN_CALL_TEXTS : CodeModel::BUILTIN_CALL;
          if (!m_usedBuiltins.contains(e.name))
          {
            m_usedBuiltins.insert(e.name);
            m_size.builtinCalls += CodeModel::BUILTIN_FIRST_USE;
          }
        }
        for (const auto& a : e.args)
          if (a) expr(*a);
      }

    private:
      static bool isOperator(const Expr& e)
      {
        switch (e.kind)
        {
          case ExprKind::Binary:
          case ExprKind::IncDec: return true;
          case ExprKind::Assign: return e.op != QLatin1String("=");
          case ExprKind::Unary: return !(e.op == QLatin1String("-") && !e.args.empty() && e.args[0] && e.args[0]->kind == ExprKind::Literal);
          default: return false;
        }
      }
      bool isBuiltinCall(const Expr& e) const { return e.kind == ExprKind::Call && !m_own.contains(e.name); }

      const QSet<QString>& m_own;
      QSet<QString>& m_usedBuiltins;
      QSet<QString>& m_texts;
      CodeSize& m_size;
  };

  qint64 globalCost(Type type)
  {
    switch (type)
    {
      case Type::Integer: return CodeModel::GLOBAL_INTEGER;
      case Type::Float: return CodeModel::GLOBAL_FLOAT;
      case Type::Key: return CodeModel::GLOBAL_KEY;
      case Type::String: return CodeModel::GLOBAL_STRING;
      case Type::List: return CodeModel::GLOBAL_LIST;
      case Type::Vector: return CodeModel::GLOBAL_VECTOR;
      case Type::Rotation: return CodeModel::GLOBAL_ROTATION;
      default: return 0;
    }
  }

  qint64 blockBytes(int places)
  {
    const qint64 blocks = (qint64(places) + CodeModel::STACK_SLOTS - 1) / CodeModel::STACK_SLOTS;
    return blocks * CodeModel::STACK_BLOCK;
  }
}

int stackSlots(Type type)
{
  if (type == Type::Vector) return CodeModel::SLOTS_VECTOR;
  if (type == Type::Rotation) return CodeModel::SLOTS_ROTATION;
  return type == Type::Void ? 0 : 1;
}

CodeSize estimateCodeSize(const Script& script)
{
  CodeSize size;
  if (script.slua) return size;
  size.base = CodeModel::BASE;
  QSet<QString> own;
  for (const Function& f : script.functions) own.insert(f.name);
  QSet<QString> usedBuiltins;
  QSet<QString> texts;

  for (const Global& g : script.globals)
  {
    size.globals += globalCost(g.type);
    if (g.init)
    {
      Counter c(own, usedBuiltins, texts, size);
      c.expr(*g.init);
    }
  }

  auto body = [&](const std::vector<Param>& params, const Stmt* code) {
    size.functions += CodeModel::FUNCTION;
    Counter c(own, usedBuiltins, texts, size);
    if (code) c.stmt(*code);
    if (!c.callsBuiltin) return;
    int places = c.places;
    for (const Param& p : params) places += stackSlots(p.type);
    size.stackBlocks += blockBytes(places);
  };
  for (const Function& f : script.functions) body(f.params, f.body.get());
  for (const State& st : script.states)
    for (const EventHandler& h : st.events) body(h.params, h.body.get());
  return size;
}

} // namespace lsl
