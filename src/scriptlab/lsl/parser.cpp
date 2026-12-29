/*
 * PinglyMotion Script Lab - LSL interpreter: parser and checker
 *
 * The grammar and the type rules follow LSL as described by lslint (public
 * domain) and the Second Life wiki; written from that description, no code
 * copied. LSL quirks kept on purpose: && and || have the same precedence, and
 * a declaration cannot be the whole body of an if, else or loop.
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

struct SyntaxError
{
  int line;
  int column;
  QString message;
};

bool isTypeWord(const QString& word)
{
  Type t;
  return word != "void" && !word.isEmpty() && typeFromName(word, t);
}

bool isKeyword(const QString& word)
{
  static const QSet<QString> words = {"default", "state", "if", "else", "for", "do", "while", "jump", "return",
                                      "integer", "float", "string", "key", "vector", "rotation", "quaternion", "list",
                                      "event", "print"};
  return words.contains(word);
}

// 29 Dec 2026: the events that Linden Lab's own LSL compiler reads as words of the language (its lexer, lscript_compile/
// indra.l, gives each its own token), so no variable, function, parameter, state or label can have such a name: "integer
// money;" is a syntax error in Second Life (seen there on 27 Dec 2026). The events added after that lexer was published
// (experience_permissions, transaction_result, path_update, linkset_data, game_control, on_death, on_damage,
// final_damage) are not on the list: nothing shows that they are refused.
bool isReservedEvent(const QString& word)
{
  static const QSet<QString> words = {
    "state_entry", "state_exit", "touch_start", "touch", "touch_end", "collision_start", "collision", "collision_end",
    "land_collision_start", "land_collision", "land_collision_end", "timer", "listen", "sensor", "no_sensor", "control",
    "at_target", "not_at_target", "at_rot_target", "not_at_rot_target", "money", "email", "run_time_permissions", "changed",
    "attach", "dataserver", "moving_start", "moving_end", "link_message", "on_rez", "object_rez", "remote_data",
    "http_response", "http_request"};
  return words.contains(word);
}

// ================================================================ parser

class SyntaxParser
{
  public:
    explicit SyntaxParser(const std::vector<Token>& tokens) : m_tokens(tokens) {}

    std::unique_ptr<Script> parseScript()
    {
      auto script = std::make_unique<Script>();
      while (!atEnd())
      {
        const Token& t = peek();
        if (t.kind == TokenKind::Identifier && (t.text == "default" || t.text == "state"))
          break;
        if (t.kind == TokenKind::Identifier && isTypeWord(t.text))
        {
          // global variable or function with a return type
          const Token& name = peek(1);
          const Token& after = peek(2);
          if (name.kind == TokenKind::Identifier && after.kind == TokenKind::Operator && after.text == "(")
            script->functions.push_back(parseFunction(true));
          else
            script->globals.push_back(parseGlobal());
          continue;
        }
        if (t.kind == TokenKind::Identifier && !isKeyword(t.text) && isOp(peek(1), "("))
        {
          script->functions.push_back(parseFunction(false));
          continue;
        }
        error(t, "Expected a global variable, a function or the default state here, found " + describe(t) + ".");
      }
      if (atEnd()) error(peek(), "The script has no default state. Every script needs \"default { ... }\".");
      bool first = true;
      while (!atEnd())
      {
        const Token& t = peek();
        State state;
        state.line = t.line;
        state.column = t.column;
        if (t.kind == TokenKind::Identifier && t.text == "default")
        {
          next();
          state.name = "default";
        }
        else if (t.kind == TokenKind::Identifier && t.text == "state")
        {
          if (first) error(t, "The default state must come first, before any other state.");
          next();
          const Token& name = expectIdentifier("a state name after \"state\"");
          if (name.text == "default") error(name, "Write \"default\" alone, not \"state default\", for the default state.");
          state.name = name.text;
        }
        else if (t.kind == TokenKind::Identifier && isTypeWord(t.text))
          error(t, "Global variables and functions must come before the default state.");
        else
          error(t, "Expected a state (\"state name { ... }\") here, found " + describe(t) + ".");
        first = false;
        expectOp("{", "after the state name");
        while (!isOp(peek(), "}"))
        {
          if (atEnd()) error(peek(), "The state " + state.name + " is never closed with }.");
          state.events.push_back(parseEvent());
        }
        next();
        script->states.push_back(std::move(state));
      }
      return script;
    }

  private:
    const std::vector<Token>& m_tokens;
    size_t m_pos = 0;
    int m_depth = 0;

    struct DepthGuard
    {
      DepthGuard(SyntaxParser* p, const Token& t) : parser(p)
      {
        if (++parser->m_depth > Parser::MAX_DEPTH)
          parser->error(t, QString("The script is nested too deeply (more than %1 levels).").arg(Parser::MAX_DEPTH));
      }
      ~DepthGuard() { --parser->m_depth; }
      SyntaxParser* parser;
    };

    const Token& peek(size_t ahead = 0) const
    {
      const size_t i = m_pos + ahead;
      return i < m_tokens.size() ? m_tokens[i] : m_tokens.back();
    }
    const Token& next()
    {
      const Token& t = peek();
      if (m_pos < m_tokens.size() - 1) ++m_pos;
      return t;
    }
    bool atEnd() const { return peek().kind == TokenKind::End; }
    static bool isOp(const Token& t, const char* op) { return t.kind == TokenKind::Operator && t.text == QLatin1String(op); }
    static bool isWord(const Token& t, const char* word) { return t.kind == TokenKind::Identifier && t.text == QLatin1String(word); }

    static QString describe(const Token& t)
    {
      switch (t.kind)
      {
        case TokenKind::End: return "the end of the script";
        case TokenKind::String: return "a string";
        case TokenKind::Integer:
        case TokenKind::Float: return "the number " + t.text;
        case TokenKind::Operator: return "\"" + t.text + "\"";
        case TokenKind::Identifier: return "\"" + t.text + "\"";
      }
      return QString();
    }

    [[noreturn]] void error(const Token& t, const QString& message) { throw SyntaxError{t.line, t.column, message}; }

    void expectOp(const char* op, const QString& where)
    {
      if (!isOp(peek(), op)) error(peek(), QString("Expected \"%1\" %2, found %3.").arg(op, where, describe(peek())));
      next();
    }

    const Token& expectIdentifier(const QString& what)
    {
      const Token& t = peek();
      if (t.kind != TokenKind::Identifier) error(t, "Expected " + what + ", found " + describe(t) + ".");
      if (isKeyword(t.text) && t.text != "default") error(t, "\"" + t.text + "\" is a keyword and cannot be used as a name.");
      if (isReservedEvent(t.text))
        error(t, "\"" + t.text + "\" is the name of an event, and Second Life does not compile a script that uses it as another name. "
                 "Choose another name, for example \"" + t.text + "_value\".");
      return next();
    }

    Type parseType()
    {
      const Token& t = next();
      Type type = Type::Void;
      typeFromName(t.text, type);
      return type;
    }

    std::vector<Param> parseParams()
    {
      std::vector<Param> params;
      expectOp("(", "before the parameters");
      if (!isOp(peek(), ")"))
      {
        while (true)
        {
          if (peek().kind != TokenKind::Identifier || !isTypeWord(peek().text))
            error(peek(), "Expected a parameter type (integer, float, string, key, vector, rotation or list), found " + describe(peek()) + ".");
          Param p;
          p.type = parseType();
          p.name = expectIdentifier("a parameter name").text;
          params.push_back(p);
          if (isOp(peek(), ",")) { next(); continue; }
          break;
        }
      }
      expectOp(")", "after the parameters");
      return params;
    }

    Global parseGlobal()
    {
      Global g;
      g.line = peek().line;
      g.column = peek().column;
      g.type = parseType();
      const Token& name = expectIdentifier("a variable name");
      g.name = name.text;
      g.line = name.line;
      g.column = name.column;
      if (isOp(peek(), "=")) { next(); g.init = parseExpression(); }
      expectOp(";", "after the global variable");
      return g;
    }

    Function parseFunction(bool hasType)
    {
      Function f;
      if (hasType) f.returnType = parseType();
      const Token& name = expectIdentifier("a function name");
      f.name = name.text;
      f.line = name.line;
      f.column = name.column;
      f.params = parseParams();
      if (!isOp(peek(), "{")) error(peek(), "Expected \"{\" to start the body of " + f.name + ", found " + describe(peek()) + ".");
      f.body = parseBlock();
      return f;
    }

    EventHandler parseEvent()
    {
      EventHandler e;
      const Token& name = peek();
      if (name.kind != TokenKind::Identifier || isKeyword(name.text))
        error(name, "Expected an event (for example state_entry() { ... }) here, found " + describe(name) + ".");
      next();
      e.name = name.text;
      e.line = name.line;
      e.column = name.column;
      e.params = parseParams();
      if (!isOp(peek(), "{")) error(peek(), "Expected \"{\" to start the event " + e.name + ", found " + describe(peek()) + ".");
      e.body = parseBlock();
      return e;
    }

    std::unique_ptr<Stmt> newStmt(StmtKind kind, const Token& at)
    {
      auto s = std::make_unique<Stmt>();
      s->kind = kind;
      s->line = at.line;
      s->column = at.column;
      return s;
    }

    std::unique_ptr<Stmt> parseBlock()
    {
      const Token& open = peek();
      DepthGuard guard(this, open);
      expectOp("{", "to start a block");
      auto block = newStmt(StmtKind::Block, open);
      while (!isOp(peek(), "}"))
      {
        if (atEnd()) error(open, "This { is never closed with }.");
        block->body.push_back(parseStatement());
      }
      next();
      return block;
    }

    // the body of if, else, while, do and for: a declaration alone is not allowed
    std::unique_ptr<Stmt> parseBody()
    {
      const Token& t = peek();
      if (t.kind == TokenKind::Identifier && isTypeWord(t.text) && peek(1).kind == TokenKind::Identifier)
        error(t, "A variable declared here needs its own block: put it inside { }.");
      return parseStatement();
    }

    std::unique_ptr<Stmt> parseStatement()
    {
      const Token& t = peek();
      DepthGuard guard(this, t);
      if (isOp(t, ";")) { next(); return newStmt(StmtKind::Empty, t); }
      if (isOp(t, "{")) return parseBlock();
      if (isOp(t, "@"))
      {
        next();
        auto s = newStmt(StmtKind::Label, t);
        s->name = expectIdentifier("a label name after @").text;
        expectOp(";", "after the label");
        return s;
      }
      if (t.kind == TokenKind::Identifier)
      {
        if (isTypeWord(t.text) && peek(1).kind == TokenKind::Identifier)
        {
          auto s = newStmt(StmtKind::Declare, t);
          s->declType = parseType();
          const Token& name = expectIdentifier("a variable name");
          s->name = name.text;
          s->line = name.line;
          s->column = name.column;
          if (isOp(peek(), "=")) { next(); s->expr = parseExpression(); }
          expectOp(";", "after the declaration");
          return s;
        }
        if (t.text == "if")
        {
          next();
          auto s = newStmt(StmtKind::If, t);
          expectOp("(", "after if");
          s->expr = parseExpression();
          expectOp(")", "after the condition");
          s->body.push_back(parseBody());
          if (isWord(peek(), "else"))
          {
            next();
            s->body.push_back(parseBody());
          }
          return s;
        }
        if (t.text == "else") error(t, "\"else\" without an \"if\" before it.");
        if (t.text == "while")
        {
          next();
          auto s = newStmt(StmtKind::While, t);
          expectOp("(", "after while");
          s->expr = parseExpression();
          expectOp(")", "after the condition");
          s->body.push_back(parseBody());
          return s;
        }
        if (t.text == "do")
        {
          next();
          auto s = newStmt(StmtKind::DoWhile, t);
          s->body.push_back(parseBody());
          if (!isWord(peek(), "while")) error(peek(), "Expected \"while\" after the body of do, found " + describe(peek()) + ".");
          next();
          expectOp("(", "after while");
          s->expr = parseExpression();
          expectOp(")", "after the condition");
          expectOp(";", "after do ... while (...)");
          return s;
        }
        if (t.text == "for")
        {
          next();
          auto s = newStmt(StmtKind::For, t);
          expectOp("(", "after for");
          if (!isOp(peek(), ";")) parseExpressionList(s->init);
          expectOp(";", "after the first part of for");
          if (!isOp(peek(), ";")) s->expr = parseExpression();
          expectOp(";", "after the condition of for");
          if (!isOp(peek(), ")")) parseExpressionList(s->step);
          expectOp(")", "after the last part of for");
          s->body.push_back(parseBody());
          return s;
        }
        if (t.text == "return")
        {
          next();
          auto s = newStmt(StmtKind::Return, t);
          if (!isOp(peek(), ";")) s->expr = parseExpression();
          expectOp(";", "after return");
          return s;
        }
        if (t.text == "state")
        {
          next();
          auto s = newStmt(StmtKind::State, t);
          const Token& name = peek();
          if (name.kind != TokenKind::Identifier) error(name, "Expected a state name after \"state\", found " + describe(name) + ".");
          next();
          s->name = name.text;
          expectOp(";", "after the state change");
          return s;
        }
        if (t.text == "jump")
        {
          next();
          auto s = newStmt(StmtKind::Jump, t);
          s->name = expectIdentifier("a label name after jump").text;
          expectOp(";", "after jump");
          return s;
        }
        if (t.text == "default") error(t, "\"default\" can only start the default state.");
      }
      auto s = newStmt(StmtKind::Expression, t);
      s->expr = parseExpression();
      expectOp(";", "at the end of the statement");
      return s;
    }

    void parseExpressionList(std::vector<std::unique_ptr<Expr>>& out)
    {
      out.push_back(parseExpression());
      while (isOp(peek(), ","))
      {
        next();
        out.push_back(parseExpression());
      }
    }

    std::unique_ptr<Expr> newExpr(ExprKind kind, const Token& at)
    {
      auto e = std::make_unique<Expr>();
      e->kind = kind;
      e->line = at.line;
      e->column = at.column;
      return e;
    }

    // A node with operands gets its height (levels of the tree from here down), and one expression may
    // nest at most Parser::MAX_EXPRESSION_DEPTH levels. A chain like a + a + a + ... is read in a loop,
    // so the depth guard alone does not see how deep its tree grows; every later pass (checker, lint,
    // converter, interpreter, freeing the tree) walks the tree recursively and relies on this limit.
    std::unique_ptr<Expr> finish(std::unique_ptr<Expr> e, const Token& at)
    {
      int below = 0;
      for (const auto& a : e->args)
        if (a->height > below) below = a->height;
      e->height = below + 1;
      if (e->height > Parser::MAX_EXPRESSION_DEPTH)
        error(at, QString("This expression is too long or nested too deeply (more than %1 levels); split it into several statements.")
                    .arg(Parser::MAX_EXPRESSION_DEPTH));
      return e;
    }

    static bool isAssignOp(const Token& t)
    {
      if (t.kind != TokenKind::Operator) return false;
      return t.text == "=" || t.text == "+=" || t.text == "-=" || t.text == "*=" || t.text == "/=" || t.text == "%=";
    }

    std::unique_ptr<Expr> parseExpression()
    {
      const Token& start = peek();
      DepthGuard guard(this, start);
      auto left = parseBinary(1);
      const Token& t = peek();
      if (isAssignOp(t))
      {
        if (left->kind != ExprKind::Name && left->kind != ExprKind::Member)
          error(t, "The left side of " + t.text + " must be a variable.");
        next();
        auto e = newExpr(ExprKind::Assign, t);
        e->op = t.text;
        e->args.push_back(std::move(left));
        e->args.push_back(parseExpression());
        return finish(std::move(e), t);
      }
      if (t.kind == TokenKind::Operator && (t.text == "<<=" || t.text == ">>="))
        error(t, "LSL has no " + t.text + " operator; write it out, for example a = a << 1.");
      return left;
    }

    static int precedence(const Token& t)
    {
      if (t.kind != TokenKind::Operator) return 0;
      const QString& op = t.text;
      if (op == "&&" || op == "||") return 1;
      if (op == "|") return 2;
      if (op == "^") return 3;
      if (op == "&") return 4;
      if (op == "==" || op == "!=") return 5;
      if (op == "<" || op == "<=" || op == ">" || op == ">=") return 6;
      if (op == "<<" || op == ">>") return 7;
      if (op == "+" || op == "-") return 8;
      if (op == "*" || op == "/" || op == "%") return 9;
      return 0;
    }

    std::unique_ptr<Expr> parseBinary(int minPrec)
    {
      auto left = parseUnary();
      while (true)
      {
        const Token& t = peek();
        const int prec = precedence(t);
        if (prec == 0 || prec < minPrec) return left;
        next();
        DepthGuard guard(this, t);
        auto right = parseBinary(prec + 1);
        auto e = newExpr(ExprKind::Binary, t);
        e->op = t.text;
        e->args.push_back(std::move(left));
        e->args.push_back(std::move(right));
        left = finish(std::move(e), t);
      }
    }

    std::unique_ptr<Expr> parseUnary()
    {
      const Token& t = peek();
      DepthGuard guard(this, t);
      if (t.kind == TokenKind::Operator)
      {
        if (t.text == "-" || t.text == "!" || t.text == "~")
        {
          next();
          auto operand = parseUnary();
          // a minus before a number literal is part of the number
          if (t.text == "-" && operand->kind == ExprKind::Literal && operand->value.type == Type::Integer)
          {
            operand->value.i = qint32(0u - quint32(operand->value.i));
            operand->line = t.line;
            operand->column = t.column;
            return operand;
          }
          if (t.text == "-" && operand->kind == ExprKind::Literal && operand->value.type == Type::Float)
          {
            operand->value.f[0] = -operand->value.f[0];
            operand->line = t.line;
            operand->column = t.column;
            return operand;
          }
          auto e = newExpr(ExprKind::Unary, t);
          e->op = t.text;
          e->args.push_back(std::move(operand));
          return finish(std::move(e), t);
        }
        if (t.text == "++" || t.text == "--")
        {
          next();
          auto target = parseUnary();
          if (target->kind != ExprKind::Name && target->kind != ExprKind::Member)
            error(t, t.text + " needs a variable.");
          auto e = newExpr(ExprKind::IncDec, t);
          e->op = t.text;
          e->prefix = true;
          e->args.push_back(std::move(target));
          return finish(std::move(e), t);
        }
        if (t.text == "(" && peek(1).kind == TokenKind::Identifier && isTypeWord(peek(1).text) && isOp(peek(2), ")"))
        {
          next();
          auto e = newExpr(ExprKind::Cast, t);
          e->castType = parseType();
          next();
          e->args.push_back(parseUnary());
          return finish(std::move(e), t);
        }
      }
      auto e = parsePostfix();
      return e;
    }

    std::unique_ptr<Expr> parsePostfix()
    {
      auto e = parsePrimary();
      const Token& t = peek();
      if (isOp(t, "++") || isOp(t, "--"))
      {
        if (e->kind != ExprKind::Name && e->kind != ExprKind::Member) error(t, t.text + " needs a variable.");
        next();
        auto inc = newExpr(ExprKind::IncDec, t);
        inc->op = t.text;
        inc->prefix = false;
        inc->args.push_back(std::move(e));
        return finish(std::move(inc), t);
      }
      return e;
    }

    std::unique_ptr<Expr> parsePrimary()
    {
      const Token& t = peek();
      switch (t.kind)
      {
        case TokenKind::Integer:
        {
          next();
          auto e = newExpr(ExprKind::Literal, t);
          bool ok = false;
          quint64 v = 0;
          if (t.text.startsWith("0x") || t.text.startsWith("0X"))
          {
            v = t.text.mid(2).toULongLong(&ok, 16);
            if (!ok || v > 0xFFFFFFFFull) v = 0xFFFFFFFFull;   // Second Life gives -1 for numbers that do not fit
          }
          else
          {
            v = t.text.toULongLong(&ok, 10);
            if (!ok || v > 0xFFFFFFFFull) v = 0xFFFFFFFFull;
          }
          e->value = Value::integer(qint32(quint32(v)));
          return e;
        }
        case TokenKind::Float:
        {
          next();
          auto e = newExpr(ExprKind::Literal, t);
          QString text = t.text;
          if (text.endsWith('f') || text.endsWith('F')) text.chop(1);
          e->value = Value::number(stringToFloat(text.startsWith('.') ? "0" + text : text));
          return e;
        }
        case TokenKind::String:
        {
          next();
          auto e = newExpr(ExprKind::Literal, t);
          e->value = Value::string(t.text);
          return e;
        }
        case TokenKind::Identifier:
        {
          if (isKeyword(t.text)) error(t, "Expected a value here, found the keyword \"" + t.text + "\".");
          next();
          if (isOp(peek(), "("))
          {
            next();
            auto e = newExpr(ExprKind::Call, t);
            e->name = t.text;
            if (!isOp(peek(), ")")) parseExpressionList(e->args);
            expectOp(")", "after the arguments of " + t.text);
            return finish(std::move(e), t);
          }
          if (isOp(peek(), "."))
          {
            next();
            const Token& m = peek();
            static const QStringList members = {"x", "y", "z", "s"};
            if (m.kind != TokenKind::Identifier || !members.contains(m.text))
              error(m, "After \".\" comes x, y, z or s, found " + describe(m) + ".");
            next();
            auto e = newExpr(ExprKind::Member, t);
            e->name = t.text;
            e->member = members.indexOf(m.text);
            return e;
          }
          auto e = newExpr(ExprKind::Name, t);
          e->name = t.text;
          return e;
        }
        case TokenKind::Operator:
        {
          if (t.text == "(")
          {
            next();
            auto e = parseExpression();
            expectOp(")", "to close the (");
            return e;
          }
          if (t.text == "[")
          {
            next();
            auto e = newExpr(ExprKind::ListLit, t);
            if (!isOp(peek(), "]")) parseExpressionList(e->args);
            expectOp("]", "to close the list");
            return finish(std::move(e), t);
          }
          if (t.text == "<")
          {
            next();
            auto e = newExpr(ExprKind::VectorLit, t);
            // the parts are read above the comparison operators, so the closing > is not taken as "greater than"
            for (int n = 0; n < 4; ++n)
            {
              DepthGuard guard(this, peek());
              e->args.push_back(parseBinary(7));
              if (isOp(peek(), ",")) { next(); continue; }
              break;
            }
            if (e->args.size() < 3) error(peek(), "A vector needs three parts <x, y, z> and a rotation four <x, y, z, s>.");
            expectOp(">", "to close the vector or rotation");
            if (e->args.size() == 4) e->kind = ExprKind::RotationLit;
            return finish(std::move(e), t);
          }
          break;
        }
        case TokenKind::End:
          break;
      }
      error(t, "Expected a value here, found " + describe(t) + ".");
    }
};

} // namespace

namespace
{
QSet<QString>& hiddenRaisedEvents() { static QSet<QString> s; return s; }
}

void Parser::hideRaisedEventForTest(const QString& name) { hiddenRaisedEvents().insert(name); }

bool Parser::eventIsRaised(const QString& name)
{
  static const QSet<QString> raised = {"state_entry", "state_exit", "timer", "listen", "touch_start", "touch", "touch_end", "run_time_permissions", "attach",
                                         "link_message", "linkset_data", "on_rez", "changed", "dataserver", "object_rez", "control", "sensor", "no_sensor",
                                         "http_response", "transaction_result", "http_request", "money", "email", "remote_data",
                                         // second gap list, step 6, part 2: collision-family events (synthetic input, no motion model)
                                         "collision_start", "collision_end", "collision", "land_collision_start", "land_collision_end", "land_collision",
                                         "moving_start", "moving_end", "at_target", "not_at_target",
                                         // step 18: raised by the rotation targets of llRotTarget after a "step" input
                                         "at_rot_target", "not_at_rot_target",
                                         // step 19: raised by llRequestExperiencePermissions
                                         "experience_permissions", "experience_permissions_denied",
                                         // WP-08 group 4: raised by the damage and game_control inputs (and llDamage)
                                         "on_damage", "final_damage", "on_death", "game_control",
                                         // WP-08 pathfinding: raised by the "step" input for a character (llCreateCharacter)
                                         "path_update"};
  return !hiddenRaisedEvents().contains(name) && raised.contains(name);
}

Parser::Result Parser::parse(const QString& source)
{
  Result result;
  const Lexer::Result lexed = Lexer::tokenize(source);
  if (!lexed.ok())
  {
    result.errors.push_back(Diagnostic{lexed.line, lexed.column, lexed.error});
    return result;
  }
  std::unique_ptr<Script> script;
  try
  {
    SyntaxParser parser(lexed.tokens);
    script = parser.parseScript();
  }
  catch (const SyntaxError& e)
  {
    result.errors.push_back(Diagnostic{e.line, e.column, e.message});
    return result;
  }
  runChecker(*script, result.errors, result.warnings);
  script->tokens = int(lexed.tokens.size()) - 1;
  result.script = std::move(script);
  return result;
}

} // namespace lsl
