/*
 * PinglyMotion Script Lab - the code box of the script editor (line numbers, marks, keys, suggestions)
 *
 * The class LabCodeEdit (labeditor.h); labeditor.cpp has the editor around it (LabEditor).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QClipboard>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QIntValidator>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QThread>
#include <QScrollBar>
#include <QTextBlock>
#include <QToolTip>
#include <QVBoxLayout>

#include "logging.h"
#include "lsl/lsl2slua.h"
#include "lua/sluascript.h"
#include "lslhighlighter.h"
#include "rlvsuggest.h"
#include "lucideicons.h"
#include "scriptlabsection.h"
#include "theme.h"
#include "usersettings.h"

#include "labeditor.h"

namespace
{
  using namespace Theme::Size;

  bool paletteIsDark(const QPalette& palette) { return palette.color(QPalette::Window).lightness() < 128; }

  QColor token(Theme::Token t, bool dark) { return Theme::color(t, dark); }

  // which characters of an LSL text are code (not inside a string or a comment)
  QVector<bool> codeMask(const QString& text)
  {
    const int n = int(text.size());
    QVector<bool> code(n, true);
    int i = 0;
    while (i < n)
    {
      const QChar c = text.at(i);
      if (c == QLatin1Char('/') && i + 1 < n && text.at(i + 1) == QLatin1Char('/'))
      {
        while (i < n && text.at(i) != QLatin1Char('\n')) code[i++] = false;
        continue;
      }
      if (c == QLatin1Char('/') && i + 1 < n && text.at(i + 1) == QLatin1Char('*'))
      {
        code[i] = code[i + 1] = false;
        i += 2;
        while (i < n && !(text.at(i) == QLatin1Char('*') && i + 1 < n && text.at(i + 1) == QLatin1Char('/'))) code[i++] = false;
        if (i < n) { code[i] = false; if (i + 1 < n) code[i + 1] = false; i += 2; }
        continue;
      }
      if (c == QLatin1Char('"'))
      {
        code[i++] = false;
        while (i < n && text.at(i) != QLatin1Char('"') && text.at(i) != QLatin1Char('\n'))
        {
          if (text.at(i) == QLatin1Char('\\') && i + 1 < n) code[i++] = false;
          code[i++] = false;
        }
        if (i < n && text.at(i) == QLatin1Char('"')) code[i++] = false;
        continue;
      }
      ++i;
    }
    return code;
  }

  QString leadingSpace(const QString& line)
  {
    int i = 0;
    while (i < line.size() && (line.at(i) == QLatin1Char(' ') || line.at(i) == QLatin1Char('\t'))) ++i;
    return line.left(i);
  }
}

// ---------------------------------------------------------------------------------------------
// LabCodeEdit

class LabCodeEdit::Numbers : public QWidget
{
  public:
    explicit Numbers(LabCodeEdit* edit) : QWidget(edit), m_edit(edit) { setObjectName("labEditorLineNumbers"); }
    QSize sizeHint() const override { return QSize(m_edit->numberWidth(), 0); }
  protected:
    void paintEvent(QPaintEvent* event) override { m_edit->paintNumbers(event); }
  private:
    LabCodeEdit* m_edit;
};

LabCodeEdit::LabCodeEdit(QWidget* parent) :
  QPlainTextEdit(parent),
  m_numbers(new Numbers(this)),
  m_highlighter(nullptr)
{
  setObjectName("labEditorText");
  setLineWrapMode(QPlainTextEdit::NoWrap);
  setTabChangesFocus(false);
  m_dark = paletteIsDark(palette());
  m_highlighter = new LslHighlighter(document(), m_dark);
  applyFixedFont();
  connect(this, &QPlainTextEdit::blockCountChanged, this, [this](int) { updateMargin(); });
  connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect& rect, int dy)
  {
    if (dy) m_numbers->scroll(0, dy);
    else m_numbers->update(0, rect.y(), m_numbers->width(), rect.height());
    if (dy && suggestionsVisible()) placePopup();
  });
  connect(this, &QPlainTextEdit::cursorPositionChanged, this, &LabCodeEdit::updateBracketPair);
  connect(this, &QPlainTextEdit::textChanged, this, &LabCodeEdit::updateBracketPair);
  updateMargin();

  // the suggestion list (job F2): a child of the text box, never a window of its own and never
  // the focus, so the keys stay in the text and the list cannot take Enter by itself
  m_popup = new QFrame(this);
  m_popup->setObjectName("labSuggestPopup");
  m_popup->setFocusPolicy(Qt::NoFocus);
  m_popup->setAutoFillBackground(true);
  QVBoxLayout* popup = new QVBoxLayout(m_popup);
  popup->setContentsMargins(spacingXs, spacingXs, spacingXs, spacingXs);
  popup->setSpacing(spacingXs);
  m_list = new QListWidget(m_popup);
  m_list->setObjectName("labSuggestList");
  m_list->setFocusPolicy(Qt::NoFocus);
  m_list->setSelectionMode(QAbstractItemView::SingleSelection);
  m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_list->setUniformItemSizes(true);
  m_list->setAccessibleName(tr("Suggestions"));
  popup->addWidget(m_list);
  m_help = new QLabel(m_popup);
  m_help->setObjectName("labSuggestHelp");
  m_help->setWordWrap(true);
  popup->addWidget(m_help);
  m_detail = new QLabel(m_popup);
  m_detail->setObjectName("labSuggestDetail");
  m_detail->setWordWrap(true);
  popup->addWidget(m_detail);
  // an RLV command's example (job R3): shown in both modes, Ctrl+Enter puts it in (charter P12)
  m_example = new QLabel(m_popup);
  m_example->setObjectName("labSuggestExample");
  m_example->setWordWrap(true);
  m_example->setTextFormat(Qt::PlainText);
  popup->addWidget(m_example);
  m_hint = new QLabel(tr("Press Down to pick, then Enter or Tab. Esc closes the list."), m_popup);
  m_hint->setObjectName("labSuggestHint");
  m_hint->setWordWrap(true);
  popup->addWidget(m_hint);
  m_popup->hide();
  connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item)
  {
    setSuggestionRow(m_list->row(item));
    takeSuggestion();
  });
  stylePopup();

  // RLV commands after "@" inside the owner-say text (job R3)
  m_rlv = std::make_shared<LabSuggest::RlvProvider>();
  m_engine.addProvider(m_rlv);
}

void LabCodeEdit::setRlvMode(Rlv::Mode mode)
{
  m_rlv->setMode(mode);
  if (suggestionsVisible()) refreshSuggestions();
}

Rlv::Mode LabCodeEdit::rlvMode() const
{
  return m_rlv->mode();
}

QString LabCodeEdit::suggestionRowText(int row) const
{
  return row >= 0 && row < m_list->count() ? m_list->item(row)->text() : QString();
}

void LabCodeEdit::applyFixedFont()
{
  // the system's fixed-width face; only the face is set here, so the size still comes from the
  // program's font and follows View > Text size and Setup (charter P9)
  QFont font;
  font.setFamilies(QStringList{QFontDatabase::systemFont(QFontDatabase::FixedFont).family()});
  font.setStyleHint(QFont::Monospace);
  font.setFixedPitch(true);
  m_settingFont = true;
  setFont(font);
  m_settingFont = false;
  fontChanged();
}

void LabCodeEdit::fontChanged()
{
  setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * IndentWidth);
  updateMargin();
}

void LabCodeEdit::setDark(bool dark)
{
  m_dark = dark;
  m_highlighter->setDark(dark);
  stylePopup();
  setExtraSelections(makeMarks());
  m_numbers->update();
  viewport()->update();
}

void LabCodeEdit::changeEvent(QEvent* event)
{
  QPlainTextEdit::changeEvent(event);
  if (event->type() == QEvent::FontChange && !m_settingFont) fontChanged();
  else if (event->type() == QEvent::PaletteChange && paletteIsDark(palette()) != m_dark) setDark(paletteIsDark(palette()));
}

int LabCodeEdit::numberWidth() const
{
  const int digits = int(QString::number(qMax(1, blockCount())).size());
  // an icon place for the error or warning mark, then the number
  return spacingXs + iconSmall + spacingXs + fontMetrics().horizontalAdvance(QLatin1Char('9')) * qMax(2, digits) + spacingS;
}

void LabCodeEdit::updateMargin()
{
  setViewportMargins(numberWidth(), 0, 0, 0);
  const QRect inner = contentsRect();
  m_numbers->setGeometry(QRect(inner.left(), inner.top(), numberWidth(), inner.height()));
}

void LabCodeEdit::resizeEvent(QResizeEvent* event)
{
  QPlainTextEdit::resizeEvent(event);
  updateMargin();
  if (suggestionsVisible()) placePopup();
}

QList<int> LabCodeEdit::errorLines() const
{
  QList<int> out;
  for (const LabProblem& p : m_problems)
    if (p.error && !out.contains(p.line)) out << p.line;
  std::sort(out.begin(), out.end());
  return out;
}

QList<int> LabCodeEdit::warningLines() const
{
  const QList<int> errors = errorLines();
  QList<int> out;
  for (const LabProblem& p : m_problems)
    if (!p.error && !errors.contains(p.line) && !out.contains(p.line)) out << p.line;
  std::sort(out.begin(), out.end());
  return out;
}

void LabCodeEdit::paintNumbers(QPaintEvent* event)
{
  QPainter painter(m_numbers);
  painter.fillRect(event->rect(), palette().color(QPalette::Window));
  const QList<int> errors = errorLines();
  const QList<int> warnings = warningLines();
  const QColor danger = token(Theme::Token::Danger, m_dark);
  const QColor warning = token(Theme::Token::Warning, m_dark);
  const QColor muted = token(Theme::Token::TextMuted, m_dark);
  const QColor disabled = token(Theme::Token::TextDisabled, m_dark);
  const QPixmap errorIcon = LucideIcons::icon(QStringLiteral("circle-x"), danger, disabled).pixmap(iconSmall, iconSmall);
  const QPixmap warningIcon = LucideIcons::icon(QStringLiteral("triangle-alert"), warning, disabled).pixmap(iconSmall, iconSmall);
  QTextBlock block = firstVisibleBlock();
  int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
  const int lineHeight = fontMetrics().height();
  while (block.isValid() && top <= event->rect().bottom())
  {
    const int bottom = top + qRound(blockBoundingRect(block).height());
    if (block.isVisible() && bottom >= event->rect().top())
    {
      const int line = block.blockNumber() + 1;
      const bool error = errors.contains(line);
      const bool warn = warnings.contains(line);
      if (error || warn)
        painter.drawPixmap(spacingXs, top + qMax(0, (lineHeight - iconSmall) / 2), error ? errorIcon : warningIcon);
      QFont font = this->font();
      font.setWeight(error ? QFont::Bold : QFont::Normal);
      painter.setFont(font);
      painter.setPen(error ? danger : warn ? warning : muted);
      painter.drawText(0, top, m_numbers->width() - spacingS, lineHeight, Qt::AlignRight, QString::number(line));
    }
    block = block.next();
    top = bottom;
  }
}

void LabCodeEdit::setProblems(const QList<LabProblem>& problems)
{
  m_problems = problems;
  setExtraSelections(makeMarks());
  m_numbers->update();
}

QList<QTextEdit::ExtraSelection> LabCodeEdit::makeMarks() const
{
  QList<QTextEdit::ExtraSelection> marks;
  for (const LabProblem& p : m_problems)
  {
    const QTextBlock block = document()->findBlockByNumber(p.line - 1);
    if (!block.isValid()) continue;
    QTextEdit::ExtraSelection mark;
    mark.cursor = QTextCursor(block);
    mark.cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    mark.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
    mark.format.setUnderlineColor(token(p.error ? Theme::Token::Danger : Theme::Token::Warning, m_dark));
    mark.format.setToolTip(p.message);
    marks << mark;
  }
  return marks;
}

int LabCodeEdit::matchingBracket(const QString& text, int pos)
{
  if (pos < 0 || pos >= text.size()) return -1;
  static const QString open = QStringLiteral("([{");
  static const QString close = QStringLiteral(")]}");
  const QChar c = text.at(pos);
  const int o = int(open.indexOf(c));
  const int cl = int(close.indexOf(c));
  if (o < 0 && cl < 0) return -1;
  const QVector<bool> code = codeMask(text);
  if (!code.at(pos)) return -1;
  const QChar mine = c;
  const QChar other = o >= 0 ? close.at(o) : open.at(cl);
  const int step = o >= 0 ? 1 : -1;
  int depth = 0;
  for (int i = pos; i >= 0 && i < text.size(); i += step)
  {
    if (!code.at(i)) continue;
    const QChar ch = text.at(i);
    if (ch == mine) ++depth;
    else if (ch == other && --depth == 0) return i;
  }
  return -1;
}

void LabCodeEdit::updateBracketPair()
{
  const QPair<int, int> before = m_bracketPair;
  m_bracketPair = qMakePair(-1, -1);
  const QString text = document()->toPlainText();
  const int pos = textCursor().position();
  // the bracket right of the cursor first, then the one left of it
  for (int at : {pos, pos - 1})
  {
    const int match = matchingBracket(text, at);
    if (match >= 0)
    {
      m_bracketPair = qMakePair(qMin(at, match), qMax(at, match));
      break;
    }
  }
  if (before != m_bracketPair) viewport()->update();
}

void LabCodeEdit::paintEvent(QPaintEvent* event)
{
  QPlainTextEdit::paintEvent(event);
  if (m_bracketPair.first < 0) return;
  // the pair: a box in the focus ring colour round each bracket (a shape, not only a colour)
  QPainter painter(viewport());
  painter.setRenderHint(QPainter::Antialiasing);
  QPen pen(token(Theme::Token::FocusRing, m_dark));
  pen.setWidthF(1.5);
  painter.setPen(pen);
  painter.setBrush(Qt::NoBrush);
  for (int pos : {m_bracketPair.first, m_bracketPair.second})
  {
    QTextCursor c(document());
    c.setPosition(pos);
    const QRect r = cursorRect(c);
    const int w = fontMetrics().horizontalAdvance(document()->characterAt(pos));
    painter.drawRoundedRect(QRectF(r.left() + 0.5, r.top() + 0.5, w, r.height() - 1), radiusSmall / 2.0, radiusSmall / 2.0);
  }
}

bool LabCodeEdit::event(QEvent* event)
{
  if (event->type() == QEvent::ShortcutOverride)
  {
    // the editor's own keys win over the window's while the text box has the focus
    // (File > Save is Ctrl+S too; Tab hides panels only in the 3D view, but keep it here anyway)
    QKeyEvent* key = static_cast<QKeyEvent*>(event);
    const Qt::KeyboardModifiers mods = key->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    const int k = key->key();
    const bool ctrl = mods == Qt::ControlModifier;
    if ((ctrl && (k == Qt::Key_S || k == Qt::Key_F || k == Qt::Key_G || k == Qt::Key_Space)) || k == Qt::Key_Tab || k == Qt::Key_Backtab
        || (mods == Qt::NoModifier && (k == Qt::Key_Escape || k == Qt::Key_F3)))
    {
      event->accept();
      return true;
    }
  }
  if (event->type() == QEvent::ToolTip)
  {
    // the message of an error or warning line, where the mouse rests on it
    QHelpEvent* help = static_cast<QHelpEvent*>(event);
    const QPoint inViewport = viewport()->mapFrom(this, help->pos());
    const int line = cursorForPosition(inViewport).blockNumber() + 1;
    QStringList messages;
    for (const LabProblem& p : m_problems)
      if (p.line == line) messages << p.message;
    if (!messages.isEmpty())
    {
      QToolTip::showText(help->globalPos(), messages.join(QLatin1Char('\n')), this);
      return true;
    }
  }
  return QPlainTextEdit::event(event);
}

void LabCodeEdit::focusInEvent(QFocusEvent* event)
{
  QPlainTextEdit::focusInEvent(event);
  if (!m_hadFocus)
  {
    m_hadFocus = true;
    emit firstFocus();
  }
}

void LabCodeEdit::indentSelection(bool back)
{
  QTextCursor cursor = textCursor();
  const int start = cursor.selectionStart();
  const int end = cursor.selectionEnd();
  QTextBlock first = document()->findBlock(start);
  QTextBlock last = document()->findBlock(end);
  // a selection that ends at the start of a line does not take that line
  if (last != first && end == last.position()) last = last.previous();
  cursor.beginEditBlock();
  for (QTextBlock b = first; b.isValid(); b = b.next())
  {
    QTextCursor c(b);
    if (back)
    {
      const QString lead = leadingSpace(b.text());
      int remove = 0;
      while (remove < lead.size() && remove < IndentWidth && lead.at(remove) == QLatin1Char(' ')) ++remove;
      if (remove == 0 && !lead.isEmpty() && lead.at(0) == QLatin1Char('\t')) remove = 1;
      c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, remove);
      c.removeSelectedText();
    }
    else
      c.insertText(QString(IndentWidth, QLatin1Char(' ')));
    if (b == last) break;
  }
  cursor.endEditBlock();
}

void LabCodeEdit::keyPressEvent(QKeyEvent* event)
{
  const int k = event->key();
  const Qt::KeyboardModifiers mods = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
  const QString typed = event->text();
  // the suggestion list takes its keys first (arrows; Enter and Tab only once moved into it)
  if (suggestionKey(event)) return;
  editKey(event);
  afterKey(k, mods, typed);
}

void LabCodeEdit::editKey(QKeyEvent* event)
{
  const int k = event->key();
  const Qt::KeyboardModifiers mods = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);

  if (k == Qt::Key_Escape && mods == Qt::NoModifier)
  {
    m_escArmed = true;
    emit escapePressed();
    event->accept();
    return;
  }
  const bool armed = m_escArmed;
  if (k != Qt::Key_Shift) m_escArmed = false;

  if (mods == Qt::ControlModifier && k == Qt::Key_S) { emit saveRequested(); return; }
  if (mods == Qt::ControlModifier && k == Qt::Key_F) { emit findRequested(); return; }
  if (mods == Qt::ControlModifier && k == Qt::Key_G) { emit goToLineRequested(); return; }

  if (k == Qt::Key_Tab && mods == Qt::NoModifier)
  {
    if (armed) { QWidget::focusNextPrevChild(true); return; }   // QPlainTextEdit's own refuses while Tab types
    QTextCursor cursor = textCursor();
    if (cursor.hasSelection() && document()->findBlock(cursor.selectionStart()) != document()->findBlock(cursor.selectionEnd()))
    {
      indentSelection(false);
      return;
    }
    // spaces to the next indent stop
    const int column = cursor.positionInBlock();
    cursor.insertText(QString(IndentWidth - column % IndentWidth, QLatin1Char(' ')));
    return;
  }
  if (k == Qt::Key_Backtab || (k == Qt::Key_Tab && mods == Qt::ShiftModifier))
  {
    if (armed) { QWidget::focusNextPrevChild(false); return; }
    indentSelection(true);
    return;
  }

  if ((k == Qt::Key_Return || k == Qt::Key_Enter) && (mods == Qt::NoModifier || mods == Qt::ShiftModifier))
  {
    // a new line keeps the indent; one step more after "{"; "{|}" opens a block with the cursor inside
    QTextCursor cursor = textCursor();
    cursor.beginEditBlock();
    cursor.removeSelectedText();
    const QString line = cursor.block().text();
    const int column = cursor.positionInBlock();
    const QString before = line.left(column);
    const QString after = line.mid(column);
    const QString lead = leadingSpace(line).left(column);
    const QString step(IndentWidth, QLatin1Char(' '));
    const bool opens = before.trimmed().endsWith(QLatin1Char('{'));
    const bool closesNext = after.trimmed().startsWith(QLatin1Char('}'));
    // drop the spaces right of the cursor, so the new line starts at the indent
    int spaces = 0;
    while (spaces < after.size() && after.at(spaces) == QLatin1Char(' ')) ++spaces;
    cursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, spaces);
    cursor.removeSelectedText();
    if (opens && closesNext)
    {
      cursor.insertText(QLatin1Char('\n') + lead + step);
      const int inside = cursor.position();
      cursor.insertText(QLatin1Char('\n') + lead);
      cursor.setPosition(inside);
    }
    else
      cursor.insertText(QLatin1Char('\n') + lead + (opens ? step : QString()));
    cursor.endEditBlock();
    setTextCursor(cursor);
    ensureCursorVisible();
    return;
  }

  const QString typed = event->text();
  if (typed == QStringLiteral("}") && !textCursor().hasSelection())
  {
    // "}" on a line with only spaces before it goes back one step
    QTextCursor cursor = textCursor();
    const QString before = cursor.block().text().left(cursor.positionInBlock());
    if (!before.isEmpty() && before.trimmed().isEmpty())
    {
      cursor.beginEditBlock();
      int remove = 0;
      while (remove < IndentWidth && remove < before.size() && before.at(before.size() - 1 - remove) == QLatin1Char(' ')) ++remove;
      cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, remove);
      cursor.insertText(QStringLiteral("}"));
      cursor.endEditBlock();
      setTextCursor(cursor);
      return;
    }
  }
  if (typed == QStringLiteral("\""))
  {
    QTextCursor cursor = textCursor();
    const QString text = document()->toPlainText();
    const int pos = cursor.position();
    const QChar next = pos < text.size() ? text.at(pos) : QChar();
    const QChar prev = pos > 0 ? text.at(pos - 1) : QChar();
    if (cursor.hasSelection())
    {
      // a selection gets quotes round it
      const QString inside = cursor.selectedText();
      cursor.beginEditBlock();
      cursor.insertText(QLatin1Char('"') + inside + QLatin1Char('"'));
      cursor.endEditBlock();
      setTextCursor(cursor);
      return;
    }
    if (next == QLatin1Char('"') && prev != QLatin1Char('\\'))
    {
      // the closing quote is already there: step over it
      cursor.movePosition(QTextCursor::Right);
      setTextCursor(cursor);
      return;
    }
    const bool inCode = pos >= text.size() || codeMask(text).value(pos, true);
    const bool wordNext = !next.isNull() && (next.isLetterOrNumber() || next == QLatin1Char('_'));
    if (prev != QLatin1Char('\\') && inCode && !wordNext)
    {
      cursor.beginEditBlock();
      cursor.insertText(QStringLiteral("\"\""));
      cursor.endEditBlock();
      cursor.movePosition(QTextCursor::Left);
      setTextCursor(cursor);
      return;
    }
  }
  QPlainTextEdit::keyPressEvent(event);
}

// ---------------------------------------------------------------------------------------------
// Suggestions (lane 1, job F2)

bool LabCodeEdit::suggestionsVisible() const
{
  return m_popup && !m_popup->isHidden();
}

QStringList LabCodeEdit::suggestionNames() const
{
  QStringList names;
  for (const LabSuggest::Item& it : m_items) names << it.name;
  return names;
}

void LabCodeEdit::setSuggestOnRequestOnly(bool on)
{
  m_onRequestOnly = on;
  if (on && suggestionsVisible() && !m_requested) hideSuggestions();
}

void LabCodeEdit::setExpertHelp(bool on)
{
  m_expertHelp = on;
  setSuggestionRow(m_row);
  if (suggestionsVisible()) placePopup();
}

void LabCodeEdit::setSuggestHints(bool on)
{
  m_suggestHints = on;
  m_hint->setVisible(on);
  if (suggestionsVisible()) placePopup();
}

bool LabCodeEdit::showSuggestions()
{
  m_held = false;
  m_requested = true;
  const QList<LabSuggest::Item> items = m_engine.suggest(toPlainText(), textCursor().position(), true);
  if (items.isEmpty())
  {
    hideSuggestions();
    return false;
  }
  fillSuggestions(items);
  return true;
}

void LabCodeEdit::hideSuggestions()
{
  m_popup->hide();
  m_items.clear();
  m_list->clear();
  m_row = -1;
  m_inList = false;
  m_requested = false;
}

void LabCodeEdit::refreshSuggestions()
{
  if (m_held) { hideSuggestions(); return; }
  if (!suggestionsVisible() && m_onRequestOnly) return;
  const bool requested = suggestionsVisible() && m_requested;
  const QList<LabSuggest::Item> items = m_engine.suggest(toPlainText(), textCursor().position(), requested);
  if (items.isEmpty()) { hideSuggestions(); return; }
  m_requested = requested;
  fillSuggestions(items);
}

void LabCodeEdit::refreshAfterSymbol()
{
  // a character that cannot be in a name closes the list, unless a provider has something for
  // the place it leads to without being asked: "@", ":", "=" and "," in an RLV line (job R3)
  if (m_held || (!suggestionsVisible() && m_onRequestOnly)) { hideSuggestions(); return; }
  const QList<LabSuggest::Item> items = m_engine.suggest(toPlainText(), textCursor().position(), false);
  if (items.isEmpty()) { hideSuggestions(); return; }
  m_requested = false;
  fillSuggestions(items);
}

void LabCodeEdit::fillSuggestions(const QList<LabSuggest::Item>& items)
{
  m_items = items;
  m_inList = false;   // a new list: Enter and Tab are a line break and an indent again
  m_list->clear();
  for (const LabSuggest::Item& it : items)
  {
    // a mark such as "RLVa only" is a word after the name, never only a colour (charter P10)
    QListWidgetItem* row = new QListWidgetItem(it.mark.isEmpty() ? it.name : tr("%1 (%2)").arg(it.name, it.mark), m_list);
    row->setToolTip(it.mark.isEmpty() ? LabSuggest::kindWord(it.kind) : LabSuggest::kindWord(it.kind) + QStringLiteral(" · ") + it.mark);
  }
  m_list->clearSelection();
  m_popup->show();
  m_popup->raise();
  setSuggestionRow(0);
  placePopup();
}

void LabCodeEdit::setSuggestionRow(int row)
{
  if (m_items.isEmpty()) { m_row = -1; m_help->clear(); m_detail->clear(); m_example->clear(); m_example->hide(); return; }
  m_row = qBound(0, row, int(m_items.size()) - 1);
  const LabSuggest::Item& it = m_items.at(m_row);
  m_help->setText(it.plain);
  m_detail->setText(it.detail);
  m_detail->setVisible(m_expertHelp && !it.detail.isEmpty());
  m_example->setText(it.example.isEmpty() ? QString() : tr("Ctrl+Enter puts in the example: %1").arg(it.example));
  m_example->setVisible(!it.example.isEmpty());
  m_hint->setVisible(m_suggestHints);
  // the chosen row: the selection fill and bold text (a shape, not only a colour, charter P10);
  // before an arrow key nothing is chosen, the help shows the first row
  for (int i = 0; i < m_list->count(); ++i)
  {
    QFont f = m_list->font();
    f.setWeight(m_inList && i == m_row ? QFont::DemiBold : QFont::Normal);
    m_list->item(i)->setFont(f);
  }
  if (m_inList)
  {
    m_list->setCurrentRow(m_row);
    m_list->item(m_row)->setSelected(true);
  }
  else
    m_list->clearSelection();
  m_list->scrollToItem(m_list->item(m_row));
}

void LabCodeEdit::placePopup()
{
  if (!suggestionsVisible()) return;
  const QFontMetrics fm(m_list->font());
  // the bold row is the tallest one: room for it in every row
  QFont bold = m_list->font();
  bold.setWeight(QFont::DemiBold);
  const int rowHeight = qMax(QFontMetrics(bold).height() + spacingXs, m_list->sizeHintForRow(0));
  const int rows = qMin(6, int(m_list->count()));
  m_list->setFixedHeight(rows * rowHeight + 2 * m_list->frameWidth());
  const QRect inner = contentsRect();
  const int width = qMax(120, qMin(inner.width() - 2 * spacingXs, qMax(fm.horizontalAdvance(QLatin1Char('m')) * 34, 240)));
  m_popup->setFixedWidth(width);
  // the height the wrapped help lines need at this width
  m_popup->layout()->invalidate();
  m_popup->layout()->activate();
  const int wanted = m_popup->layout()->hasHeightForWidth() ? m_popup->layout()->totalHeightForWidth(width)
                                                           : m_popup->layout()->totalSizeHint().height();
  const int height = qMin(wanted, inner.height());
  m_popup->setFixedHeight(height);
  const QRect cursor = cursorRect().translated(viewport()->geometry().topLeft());
  int x = qBound(inner.left(), cursor.left(), qMax(inner.left(), inner.right() - width));
  int y = cursor.bottom() + 2;
  if (y + height > inner.bottom() && cursor.top() - 2 - height >= inner.top()) y = cursor.top() - 2 - height;
  y = qMax(inner.top(), qMin(y, inner.bottom() - height));
  m_popup->move(x, y);
}

void LabCodeEdit::stylePopup()
{
  if (!m_popup) return;
  const QColor raised = token(Theme::Token::SurfaceRaised, m_dark);
  const QColor border = token(Theme::Token::Border, m_dark);
  const QColor text = token(Theme::Token::Text, m_dark);
  const QColor muted = token(Theme::Token::TextMuted, m_dark);
  m_popup->setStyleSheet(QStringLiteral(
    "QFrame#labSuggestPopup { background: %1; border: 1px solid %2; border-radius: %3px; }"
    "QListWidget#labSuggestList { background: %1; color: %4; border: none; }"
    "QListWidget#labSuggestList::item:selected { background: %5; color: %6; }"
    "QLabel#labSuggestHelp { color: %4; background: transparent; }"
    "QLabel#labSuggestDetail, QLabel#labSuggestHint, QLabel#labSuggestExample { color: %7; background: transparent; }")
    .arg(raised.name(), border.name()).arg(radiusSmall)
    .arg(text.name(), token(Theme::Token::Selection, m_dark).name(), token(Theme::Token::OnAccent, m_dark).name(), muted.name()));
}

bool LabCodeEdit::suggestionKey(QKeyEvent* event)
{
  const int k = event->key();
  const Qt::KeyboardModifiers mods = event->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
  if (mods == Qt::ControlModifier && k == Qt::Key_Space)
  {
    m_escArmed = false;
    if (!suggestionsVisible()) showSuggestions();
    event->accept();
    return true;
  }
  if (!suggestionsVisible()) return false;
  if (mods == Qt::NoModifier && (k == Qt::Key_Down || k == Qt::Key_Up))
  {
    if (!m_inList)
    {
      m_inList = true;
      setSuggestionRow(k == Qt::Key_Down ? 0 : int(m_items.size()) - 1);
    }
    else
    {
      const int n = int(m_items.size());
      setSuggestionRow((m_row + (k == Qt::Key_Down ? 1 : -1) + n) % n);
    }
    event->accept();
    return true;
  }
  if (mods == Qt::NoModifier && (k == Qt::Key_PageDown || k == Qt::Key_PageUp) && m_inList)
  {
    setSuggestionRow(m_row + (k == Qt::Key_PageDown ? 5 : -5));
    event->accept();
    return true;
  }
  // Ctrl+Enter puts in the highlighted command's example (job R3); a key of its own, so plain
  // Enter still never takes anything by itself
  if (mods == Qt::ControlModifier && (k == Qt::Key_Return || k == Qt::Key_Enter)
      && m_row >= 0 && m_row < m_items.size() && !m_items.at(m_row).example.isEmpty())
  {
    takeExample();
    event->accept();
    return true;
  }
  if (mods == Qt::NoModifier && (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_Tab))
  {
    if (m_inList)
    {
      takeSuggestion();
      event->accept();
      return true;
    }
    hideSuggestions();   // not moved into the list: a line break or an indent as always
    return false;
  }
  if (k == Qt::Key_Escape)
  {
    hideSuggestions();
    m_held = true;       // it stays closed until typing goes on
    return false;        // and Esc still arms the way out (Esc, then Tab)
  }
  return false;
}

void LabCodeEdit::afterKey(int key, Qt::KeyboardModifiers mods, const QString& typed)
{
  if (key == Qt::Key_Escape) return;
  const bool plainTyping = !typed.isEmpty() && typed.at(0).isPrint() && !(mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
  if (plainTyping)
  {
    m_held = false;
    if (m_engine.language().isNameChar(typed.at(typed.size() - 1))) refreshSuggestions();
    else refreshAfterSymbol();
    return;
  }
  if (key == Qt::Key_Backspace || key == Qt::Key_Delete)
  {
    if (suggestionsVisible()) refreshSuggestions();
    return;
  }
  if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta) return;
  if (suggestionsVisible()) hideSuggestions();
}

void LabCodeEdit::takeSuggestion()
{
  if (m_row < 0 || m_row >= m_items.size()) return;
  const LabSuggest::Item item = m_items.at(m_row);
  const QString text = toPlainText();
  const LabSuggest::Context context = m_engine.context(text, textCursor().position(), true);
  const LabSuggest::Insertion insertion = LabSuggest::insertionFor(item, text.mid(context.cursor));
  // one undo step: the typed part of the name is replaced by the whole name
  QTextCursor cursor = textCursor();
  cursor.beginEditBlock();
  const int from = item.replaceFrom >= 0 && item.replaceFrom <= context.cursor ? item.replaceFrom : context.prefixStart;
  cursor.setPosition(from);
  cursor.setPosition(context.cursor, QTextCursor::KeepAnchor);
  cursor.insertText(insertion.text);
  cursor.endEditBlock();
  cursor.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, insertion.cursorBack);
  setTextCursor(cursor);
  hideSuggestions();
  emit suggestionTaken(item.name);
}

void LabCodeEdit::takeExample()
{
  if (m_row < 0 || m_row >= m_items.size()) return;
  const LabSuggest::Item item = m_items.at(m_row);
  const int end = textCursor().position();
  if (item.example.isEmpty() || item.exampleFrom < 0 || item.exampleFrom > end) return;
  // one undo step: the command typed so far is replaced by the whole example
  QTextCursor cursor = textCursor();
  cursor.beginEditBlock();
  cursor.setPosition(item.exampleFrom);
  cursor.setPosition(end, QTextCursor::KeepAnchor);
  cursor.insertText(item.exampleInsert);
  cursor.endEditBlock();
  setTextCursor(cursor);
  hideSuggestions();
  emit suggestionTaken(item.name);
}

void LabCodeEdit::focusOutEvent(QFocusEvent* event)
{
  QPlainTextEdit::focusOutEvent(event);
  hideSuggestions();
}

void LabCodeEdit::mousePressEvent(QMouseEvent* event)
{
  hideSuggestions();
  QPlainTextEdit::mousePressEvent(event);
}
