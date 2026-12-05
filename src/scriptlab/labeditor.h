/*
 * PinglyMotion Script Lab - the script editor in the Live page (lane 1, job F1)
 *
 * The script of the Live page in the program's own text box (QPlainTextEdit,
 * no outside editor component): editable, with LSL syntax colours from the
 * theme tokens (lslhighlighter.h), line numbers with error and warning marks,
 * undo and redo that survive saving, an unsaved mark, Save (Ctrl+S) that
 * writes the file so the folder watch checks and runs it, and a clear line
 * after the run ("Saved and run 15:30. 0 errors.").
 *
 * What the user types is never overwritten: when the file changes on disk
 * while there are unsaved edits, the editor asks once (Keep my changes, Load
 * the new one, Show the difference) and does nothing until answered. Loading
 * the new file is one undo step, so Ctrl+Z brings the edits back.
 *
 * Keys: Ctrl+S save, Ctrl+F find (Enter or F3 next, Shift+Enter previous),
 * Ctrl+G go to line, Ctrl+Z and Ctrl+Shift+Z (Ctrl+Y) undo and redo, Tab and
 * Shift+Tab indent, Enter keeps the indent (one more after "{"), "}" on an
 * empty line goes back one step, a typed quote gets its closing quote. Tab
 * inserts an indent, so Esc then Tab moves the focus on (WCAG 2.1.2); the
 * message line says so the first time the text box gets the focus.
 *
 * Starter help (charter P4): with no script, "New from example" offers the
 * scripts in examples/scriptlab, and a short card says what an RLV line is
 * (hidden when hints are off).
 *
 * Suggestions (lane 1, job F2): while typing a name, a list of names from the
 * suggestion engine (labsuggest.h) comes up under the cursor, with help for the
 * highlighted one (a plain sentence; in Expert mode also a dense line). The list
 * never takes Enter or Tab by itself: only after the user moved into it with an
 * arrow key. Esc closes it until typing goes on; Ctrl+Space opens it. Setup can
 * make it come only with Ctrl+Space.
 *
 * RLV (lane 1, job R3): inside llOwnerSay("@...") the list comes up by itself after "@", ":",
 * "=" and "," with the RLV commands, their options and forms (rlvsuggest.h). The help adds
 * the command's example; Ctrl+Enter puts it in. Commands only RLVa knows are marked
 * "(RLVa only)" while the panel's viewer rule is RLV (setRlvMode). The RLV warnings of the
 * static check come through setProblems.
 *
 * Language choice (lane 1, job F3): behind the Lua switch in Setup (off at
 * start) the tool row shows LSL or SLua at its right end. With the switch off nothing
 * says Lua anywhere and the language is LSL. WP-20 part 2: with the switch on, the
 * folder watch checks and runs .luau and .slua files as SLua (labwatcher.h), so
 * opening such a file (or turning the switch on while one is open) sets the choice
 * to SLua, and any other file sets it to LSL; a choice made in the box afterwards stays.
 *
 * Convert to SLua: at the right end of the message line, a button under the text box converts the script in the editor with
 * the LSL-to-SLua converter (lsl/lsl2slua.h). The result is in a read-only pane over the text box,
 * with the converter's warnings in plain words and a Copy button. The script is not changed and
 * the converted text is not run (save it as a .luau file to check and run it).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LABEDITOR_H
#define LABEDITOR_H

#include <QColor>
#include <QList>
#include <QPlainTextEdit>
#include <QPointer>
#include <QString>
#include <QTime>
#include <QWidget>
#include <memory>

#include "labsuggest.h"
#include "rlvbehaviours.h"

class LslHighlighter;
class QComboBox;
class QFrame;
class QListWidget;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QToolButton;
class ScriptLabFrame;
namespace LabSuggest { class RlvProvider; }

// one error or warning to mark in the text (line and column count from 1)
struct LabProblem
{
  int line = 0;
  int column = 0;
  QString message;
  bool error = true;
};

// The text box: line numbers, marks, indent, quotes, bracket pairs, the Esc-then-Tab way out
class LabCodeEdit : public QPlainTextEdit
{
  Q_OBJECT

  public:
    static constexpr int IndentWidth = 4;   // spaces per indent step, as in examples/scriptlab

    explicit LabCodeEdit(QWidget* parent = nullptr);

    // the errors and warnings to mark: a wavy underline (danger or warning colour), an icon and
    // the bold number in the line number strip, and the message as the tip (charter P10)
    void setProblems(const QList<LabProblem>& problems);
    QList<LabProblem> problems() const { return m_problems; }
    // the marks only (the text box's extra selections are the marks and nothing else)
    QList<QTextEdit::ExtraSelection> problemSelections() const { return extraSelections(); }
    // line numbers (from 1) with an error, or only a warning
    QList<int> errorLines() const;
    QList<int> warningLines() const;

    // the two brackets shown as a pair now (positions in the document), or -1, -1
    QPair<int, int> bracketPair() const { return m_bracketPair; }
    // the position of the bracket that matches the one at pos, or -1 (no bracket, or none matches);
    // brackets inside strings and comments do not count
    static int matchingBracket(const QString& text, int pos);

    // true after Esc, until the next key: Tab then moves the focus on
    bool escapeArmed() const { return m_escArmed; }

    // the colours for the theme; follows the palette by itself
    void setDark(bool dark);
    bool dark() const { return m_dark; }
    LslHighlighter* highlighter() const { return m_highlighter; }

    // width of the line number strip
    int numberWidth() const;
    void paintNumbers(QPaintEvent* event);

    // --- suggestions (job F2)
    // the engine: the RLV job adds its provider here, a Lua layer its language
    LabSuggest::Engine& suggestEngine() { return m_engine; }
    // opens the list for the cursor as if Ctrl+Space was pressed (false: nothing to suggest)
    bool showSuggestions();
    void hideSuggestions();
    bool suggestionsVisible() const;
    // true once the user moved into the list with an arrow key: only then Enter and Tab take it
    bool inSuggestionList() const { return m_inList; }
    // the highlighted row (its help is shown), and the names in the list
    int suggestionRow() const { return m_row; }
    QStringList suggestionNames() const;
    // true after Esc closed the list, until typing goes on
    bool suggestionsHeld() const { return m_held; }
    // only with Ctrl+Space (Setup); Expert help adds the dense line; hints show the key line
    void setSuggestOnRequestOnly(bool on);
    bool suggestOnRequestOnly() const { return m_onRequestOnly; }
    void setExpertHelp(bool on);
    bool expertHelp() const { return m_expertHelp; }
    void setSuggestHints(bool on);
    // the parts, for the tests
    QFrame* suggestionPopup() const { return m_popup; }
    QListWidget* suggestionList() const { return m_list; }
    QLabel* suggestionHelp() const { return m_help; }
    QLabel* suggestionDetail() const { return m_detail; }
    QLabel* suggestionHint() const { return m_hint; }
    QLabel* suggestionExample() const { return m_example; }
    // the text a row shows: the name, and a mark such as "(RLVa only)" after it
    QString suggestionRowText(int row) const;

    // --- RLV suggestions (job R3): the panel's viewer rule decides the "RLVa only" marks
    void setRlvMode(Rlv::Mode mode);
    Rlv::Mode rlvMode() const;

  signals:
    // the editor's own keys, given to LabEditor
    void saveRequested();
    void findRequested();
    void goToLineRequested();
    // Esc was pressed (armed) or the focus came in for the first time (the message line explains)
    void escapePressed();
    void firstFocus();
    // a suggestion was taken into the text
    void suggestionTaken(const QString& name);

  protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

  private:
    void updateMargin();
    void updateBracketPair();
    void applyFixedFont();
    void fontChanged();
    void indentSelection(bool back);
    QList<QTextEdit::ExtraSelection> makeMarks() const;
    void editKey(QKeyEvent* event);              // F1's keys: indent, quotes, brackets
    bool suggestionKey(QKeyEvent* event);        // true when the open list used the key
    void afterKey(int key, Qt::KeyboardModifiers mods, const QString& typed);
    void refreshSuggestions();
    void fillSuggestions(const QList<LabSuggest::Item>& items);
    void setSuggestionRow(int row);
    void takeSuggestion();
    void takeExample();
    void refreshAfterSymbol();
    void placePopup();
    void stylePopup();

    class Numbers;
    Numbers* m_numbers;
    LslHighlighter* m_highlighter;
    QList<LabProblem> m_problems;
    QPair<int, int> m_bracketPair{-1, -1};
    bool m_escArmed = false;
    bool m_hadFocus = false;
    bool m_dark = true;
    bool m_settingFont = false;

    LabSuggest::Engine m_engine;
    QList<LabSuggest::Item> m_items;
    QFrame* m_popup = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_help = nullptr;
    QLabel* m_detail = nullptr;
    QLabel* m_hint = nullptr;
    QLabel* m_example = nullptr;
    std::shared_ptr<LabSuggest::RlvProvider> m_rlv;
    int m_row = -1;
    bool m_inList = false;
    bool m_held = false;
    bool m_requested = false;       // the open list came from Ctrl+Space
    bool m_onRequestOnly = false;
    bool m_expertHelp = false;
    bool m_suggestHints = true;
};

// The whole editor: tool row, find and go-to-line rows, the changed-outside question, the text box,
// the message line and the starter help
class LabEditor : public QWidget
{
  Q_OBJECT

  public:
    // the answers to "The file changed outside."
    enum OutsideChoice { KeepMine = 0, LoadNew = 1, ShowDifference = 2 };
    // the editor reads at most this much of a file; a larger file is shown cut and is never saved from
    // here, so saving cannot drop its end (old finding R1a-02)
    static constexpr qint64 MaxReadBytes = 4 * 1024 * 1024;
    bool fileTooLarge() const { return m_tooLarge; }

    explicit LabEditor(QWidget* parent = nullptr);

    // --- the file
    // Shows the script at absolutePath (name: as the panel shows it, relative to the folder).
    // Another file replaces the text only when there are no unsaved edits (false otherwise:
    // nothing changed). The same file is checked against the disk (checkDisk).
    bool openFile(const QString& absolutePath, const QString& name);
    // looks at the shown file on disk again: unchanged does nothing; changed with no unsaved
    // edits loads it (one undo step); changed with unsaved edits asks once. True when it changed.
    bool checkDisk();
    // empties the editor (no folder watched); false (and nothing changes) with unsaved edits
    bool closeFile();
    QString filePath() const { return m_path; }
    QString fileName() const { return m_name; }
    // the text as last loaded from or saved to the file
    QString savedText() const { return m_saved; }
    bool isModified() const;

    // writes the text to the file (Ctrl+S); false with the reason in the message line
    bool save();
    // the result of the run after the last save: "Saved and run 15:30. 0 errors." and so on
    void reportRun(int errors, int warnings, const QString& notRun = QString());
    // true from save() until reportRun()
    bool waitingForRun() const { return m_waitingForRun; }

    // --- the changed-outside question
    bool outsideChangePending() const { return m_outsidePending; }
    void answerOutsideChange(OutsideChoice choice);
    // the difference shown by Show the difference: "- " your line, "+ " the new line, "  " the same
    // Lines are compared one by one only while the comparison table stays at or under
    // DifferenceTableLimit cells (about 16 MB); a bigger difference lists all of yours, then all of the new one.
    static QString differenceText(const QString& mine, const QString& theirs);
    static constexpr qsizetype DifferenceTableLimit = 4000000;

    // --- go to line and find
    // moves the cursor to the start of the line (from 1); false and a message when there is no such line
    bool goToLine(int line);
    // finds the next (or previous) match after the cursor, wrapping round; selects it.
    // False and a message when there is none. Case does not matter.
    bool find(const QString& text, bool backwards = false);
    void showFindRow();
    void showGoToRow();

    // --- starter help (charter P4)
    void setExamplesFolder(const QString& folder);
    QString examplesFolder() const { return m_examplesFolder; }
    QStringList exampleFiles() const;
    // the folder a new script from an example goes in (the watched folder)
    void setTargetFolder(const QString& folder) { m_targetFolder = folder; }
    // puts the example's text in the editor as a new, unsaved file in the target folder
    // (its own name, or name_2.lsl and so on when taken); false when it cannot be read
    bool newFromExample(const QString& exampleFile);
    void setHintsOn(bool on);
    bool hintsOn() const { return m_hintsOn; }

    // --- the language choice (job F3): shown only while the Lua switch is on (Setup)
    void setLuaSwitch(bool on);
    bool luaSwitch() const { return m_luaSwitch; }
    // "lsl" or "slua"; the language in use is "lsl" while the Lua switch is off
    void setLanguageChoice(const QString& id);
    QString languageChoice() const { return m_languageChoice; }
    QString languageInUse() const;
    QComboBox* languageBox() const { return m_languageBox; }

    // --- Convert to SLua (shown with the language choice, only while a script is open)
    // Converts the text in the editor and shows the result in a read-only pane; the text in the
    // editor is never changed and the Lua is never run. Returns false when the script has errors.
    bool convertToSlua();
    QPushButton* convertButton() const { return m_convertButton; }
    QWidget* convertPane() const { return m_convertPane; }
    QPlainTextEdit* convertView() const { return m_convertView; }
    QLabel* convertHeading() const { return m_convertHeading; }
    QLabel* convertNotes() const { return m_convertNotes; }
    QPushButton* convertCopyButton() const { return m_convertCopy; }
    QPushButton* convertCloseButton() const { return m_convertClose; }
    QLabel* languageLabel() const { return m_languageLabel; }

    // --- the parts, for the panel and the tests
    LabCodeEdit* codeEdit() const { return m_edit; }
    QPushButton* saveButton() const { return m_save; }
    // "● unsaved changes" next to Save while there are unsaved edits (job U3)
    QLabel* unsavedLabel() const { return m_unsaved; }
    QPushButton* findButton() const { return m_findButton; }
    QPushButton* goToButton() const { return m_goToButton; }
    QLabel* message() const { return m_message; }
    QWidget* findRow() const { return m_findRow; }
    QLineEdit* findField() const { return m_findField; }
    QLabel* findResult() const { return m_findResult; }
    QWidget* goToRow() const { return m_goToRow; }
    QLineEdit* goToField() const { return m_goToField; }
    ScriptLabFrame* outsideBar() const { return m_outsideBar; }
    QLabel* outsideText() const { return m_outsideText; }
    QPushButton* keepButton() const { return m_keep; }
    QPushButton* loadButton() const { return m_load; }
    QPushButton* differenceButton() const { return m_difference; }
    QPlainTextEdit* differenceView() const { return m_differenceView; }
    ScriptLabFrame* starter() const { return m_starter; }
    QLabel* starterHeading() const { return m_starterHeading; }
    QLabel* starterText() const { return m_starterText; }
    QPushButton* exampleButton() const { return m_exampleButton; }
    QMenu* exampleMenu() const { return m_exampleMenu; }
    ScriptLabFrame* rlvCard() const { return m_rlvCard; }
    QLabel* rlvCardTitle() const { return m_rlvTitle; }
    QLabel* rlvCardText() const { return m_rlvText; }
    // "● unsaved changes" while there are unsaved edits, otherwise empty
    QString unsavedMark() const;

    // the clock for "Saved and run 15:30"; the tests give a fixed one (nullptr: the real clock)
    static void setClockForTests(QTime (*clock)());

  signals:
    // the file was written; the panel asks the folder watch to run it
    void saved(const QString& absolutePath);
    // unsaved edits came or went
    void modifiedChanged(bool modified);

  protected:
    void changeEvent(QEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    void setMessage(const QString& text, int tone);   // 0 muted, 1 success, 2 danger
    void applyStyle();
    void updateState();
    void loadText(const QString& text, bool undoable);
    void showOutsideBar(bool on);
    void fillExampleMenu();
    QString readDisk(bool* ok) const;

    LabCodeEdit* m_edit = nullptr;
    QPushButton* m_save = nullptr;
    QLabel* m_unsaved = nullptr;
    QPushButton* m_findButton = nullptr;
    QPushButton* m_goToButton = nullptr;
    QLabel* m_message = nullptr;
    int m_messageTone = 0;
    QWidget* m_findRow = nullptr;
    QLineEdit* m_findField = nullptr;
    QLabel* m_findResult = nullptr;
    QWidget* m_goToRow = nullptr;
    QLineEdit* m_goToField = nullptr;
    ScriptLabFrame* m_outsideBar = nullptr;
    QLabel* m_outsideIcon = nullptr;
    QLabel* m_outsideText = nullptr;
    QPushButton* m_keep = nullptr;
    QPushButton* m_load = nullptr;
    QPushButton* m_difference = nullptr;
    QPlainTextEdit* m_differenceView = nullptr;
    ScriptLabFrame* m_starter = nullptr;
    QLabel* m_starterHeading = nullptr;
    QLabel* m_starterText = nullptr;
    QPushButton* m_exampleButton = nullptr;
    QMenu* m_exampleMenu = nullptr;
    ScriptLabFrame* m_rlvCard = nullptr;
    QLabel* m_rlvIcon = nullptr;
    QLabel* m_rlvTitle = nullptr;
    QLabel* m_rlvText = nullptr;
    QPushButton* m_convertButton = nullptr;
    QWidget* m_convertPane = nullptr;
    QLabel* m_convertHeading = nullptr;
    QLabel* m_convertNotes = nullptr;
    QPlainTextEdit* m_convertView = nullptr;
    QPushButton* m_convertCopy = nullptr;
    QPushButton* m_convertClose = nullptr;
    QLabel* m_languageLabel = nullptr;
    QComboBox* m_languageBox = nullptr;
    bool m_luaSwitch = false;
    QString m_languageChoice = QStringLiteral("lsl");
    void applyLanguage();
    void followSettings();
    void followFileLanguage();

    QString m_path;
    QString m_name;
    QString m_saved;              // the text as last loaded or saved
    QString m_outsideDisk;        // the disk text the question is about
    QString m_acknowledgedDisk;   // a disk text the user chose to keep their changes over
    bool m_outsidePending = false;
    bool m_waitingForRun = false;
    bool m_tooLarge = false;      // the open file is larger than MaxReadBytes (shown cut, never saved)
    bool m_lastModified = false;
    QTime m_savedAt;
    QString m_examplesFolder;
    QString m_targetFolder;
    bool m_hintsOn = true;
};

#endif
