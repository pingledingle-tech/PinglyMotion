/*
 * PinglyMotion Script Lab - LSL interpreter: mutants of a script (mutate.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "mutate.h"

#include <algorithm>
#include <map>
#include <set>

#include <QStringList>

#include "ast.h"
#include "lexer.h"
#include "parser.h"

namespace lsl
{
namespace mutate
{

namespace
{
  const std::map<QString, QString>& binarySwaps()
  {
    static const std::map<QString, QString> swaps{
      {"==", "!="}, {"!=", "=="}, {"<", "<="}, {"<=", "<"}, {">", ">="}, {">=", ">"},
      {"&&", "||"}, {"||", "&&"}, {"+", "-"}, {"-", "+"}, {"*", "/"}, {"/", "*"},
      {"&", "|"}, {"|", "&"}, {"+=", "-="}, {"-=", "+="}, {"*=", "/="}, {"/=", "*="}, {"++", "--"}, {"--", "++"}};
    return swaps;
  }

  class Generator
  {
    public:
      Generator(const QString& source, const std::vector<Token>& tokens) : m_source(source), m_tokens(tokens)
      {
        m_lineStart.push_back(0);
        for (int i = 0; i < source.size(); ++i)
          if (source.at(i) == QLatin1Char('\n')) m_lineStart.push_back(i + 1);
        for (size_t i = 0; i < tokens.size(); ++i) m_tokenAt[{tokens[i].line, tokens[i].column}] = i;
      }

      void statement(const Stmt& s)
      {
        switch (s.kind)
        {
          case StmtKind::Expression:
            if (s.expr && (s.expr->kind == ExprKind::Call || s.expr->kind == ExprKind::Assign || s.expr->kind == ExprKind::IncDec))
              removeStatement(s);
            break;
          case StmtKind::State:
            removeStatement(s);
            break;
          case StmtKind::If:
            invertIf(s);
            break;
          default:
            break;
        }
        if (s.expr) expression(*s.expr);
        for (const auto& e : s.init)
          if (e) expression(*e);
        for (const auto& e : s.step)
          if (e) expression(*e);
        for (const auto& b : s.body)
          if (b) statement(*b);
      }

      std::vector<Mutant> take() { return std::move(m_out); }

    private:
      // the token at a place of the tree, or -1
      int tokenIndex(int line, int column) const
      {
        const auto it = m_tokenAt.find({line, column});
        return it == m_tokenAt.end() ? -1 : int(it->second);
      }
      int offsetOf(const Token& t) const
      {
        if (t.line < 1 || t.line > int(m_lineStart.size())) return -1;
        return m_lineStart[size_t(t.line - 1)] + t.column - 1;
      }
      // a token's text as written (string tokens hold their value, so only plain tokens are checked this way)
      bool written(const Token& t, int offset) const
      {
        return offset >= 0 && m_source.mid(offset, t.text.size()) == t.text;
      }
      void add(const Token& at, int offset, int length, const QString& replacement, const QString& kind, const QString& description)
      {
        if (!m_done.insert({offset, replacement}).second) return;
        m_out.push_back(Mutant{at.line, at.column, offset, length, replacement, kind, description});
      }

      void expression(const Expr& e)
      {
        const int index = tokenIndex(e.line, e.column);
        if (index >= 0)
        {
          const Token& t = m_tokens[size_t(index)];
          const int offset = offsetOf(t);
          switch (e.kind)
          {
            case ExprKind::Binary:
            case ExprKind::Assign:
            case ExprKind::IncDec:
            {
              const auto it = binarySwaps().find(e.op);
              // + - * / and their assignments only between numbers: a string or list "+" has no "-", a vector "*" no "/"
              static const QStringList arithmetic{"+", "-", "*", "/", "+=", "-=", "*=", "/="};
              auto number = [](const std::unique_ptr<Expr>& x) { return x && (x->type == Type::Integer || x->type == Type::Float); };
              const bool numbers = e.args.size() == 2 && number(e.args[0]) && number(e.args[1]);
              if (arithmetic.contains(e.op) && !numbers) break;
              if (it != binarySwaps().end() && t.kind == TokenKind::Operator && t.text == e.op && written(t, offset))
                add(t, offset, t.text.size(), it->second, QStringLiteral("operator"), t.text + QStringLiteral(" to ") + it->second);
              break;
            }
            case ExprKind::Unary:
              if (e.op == QLatin1String("!") && t.text == QLatin1String("!") && written(t, offset))
                add(t, offset, 1, QString(), QStringLiteral("not"), QStringLiteral("! left out"));
              break;
            case ExprKind::Literal:
              if (t.kind == TokenKind::Integer && written(t, offset) && !t.text.startsWith(QLatin1String("0x"), Qt::CaseInsensitive))
              {
                bool ok = false;
                const qint64 n = t.text.toLongLong(&ok);
                if (ok && n < 2147483647LL)
                {
                  const QString to = n == 1 ? QStringLiteral("0") : QString::number(n + 1);
                  add(t, offset, t.text.size(), to, QStringLiteral("number"), t.text + QStringLiteral(" to ") + to);
                }
              }
              break;
            case ExprKind::Name:
              if ((e.name == QLatin1String("TRUE") || e.name == QLatin1String("FALSE")) && t.text == e.name && written(t, offset))
              {
                const QString to = e.name == QLatin1String("TRUE") ? QStringLiteral("FALSE") : QStringLiteral("TRUE");
                add(t, offset, t.text.size(), to, QStringLiteral("constant"), e.name + QStringLiteral(" to ") + to);
              }
              break;
            default:
              break;
          }
        }
        for (const auto& a : e.args)
          if (a) expression(*a);
      }

      // the index of the token that closes the bracket at open (-1 when not found)
      int closing(int open) const
      {
        int depth = 0;
        for (size_t i = size_t(open); i < m_tokens.size(); ++i)
        {
          const Token& t = m_tokens[i];
          if (t.kind != TokenKind::Operator) continue;
          if (t.text == QLatin1String("(") || t.text == QLatin1String("[")) ++depth;
          else if (t.text == QLatin1String(")") || t.text == QLatin1String("]"))
          {
            if (--depth == 0) return int(i);
          }
        }
        return -1;
      }

      void removeStatement(const Stmt& s)
      {
        const int first = tokenIndex(s.line, s.column);
        if (first < 0) return;
        int depth = 0;
        for (size_t i = size_t(first); i < m_tokens.size(); ++i)
        {
          const Token& t = m_tokens[i];
          if (t.kind == TokenKind::End) return;
          if (t.kind != TokenKind::Operator) continue;
          if (t.text == QLatin1String("(") || t.text == QLatin1String("[")) ++depth;
          else if (t.text == QLatin1String(")") || t.text == QLatin1String("]")) --depth;
          else if (t.text == QLatin1String(";") && depth == 0)
          {
            const Token& start = m_tokens[size_t(first)];
            const int from = offsetOf(start);
            const int end = offsetOf(t) + 1;
            if (from < 0 || end <= from || !written(t, end - 1)) return;
            QString shown = m_source.mid(from, end - from).simplified();
            if (shown.size() > 60) shown = shown.left(57) + QStringLiteral("...");
            add(start, from, end - from, QStringLiteral(";"), QStringLiteral("delete"), QStringLiteral("removed: ") + shown);
            return;
          }
        }
      }

      void invertIf(const Stmt& s)
      {
        const int at = tokenIndex(s.line, s.column);
        if (at < 0 || size_t(at + 1) >= m_tokens.size()) return;
        const Token& open = m_tokens[size_t(at + 1)];
        if (open.kind != TokenKind::Operator || open.text != QLatin1String("(")) return;
        const int close = closing(at + 1);
        if (close < 0) return;
        const int from = offsetOf(open);
        const int end = offsetOf(m_tokens[size_t(close)]) + 1;
        if (from < 0 || end <= from + 1) return;
        const QString inner = m_source.mid(from + 1, end - from - 2);
        QString shown = inner.simplified();
        if (shown.size() > 50) shown = shown.left(47) + QStringLiteral("...");
        add(m_tokens[size_t(at)], from, end - from, QStringLiteral("(!(") + inner + QStringLiteral("))"), QStringLiteral("condition"),
            QStringLiteral("if (%1) tests the opposite").arg(shown));
      }

      const QString& m_source;
      const std::vector<Token>& m_tokens;
      std::vector<int> m_lineStart;
      std::map<std::pair<int, int>, size_t> m_tokenAt;
      std::set<std::pair<int, QString>> m_done;
      std::vector<Mutant> m_out;
  };
}

std::vector<Mutant> generate(const QString& source)
{
  const Parser::Result parsed = Parser::parse(source);
  if (!parsed.ok()) return {};
  const Lexer::Result lexed = Lexer::tokenize(source);
  if (!lexed.ok()) return {};
  Generator g(source, lexed.tokens);
  for (const Function& f : parsed.script->functions)
    if (f.body) g.statement(*f.body);
  for (const State& st : parsed.script->states)
    for (const EventHandler& h : st.events)
      if (h.body) g.statement(*h.body);
  std::vector<Mutant> out = g.take();
  std::stable_sort(out.begin(), out.end(), [](const Mutant& a, const Mutant& b) {
    return a.line != b.line ? a.line < b.line : a.column < b.column;
  });
  return out;
}

QString apply(const QString& source, const Mutant& m)
{
  if (m.offset < 0 || m.length < 0 || m.offset + m.length > source.size()) return source;
  QString out = source;
  out.replace(m.offset, m.length, m.replacement);
  return out;
}

std::vector<Mutant> pick(const std::vector<Mutant>& all, int max)
{
  if (max <= 0) return {};
  if (int(all.size()) <= max) return all;
  std::vector<Mutant> out;
  out.reserve(size_t(max));
  for (int k = 0; k < max; ++k) out.push_back(all[size_t((qint64(k) * qint64(all.size())) / max)]);
  return out;
}

} // namespace mutate
} // namespace lsl
