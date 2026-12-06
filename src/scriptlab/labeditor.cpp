/*
 * PinglyMotion Script Lab - the script editor in the Live page (lane 1, job F1)
 *
 * The code box inside it (LabCodeEdit) is in labcodeedit.cpp.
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

  QTime (*g_clock)() = nullptr;
  QTime now() { return g_clock ? g_clock() : QTime::currentTime(); }

  bool paletteIsDark(const QPalette& palette) { return palette.color(QPalette::Window).lightness() < 128; }

  QColor token(Theme::Token t, bool dark) { return Theme::color(t, dark); }

  QPushButton* makeButton(const QString& text, const QString& name, QWidget* parent)
  {
    QPushButton* b = new QPushButton(text, parent);
    b->setObjectName(name);
    b->setMinimumHeight(controlCompact);
    return b;
  }
}

// ---------------------------------------------------------------------------------------------
// LabEditor

LabEditor::LabEditor(QWidget* parent) :
  QWidget(parent)
{
  setObjectName("labEditor");
  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(spacingS);

  // --- starter help: no script yet (charter P4)
  m_starter = new ScriptLabFrame(this);
  m_starter->setObjectName("labEditorStarter");
  QVBoxLayout* starter = new QVBoxLayout(m_starter);
  starter->setContentsMargins(spacingL, spacingL, spacingL, spacingL);
  starter->setSpacing(spacingS);
  m_starterHeading = new QLabel(tr("No script open"), m_starter);
  m_starterHeading->setObjectName("labEditorStarterHeading");
  QFont heading = m_starterHeading->font();
  heading.setWeight(QFont::DemiBold);
  m_starterHeading->setFont(heading);
  starter->addWidget(m_starterHeading);
  m_starterText = new QLabel(tr("Start from an example, or save a .lsl file in the folder."), m_starter);
  m_starterText->setObjectName("labEditorStarterText");
  m_starterText->setWordWrap(true);
  starter->addWidget(m_starterText);
  m_exampleButton = new QPushButton(tr("New from example"), m_starter);
  m_exampleButton->setObjectName("labEditorNewFromExample");
  m_exampleButton->setMinimumHeight(controlDefault);
  m_exampleMenu = new QMenu(m_exampleButton);
  m_exampleMenu->setObjectName("labEditorExampleMenu");
  m_exampleButton->setMenu(m_exampleMenu);
  connect(m_exampleMenu, &QMenu::aboutToShow, this, &LabEditor::fillExampleMenu);
  QHBoxLayout* starterButtons = new QHBoxLayout;
  starterButtons->addWidget(m_exampleButton);
  starterButtons->addStretch(1);
  starter->addLayout(starterButtons);
  layout->addWidget(m_starter);

  // the short card on what an RLV line is (hidden with hints off)
  m_rlvCard = new ScriptLabFrame(this);
  m_rlvCard->setObjectName("labEditorRlvCard");
  QHBoxLayout* card = new QHBoxLayout(m_rlvCard);
  card->setContentsMargins(spacingM, spacingM, spacingM, spacingM);
  card->setSpacing(spacingS);
  m_rlvIcon = new QLabel(m_rlvCard);
  m_rlvIcon->setObjectName("labEditorRlvCardIcon");
  card->addWidget(m_rlvIcon, 0, Qt::AlignTop);
  QVBoxLayout* cardText = new QVBoxLayout;
  cardText->setSpacing(spacingXs);
  m_rlvTitle = new QLabel(tr("What is an RLV line?"), m_rlvCard);
  m_rlvTitle->setObjectName("labEditorRlvCardTitle");
  m_rlvTitle->setFont(heading);
  cardText->addWidget(m_rlvTitle);
  m_rlvText = new QLabel(tr("A script sends an RLV line to the viewer. It starts with @, like @detach=n. "
                            "The viewer then blocks or allows one thing."), m_rlvCard);
  m_rlvText->setObjectName("labEditorRlvCardText");
  m_rlvText->setWordWrap(true);
  m_rlvText->setTextInteractionFlags(Qt::TextSelectableByMouse);
  cardText->addWidget(m_rlvText);
  card->addLayout(cardText, 1);
  layout->addWidget(m_rlvCard);

  // --- the tool row
  QHBoxLayout* tools = new QHBoxLayout;
  tools->setSpacing(spacingS);
  m_save = makeButton(tr("Save"), QStringLiteral("labEditorSave"), this);
  m_findButton = makeButton(tr("Find"), QStringLiteral("labEditorFind"), this);
  m_findButton->setToolTip(tr("Find text in the script (Ctrl+F)"));
  m_goToButton = makeButton(tr("Go to line"), QStringLiteral("labEditorGoTo"), this);
  m_goToButton->setToolTip(tr("Jump to a line by its number (Ctrl+G)"));
  tools->addWidget(m_save);
  // job U3: "unsaved changes" right under the Save button, in words and the warning colour; a line of
  // its own, so the tool row keeps its width when the language choice shows too
  m_unsaved = new QLabel(this);
  m_unsaved->setObjectName("labEditorUnsaved");
  m_unsaved->setTextFormat(Qt::PlainText);
  m_unsaved->setText(tr("● unsaved changes"));
  // its room is kept while it is hidden, so Find and Go to line never move (charter P12)
  QSizePolicy keep = m_unsaved->sizePolicy();
  keep.setRetainSizeWhenHidden(true);
  m_unsaved->setSizePolicy(keep);
  m_unsaved->hide();
  QFont unsavedFont = m_unsaved->font();   // the "caption" type token
  if (unsavedFont.pointSizeF() > 0) unsavedFont.setPointSizeF(unsavedFont.pointSizeF() * 11.0 / 13.0);
  m_unsaved->setFont(unsavedFont);
  tools->addWidget(m_findButton);
  tools->addWidget(m_goToButton);
  tools->addStretch(1);
  // Convert to SLua: at the right end of the message line under the text box (the tool row is full
  // in a narrow panel), so showing it moves nothing (charter P12)
  m_convertButton = makeButton(tr("Convert to SLua"), QStringLiteral("labEditorConvert"), this);
  m_convertButton->setToolTip(tr("Show this script as SLua text. Your script is not changed and nothing is run."));
  {
    // its room is kept while it is hidden, so the line never changes height when it shows (charter P12)
    QSizePolicy keep = m_convertButton->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    m_convertButton->setSizePolicy(keep);
  }
  m_convertButton->hide();
  // the language choice (job F3): at the right end, after the stretch, so showing it moves
  // nothing (charter P12); only while the Lua switch in Setup is on
  m_languageLabel = new QLabel(tr("Language"), this);
  m_languageLabel->setObjectName("labEditorLanguageLabel");
  m_languageBox = new QComboBox(this);
  m_languageBox->setObjectName("labEditorLanguage");
  m_languageBox->setMinimumHeight(controlCompact);
  m_languageBox->addItem(QStringLiteral("LSL"), QStringLiteral("lsl"));   // tr-ok: the language's name
  m_languageBox->addItem(tr("SLua (Lua, trial)"), QStringLiteral("slua"));
  m_languageBox->setToolTip(tr("The script language. Lua is a trial. Save SLua as .luau or .slua to check and run it."));
  m_languageLabel->setBuddy(m_languageBox);
  tools->addWidget(m_languageLabel);
  tools->addWidget(m_languageBox);
  m_languageLabel->hide();
  m_languageBox->hide();
  connect(m_convertButton, &QPushButton::clicked, this, [this]() { convertToSlua(); });
  connect(m_languageBox, QOverload<int>::of(&QComboBox::activated), this, [this](int index)
  {
    const QString id = m_languageBox->itemData(index).toString();
    UserSettings::setScriptLanguage(id);   // remembered; followSettings() applies it
    setLanguageChoice(id);
    // WP-20 part 2: the file's name decides how Save checks and runs it, so say which one it is
    if (languageInUse() == QLatin1String("slua"))
      setMessage(lsl::Slua::isSluaFileName(m_name.isEmpty() ? m_path : m_name)
                   ? tr("Lua is a trial. This file is checked and run as SLua when you save it.")
                   : tr("Lua is a trial. Only .luau and .slua files are checked and run as SLua. This file stays LSL."), 0);
  });
  layout->addLayout(tools);
  layout->addWidget(m_unsaved);

  // --- the find row (Ctrl+F): Enter or F3 next, Shift+Enter previous, Esc closes
  m_findRow = new QWidget(this);
  m_findRow->setObjectName("labEditorFindRow");
  QHBoxLayout* findRow = new QHBoxLayout(m_findRow);
  findRow->setContentsMargins(0, 0, 0, 0);
  findRow->setSpacing(spacingS);
  QLabel* findLabel = new QLabel(tr("Find"), m_findRow);
  m_findField = new QLineEdit(m_findRow);
  m_findField->setObjectName("labEditorFindField");
  m_findField->setMinimumHeight(controlCompact);
  m_findField->setToolTip(tr("Enter finds the next match, Shift+Enter the one before. Esc closes."));
  findLabel->setBuddy(m_findField);
  QPushButton* next = makeButton(tr("Next"), QStringLiteral("labEditorFindNext"), m_findRow);
  next->setToolTip(tr("Next match (Enter or F3)"));
  QPushButton* previous = makeButton(tr("Previous"), QStringLiteral("labEditorFindPrevious"), m_findRow);
  previous->setToolTip(tr("Match before (Shift+Enter)"));
  QPushButton* closeFind = makeButton(tr("Close"), QStringLiteral("labEditorFindClose"), m_findRow);
  closeFind->setToolTip(tr("Close the find row (Esc)"));
  m_findResult = new QLabel(m_findRow);
  m_findResult->setObjectName("labEditorFindResult");
  findRow->addWidget(findLabel);
  findRow->addWidget(m_findField, 1);
  findRow->addWidget(next);
  findRow->addWidget(previous);
  findRow->addWidget(closeFind);
  layout->addWidget(m_findRow);
  layout->addWidget(m_findResult);
  m_findRow->hide();
  m_findResult->hide();
  connect(next, &QPushButton::clicked, this, [this]() { find(m_findField->text(), false); });
  connect(previous, &QPushButton::clicked, this, [this]() { find(m_findField->text(), true); });
  connect(closeFind, &QPushButton::clicked, this, [this]() { m_findRow->hide(); m_findResult->hide(); m_edit->setFocus(); });
  m_findField->installEventFilter(this);

  // --- the go-to-line row (Ctrl+G): Enter jumps, Esc closes
  m_goToRow = new QWidget(this);
  m_goToRow->setObjectName("labEditorGoToRow");
  QHBoxLayout* goToRow = new QHBoxLayout(m_goToRow);
  goToRow->setContentsMargins(0, 0, 0, 0);
  goToRow->setSpacing(spacingS);
  QLabel* goToLabel = new QLabel(tr("Go to line"), m_goToRow);
  m_goToField = new QLineEdit(m_goToRow);
  m_goToField->setObjectName("labEditorGoToField");
  m_goToField->setMinimumHeight(controlCompact);
  m_goToField->setValidator(new QIntValidator(1, 999999, m_goToField));
  m_goToField->setToolTip(tr("Type a line number and press Enter. Esc closes."));
  goToLabel->setBuddy(m_goToField);
  QPushButton* go = makeButton(tr("Go"), QStringLiteral("labEditorGoToGo"), m_goToRow);
  go->setToolTip(tr("Jump to the line number you typed (Enter)"));
  QPushButton* closeGoTo = makeButton(tr("Close"), QStringLiteral("labEditorGoToClose"), m_goToRow);
  closeGoTo->setToolTip(tr("Close the go to line row (Esc)"));
  goToRow->addWidget(goToLabel);
  goToRow->addWidget(m_goToField, 1);
  goToRow->addWidget(go);
  goToRow->addWidget(closeGoTo);
  layout->addWidget(m_goToRow);
  m_goToRow->hide();
  connect(go, &QPushButton::clicked, this, [this]() { if (goToLine(m_goToField->text().toInt())) m_goToRow->hide(); });
  connect(closeGoTo, &QPushButton::clicked, this, [this]() { m_goToRow->hide(); m_edit->setFocus(); });
  m_goToField->installEventFilter(this);

  // --- the changed-outside question: asked once, nothing happens until it is answered
  m_outsideBar = new ScriptLabFrame(this);
  m_outsideBar->setObjectName("labEditorOutsideBar");
  QVBoxLayout* outside = new QVBoxLayout(m_outsideBar);
  outside->setContentsMargins(spacingS, spacingS, spacingS, spacingS);
  outside->setSpacing(spacingS);
  QHBoxLayout* outsideTop = new QHBoxLayout;
  outsideTop->setSpacing(spacingS);
  m_outsideIcon = new QLabel(m_outsideBar);
  m_outsideIcon->setObjectName("labEditorOutsideIcon");
  outsideTop->addWidget(m_outsideIcon, 0, Qt::AlignTop);
  m_outsideText = new QLabel(tr("The file changed outside."), m_outsideBar);
  m_outsideText->setObjectName("labEditorOutsideText");
  m_outsideText->setWordWrap(true);
  outsideTop->addWidget(m_outsideText, 1);
  outside->addLayout(outsideTop);
  QHBoxLayout* outsideButtons = new QHBoxLayout;
  outsideButtons->setSpacing(spacingS);
  m_keep = makeButton(tr("Keep my changes"), QStringLiteral("labEditorKeepMine"), m_outsideBar);
  m_keep->setToolTip(tr("Keep your text. Saving then writes it over the file."));
  m_load = makeButton(tr("Load the new one"), QStringLiteral("labEditorLoadNew"), m_outsideBar);
  m_load->setToolTip(tr("Show the file as it is now. Ctrl+Z brings your changes back."));
  m_difference = makeButton(tr("Show the difference"), QStringLiteral("labEditorShowDifference"), m_outsideBar);
  m_difference->setToolTip(tr("Lines with - are yours, lines with + are in the file."));
  outsideButtons->addWidget(m_keep);
  outsideButtons->addWidget(m_load);
  outsideButtons->addWidget(m_difference);
  outsideButtons->addStretch(1);
  outside->addLayout(outsideButtons);
  layout->addWidget(m_outsideBar);
  m_outsideBar->hide();
  connect(m_keep, &QPushButton::clicked, this, [this]() { answerOutsideChange(KeepMine); });
  connect(m_load, &QPushButton::clicked, this, [this]() { answerOutsideChange(LoadNew); });
  connect(m_difference, &QPushButton::clicked, this, [this]() { answerOutsideChange(ShowDifference); });

  m_differenceView = new QPlainTextEdit(this);
  m_differenceView->setObjectName("labEditorDifference");
  m_differenceView->setReadOnly(true);
  m_differenceView->setLineWrapMode(QPlainTextEdit::NoWrap);
  m_differenceView->setToolTip(tr("Lines with - are yours, lines with + are in the file."));
  layout->addWidget(m_differenceView);
  m_differenceView->hide();

  // --- the SLua result (read-only, over the text box)
  m_convertPane = new QWidget(this);
  m_convertPane->setObjectName("labEditorConvertPane");
  QVBoxLayout* convertLayout = new QVBoxLayout(m_convertPane);
  convertLayout->setContentsMargins(0, 0, 0, 0);
  convertLayout->setSpacing(spacingS);
  m_convertHeading = new QLabel(m_convertPane);
  m_convertHeading->setObjectName("labEditorConvertHeading");
  m_convertHeading->setTextFormat(Qt::PlainText);
  m_convertHeading->setWordWrap(true);
  m_convertNotes = new QLabel(m_convertPane);
  m_convertNotes->setObjectName("labEditorConvertNotes");
  m_convertNotes->setTextFormat(Qt::PlainText);
  m_convertNotes->setWordWrap(true);
  m_convertNotes->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_convertView = new QPlainTextEdit(m_convertPane);
  m_convertView->setObjectName("labEditorConvertView");
  m_convertView->setReadOnly(true);
  m_convertView->setLineWrapMode(QPlainTextEdit::NoWrap);
  m_convertView->setToolTip(tr("The converted SLua text. It is only shown: your script is not changed."));
  m_convertView->setMinimumHeight(6 * m_convertView->fontMetrics().height() + 2 * spacingS);
  QHBoxLayout* convertButtons = new QHBoxLayout;
  convertButtons->setSpacing(spacingS);
  m_convertCopy = makeButton(tr("Copy SLua"), QStringLiteral("labEditorConvertCopy"), m_convertPane);
  m_convertCopy->setToolTip(tr("Copy the converted SLua script text"));
  m_convertClose = makeButton(tr("Close"), QStringLiteral("labEditorConvertClose"), m_convertPane);
  m_convertClose->setToolTip(tr("Close the SLua script text"));
  convertButtons->addWidget(m_convertCopy);
  convertButtons->addWidget(m_convertClose);
  convertButtons->addStretch(1);
  convertLayout->addWidget(m_convertHeading);
  convertLayout->addWidget(m_convertNotes);
  convertLayout->addWidget(m_convertView, 1);
  convertLayout->addLayout(convertButtons);
  layout->addWidget(m_convertPane);
  m_convertPane->hide();
  connect(m_convertCopy, &QPushButton::clicked, this, [this]()
  {
    QGuiApplication::clipboard()->setText(m_convertView->toPlainText());
    setMessage(tr("The SLua text is copied."), 0);
  });
  connect(m_convertClose, &QPushButton::clicked, this, [this]() { m_convertPane->hide(); m_edit->setFocus(); });

  // --- the text box
  m_edit = new LabCodeEdit(this);
  m_edit->setToolTip(tr("Type to change the script. Ctrl+S saves and runs it."));
  m_edit->setMinimumHeight(10 * m_edit->fontMetrics().height() + 2 * spacingS);
  {
    // the difference in the same fixed-width face (only the face: the size follows the text size)
    QFont face;
    face.setFamilies(QStringList{QFontDatabase::systemFont(QFontDatabase::FixedFont).family()});
    face.setStyleHint(QFont::Monospace);
    face.setFixedPitch(true);
    m_differenceView->setFont(face);
    m_convertView->setFont(face);
  }
  layout->addWidget(m_edit, 1);

  // --- the message line (what happened last, in words)
  m_message = new QLabel(this);
  m_message->setObjectName("labEditorMessage");
  m_message->setWordWrap(true);
  m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
  QHBoxLayout* messageRow = new QHBoxLayout;
  messageRow->setSpacing(spacingS);
  messageRow->addWidget(m_message, 1);
  messageRow->addWidget(m_convertButton, 0, Qt::AlignTop);
  layout->addLayout(messageRow);

  connect(m_save, &QPushButton::clicked, this, [this]() { save(); });
  connect(m_findButton, &QPushButton::clicked, this, &LabEditor::showFindRow);
  connect(m_goToButton, &QPushButton::clicked, this, &LabEditor::showGoToRow);
  connect(m_edit, &LabCodeEdit::saveRequested, this, [this]() { save(); });
  connect(m_edit, &LabCodeEdit::findRequested, this, &LabEditor::showFindRow);
  connect(m_edit, &LabCodeEdit::goToLineRequested, this, &LabEditor::showGoToRow);
  connect(m_edit, &LabCodeEdit::firstFocus, this, [this]()
  {
    if (m_message->text().isEmpty()) setMessage(tr("Tab adds an indent. To move on, press Esc, then Tab."), 0);
  });
  connect(m_edit, &LabCodeEdit::escapePressed, this, [this]()
  {
    m_findRow->hide();
    m_findResult->hide();
    m_goToRow->hide();
    setMessage(tr("Press Tab to move on, or keep typing."), 0);
  });
  connect(m_edit->document(), &QTextDocument::modificationChanged, this, [this](bool) { updateState(); });

  setTabOrder(m_exampleButton, m_save);
  setTabOrder(m_save, m_findButton);
  setTabOrder(m_findButton, m_goToButton);
  setTabOrder(m_goToButton, m_languageBox);
  setTabOrder(m_languageBox, m_findField);
  setTabOrder(m_findField, m_goToField);
  setTabOrder(m_goToField, m_keep);
  setTabOrder(m_keep, m_load);
  setTabOrder(m_load, m_difference);
  setTabOrder(m_difference, m_differenceView);
  setTabOrder(m_differenceView, m_convertView);
  setTabOrder(m_convertView, m_convertCopy);
  setTabOrder(m_convertCopy, m_convertClose);
  setTabOrder(m_convertClose, m_edit);
  setTabOrder(m_edit, m_convertButton);

  // suggestions and the language follow Setup and Beginner or Expert (jobs F2 and F3)
  UserSettings::watchExpertMode(this, [this](bool) { followSettings(); });
  UserSettings::watchScriptEditor(this, [this]() { followSettings(); });
  followSettings();

  applyStyle();
  updateState();
}

void LabEditor::followSettings()
{
  m_edit->setExpertHelp(UserSettings::expertMode());
  m_edit->setSuggestOnRequestOnly(UserSettings::suggestOnRequestOnly());
  m_languageChoice = UserSettings::scriptLanguage();
  setLuaSwitch(UserSettings::luaSwitch());
}

void LabEditor::setLuaSwitch(bool on)
{
  const bool turnedOn = on && !m_luaSwitch;
  m_luaSwitch = on;
  if (turnedOn) followFileLanguage();   // only when it comes on: a choice made in the box afterwards stays
  applyLanguage();
}

void LabEditor::followFileLanguage()
{
  // WP-20 part 2: with the switch on, an open .luau or .slua file is SLua and any other file LSL, as Save checks and runs it
  if (!m_luaSwitch || m_path.isEmpty()) return;
  const QString id = lsl::Slua::isSluaFileName(m_name.isEmpty() ? m_path : m_name) ? QStringLiteral("slua") : QStringLiteral("lsl");
  if (id == m_languageChoice) return;
  m_languageChoice = id;
  UserSettings::setScriptLanguage(id);   // remembered as if chosen; followSettings() then finds it unchanged
}

void LabEditor::setLanguageChoice(const QString& id)
{
  m_languageChoice = id == QLatin1String("slua") ? QStringLiteral("slua") : QStringLiteral("lsl");
  applyLanguage();
}

QString LabEditor::languageInUse() const
{
  return m_luaSwitch ? m_languageChoice : QStringLiteral("lsl");
}

void LabEditor::applyLanguage()
{
  // with the switch off nothing says Lua and the language is LSL (charter P5); the choice is kept
  const bool show = m_luaSwitch && !m_path.isEmpty();
  m_languageLabel->setVisible(show);
  m_convertButton->setVisible(show);
  if (!show) m_convertPane->hide();
  m_languageBox->setVisible(show);
  m_languageBox->setCurrentIndex(m_languageChoice == QLatin1String("slua") ? 1 : 0);
  const QString use = languageInUse();
  if (m_edit->suggestEngine().language().id() != use)
  {
    m_edit->hideSuggestions();
    if (use == QLatin1String("slua")) m_edit->suggestEngine().setLanguage(std::make_shared<LabSuggest::SluaLanguage>());
    else m_edit->suggestEngine().setLanguage(std::make_shared<LabSuggest::LslLanguage>());
  }
}

bool LabEditor::convertToSlua()
{
  if (m_path.isEmpty()) return false;
  const lsl::Lsl2Slua::Result result = lsl::Lsl2Slua::convert(m_edit->toPlainText());
  QStringList notes;
  if (!result.ok())
  {
    m_convertHeading->setText(tr("This script cannot be converted yet: it has errors."));
    for (const lsl::SluaWarning& e : result.errors) notes << tr("Line %1: %2").arg(e.line).arg(e.message);
    m_convertView->clear();
  }
  else
  {
    m_convertHeading->setText(result.warnings.empty()
      ? tr("Converted to SLua. Nothing needs a closer look.")
      : tr("Converted to SLua. %n note(s) need a closer look.", nullptr, int(result.warnings.size())));
    for (const lsl::SluaWarning& w : result.warnings)
      notes << tr("Line %1: %2 What to do: %3").arg(w.line).arg(w.message, w.fix);
    m_convertView->setPlainText(result.text);
  }
  notes << tr("The SLua text is only shown. Your script is not changed, and nothing is run. It is not tested in Second Life.");
  m_convertNotes->setText(notes.join(QLatin1Char('\n')));
  m_convertCopy->setEnabled(result.ok());
  m_convertView->setVisible(result.ok());
  m_convertPane->show();
  m_convertHeading->setFocus();
  return result.ok();
}

void LabEditor::setClockForTests(QTime (*clock)())
{
  g_clock = clock;
}

bool LabEditor::eventFilter(QObject* watched, QEvent* event)
{
  if (event->type() == QEvent::KeyPress)
  {
    QKeyEvent* key = static_cast<QKeyEvent*>(event);
    const int k = key->key();
    if (watched == m_findField)
    {
      if (k == Qt::Key_Escape) { m_findRow->hide(); m_findResult->hide(); m_edit->setFocus(); return true; }
      if (k == Qt::Key_Return || k == Qt::Key_Enter || k == Qt::Key_F3)
      {
        find(m_findField->text(), (key->modifiers() & Qt::ShiftModifier) != 0);
        return true;
      }
    }
    if (watched == m_goToField)
    {
      if (k == Qt::Key_Escape) { m_goToRow->hide(); m_edit->setFocus(); return true; }
      if (k == Qt::Key_Return || k == Qt::Key_Enter)
      {
        if (goToLine(m_goToField->text().toInt())) m_goToRow->hide();
        return true;
      }
    }
  }
  if (event->type() == QEvent::ShortcutOverride && (watched == m_findField || watched == m_goToField))
  {
    QKeyEvent* key = static_cast<QKeyEvent*>(event);
    if (key->key() == Qt::Key_Escape || key->key() == Qt::Key_F3) { event->accept(); return true; }
  }
  return QWidget::eventFilter(watched, event);
}

bool LabEditor::isModified() const
{
  return m_edit->document()->isModified();
}

QString LabEditor::unsavedMark() const
{
  return isModified() ? tr("● unsaved changes") : QString();
}

QString LabEditor::readDisk(bool* ok) const
{
  *ok = false;
  if (m_path.isEmpty()) return QString();
  QFile file(m_path);
  if (!file.open(QIODevice::ReadOnly)) return QString();
  const QByteArray bytes = file.read(MaxReadBytes);
  *ok = true;
  QString text = QString::fromUtf8(bytes);
  text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  return text;
}

void LabEditor::loadText(const QString& text, bool undoable)
{
  if (!undoable)
  {
    m_edit->setPlainText(text);
    m_edit->document()->setModified(false);
    return;
  }
  // one undo step that keeps the history, and the cursor on the same line and column where it can
  const int line = m_edit->textCursor().blockNumber();
  const int column = m_edit->textCursor().positionInBlock();
  const int scroll = m_edit->verticalScrollBar()->value();
  QTextCursor all(m_edit->document());
  all.beginEditBlock();
  all.select(QTextCursor::Document);
  all.insertText(text);
  all.endEditBlock();
  m_edit->document()->setModified(false);
  const QTextBlock block = m_edit->document()->findBlockByNumber(qMin(line, m_edit->document()->blockCount() - 1));
  QTextCursor cursor(block);
  cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, qMin(column, block.length() - 1));
  m_edit->setTextCursor(cursor);
  m_edit->verticalScrollBar()->setValue(scroll);
}

bool LabEditor::openFile(const QString& absolutePath, const QString& name)
{
  if (absolutePath == m_path)
  {
    m_name = name;
    checkDisk();
    updateState();
    return true;
  }
  if (isModified()) return false;   // never replace unsaved edits
  m_path = absolutePath;
  m_name = name;
  followFileLanguage();   // WP-20 part 2
  bool ok = false;
  const QString text = readDisk(&ok);
  m_saved = ok ? text : QString();
  m_outsidePending = false;
  m_acknowledgedDisk.clear();
  m_waitingForRun = false;
  showOutsideBar(false);
  m_convertPane->hide();
  loadText(m_saved, false);   // another file: a fresh undo history
  m_edit->setProblems({});
  m_tooLarge = QFileInfo(m_path).size() > MaxReadBytes;
  setMessage(m_tooLarge ? tr("This file is larger than 4 MB. Only its start is shown, and it cannot be saved here.") : QString(),
             m_tooLarge ? 2 : 0);
  updateState();
  return true;
}

bool LabEditor::closeFile()
{
  if (isModified()) return false;
  m_tooLarge = false;
  m_path.clear();
  m_name.clear();
  m_saved.clear();
  m_outsidePending = false;
  m_acknowledgedDisk.clear();
  m_waitingForRun = false;
  showOutsideBar(false);
  m_convertPane->hide();
  loadText(QString(), false);
  m_edit->setProblems({});
  setMessage(QString(), 0);
  updateState();
  return true;
}

bool LabEditor::checkDisk()
{
  bool ok = false;
  const QString disk = readDisk(&ok);
  if (!ok || disk == m_saved) return false;
  if (!isModified())
  {
    // nothing typed: show the new text, as one undo step
    m_saved = disk;
    loadText(disk, true);
    setMessage(tr("Loaded the changed file. Ctrl+Z brings the old text back."), 0);
    updateState();
    return true;
  }
  if (disk == m_acknowledgedDisk) return false;              // already answered: keep my changes
  if (m_outsidePending && disk == m_outsideDisk) return false;   // already asked about this text
  m_outsideDisk = disk;
  m_outsidePending = true;
  showOutsideBar(true);
  updateState();
  return true;
}

void LabEditor::showOutsideBar(bool on)
{
  m_outsideBar->setVisible(on);
  if (!on) m_differenceView->hide();
}

void LabEditor::answerOutsideChange(OutsideChoice choice)
{
  if (!m_outsidePending) return;
  switch (choice)
  {
    case KeepMine:
      m_acknowledgedDisk = m_outsideDisk;
      m_outsidePending = false;
      showOutsideBar(false);
      setMessage(tr("Your changes are kept. Save to write them to the file."), 0);
      break;
    case LoadNew:
      m_saved = m_outsideDisk;
      m_outsidePending = false;
      m_acknowledgedDisk.clear();
      showOutsideBar(false);
      loadText(m_outsideDisk, true);
      setMessage(tr("Loaded the new file. Ctrl+Z brings your changes back."), 0);
      break;
    case ShowDifference:
      m_differenceView->setPlainText(differenceText(m_edit->toPlainText(), m_outsideDisk));
      m_differenceView->show();
      break;
  }
  updateState();
}

QString LabEditor::differenceText(const QString& mine, const QString& theirs)
{
  const QStringList a = mine.split(QLatin1Char('\n'));
  const QStringList b = theirs.split(QLatin1Char('\n'));
  // the same lines at the start and the end are not compared again
  int head = 0;
  while (head < a.size() && head < b.size() && a.at(head) == b.at(head)) ++head;
  int tail = 0;
  while (tail < a.size() - head && tail < b.size() - head && a.at(a.size() - 1 - tail) == b.at(b.size() - 1 - tail)) ++tail;
  const int n = int(a.size()) - head - tail;
  const int m = int(b.size()) - head - tail;
  QStringList out;
  for (int i = 0; i < head; ++i) out << QStringLiteral("  ") + a.at(i);
  // the table has (n + 1) * (m + 1) cells: counted in qsizetype (no int overflow) and bounded,
  // so a very long file never allocates a huge table; nothing to compare when one side is empty
  const qsizetype cells = (qsizetype(n) + 1) * (qsizetype(m) + 1);
  if (n == 0 || m == 0 || cells > DifferenceTableLimit)
  {
    // one side empty, or too big to compare line by line: all of yours, then all of the new one
    for (int i = 0; i < n; ++i) out << QStringLiteral("- ") + a.at(head + i);
    for (int j = 0; j < m; ++j) out << QStringLiteral("+ ") + b.at(head + j);
  }
  else
  {
    // longest common lines (dynamic programming), then walk it
    const qsizetype width = qsizetype(m) + 1;
    QVector<int> table(cells, 0);
    const auto at = [&](int i, int j) -> int& { return table[qsizetype(i) * width + j]; };
    for (int i = n - 1; i >= 0; --i)
      for (int j = m - 1; j >= 0; --j)
        at(i, j) = a.at(head + i) == b.at(head + j) ? at(i + 1, j + 1) + 1 : qMax(at(i + 1, j), at(i, j + 1));
    int i = 0;
    int j = 0;
    while (i < n || j < m)
    {
      if (i < n && j < m && a.at(head + i) == b.at(head + j)) { out << QStringLiteral("  ") + a.at(head + i); ++i; ++j; }
      else if (j < m && (i == n || at(i, j + 1) >= at(i + 1, j))) { out << QStringLiteral("+ ") + b.at(head + j); ++j; }
      else { out << QStringLiteral("- ") + a.at(head + i); ++i; }
    }
  }
  for (int k = int(a.size()) - tail; k < a.size(); ++k) out << QStringLiteral("  ") + a.at(k);
  return out.join(QLatin1Char('\n'));
}

namespace
{
  // Writes the whole file through a temporary file that replaces it (QSaveFile); "" when it worked,
  // otherwise the reason. On Windows another program (a virus scanner, the search indexer, a cloud
  // sync tool) often holds a file open for a moment right after it was written, and then replacing
  // it fails with "Access is denied"; so a failed attempt is tried again a few times, a little
  // later each time (about a third of a second in all), before the save counts as failed (job T2).
  QString saveWhole(const QString& path, const QByteArray& bytes)
  {
    const int attempts = 5;
    QString error;
    for (int attempt = 1; attempt <= attempts; ++attempt)
    {
      QSaveFile file(path);
      file.setDirectWriteFallback(true);
      if (file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit()) return QString();
      error = file.errorString();
      if (error.isEmpty()) error = QCoreApplication::translate("LabEditor", "the file could not be written");
      if (attempt < attempts)
      {
        qCWarning(lcFile).noquote() << "Script Lab: saving a script failed (attempt" << attempt << "of" << attempts << "):" << error << "Trying again.";
        QThread::msleep(20u << (attempt - 1));   // 20, 40, 80, 160 ms
      }
    }
    return error;
  }
}

bool LabEditor::save()
{
  if (m_path.isEmpty())
  {
    setMessage(tr("Nothing to save. Open a script first."), 2);
    return false;
  }
  if (m_tooLarge || QFileInfo(m_path).size() > MaxReadBytes)
  {
    setMessage(tr("Not saved: the file is larger than 4 MB, and saving would cut off its end."), 2);
    return false;
  }
  const bool crlf = [&]() { QFile f(m_path); return f.open(QIODevice::ReadOnly) && f.read(65536).contains("\r\n"); }();
  const QString text = m_edit->toPlainText();
  QString out = text;
  if (crlf) out.replace(QLatin1Char('\n'), QStringLiteral("\r\n"));   // keep the file's own line ends
  const QString error = saveWhole(m_path, out.toUtf8());
  if (!error.isEmpty())
  {
    setMessage(tr("Not saved: %1. Check the folder and try again.").arg(error), 2);
    return false;
  }
  m_saved = text;
  m_edit->document()->setModified(false);   // the undo history stays
  m_outsidePending = false;
  m_acknowledgedDisk.clear();
  showOutsideBar(false);
  m_savedAt = now();
  m_waitingForRun = true;
  setMessage(tr("Saved %1. Running it now.").arg(m_savedAt.toString(QStringLiteral("HH:mm"))), 0);
  updateState();
  emit saved(m_path);
  return true;
}

void LabEditor::reportRun(int errors, int warnings, const QString& notRun)
{
  m_waitingForRun = false;
  const QString time = m_savedAt.isValid() ? m_savedAt.toString(QStringLiteral("HH:mm")) : now().toString(QStringLiteral("HH:mm"));
  if (!notRun.isEmpty())
  {
    setMessage(tr("Saved %1. Not run: %2").arg(time, notRun), 2);
    return;
  }
  QString count = errors == 1 ? tr("1 error") : tr("%1 errors").arg(errors);
  if (warnings == 1) count += tr(", 1 warning");
  else if (warnings > 1) count += tr(", %1 warnings").arg(warnings);
  setMessage(tr("Saved and run %1. %2.").arg(time, count), errors > 0 ? 2 : 1);
}

bool LabEditor::goToLine(int line)
{
  const int lines = m_edit->document()->blockCount();
  if (line < 1 || line > lines)
  {
    setMessage(lines == 1 ? tr("There is no line %1. The script has 1 line.").arg(line)
                          : tr("There is no line %1. The script has %2 lines.").arg(line).arg(lines), 2);
    return false;
  }
  QTextCursor cursor(m_edit->document()->findBlockByNumber(line - 1));
  m_edit->setTextCursor(cursor);
  m_edit->centerCursor();
  m_edit->setFocus(Qt::OtherFocusReason);
  return true;
}

bool LabEditor::find(const QString& text, bool backwards)
{
  if (text.isEmpty()) return false;
  QTextDocument* doc = m_edit->document();
  QTextDocument::FindFlags flags;
  if (backwards) flags |= QTextDocument::FindBackward;
  QTextCursor found = doc->find(text, m_edit->textCursor(), flags);
  if (found.isNull())
  {
    // round from the other end
    QTextCursor start(doc);
    if (backwards) start.movePosition(QTextCursor::End);
    found = doc->find(text, start, flags);
  }
  // how many matches, and which one this is
  int total = 0;
  int index = 0;
  for (QTextCursor c = doc->find(text, 0); !c.isNull(); c = doc->find(text, c))
  {
    ++total;
    if (!found.isNull() && c.selectionStart() == found.selectionStart()) index = total;
  }
  m_findResult->show();
  if (found.isNull())
  {
    m_findResult->setText(tr("Not found: %1").arg(text));
    QPalette p = m_findResult->palette();
    p.setColor(QPalette::WindowText, token(Theme::Token::Danger, paletteIsDark(palette())));
    m_findResult->setPalette(p);
    return false;
  }
  m_edit->setTextCursor(found);
  m_edit->centerCursor();
  m_findResult->setText(tr("Match %1 of %2").arg(index).arg(total));
  QPalette p = m_findResult->palette();
  p.setColor(QPalette::WindowText, token(Theme::Token::TextMuted, paletteIsDark(palette())));
  m_findResult->setPalette(p);
  return true;
}

void LabEditor::showFindRow()
{
  if (m_path.isEmpty()) return;
  m_goToRow->hide();
  m_findRow->show();
  const QString selected = m_edit->textCursor().selectedText();
  if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator)) m_findField->setText(selected);
  m_findField->selectAll();
  m_findField->setFocus(Qt::ShortcutFocusReason);
}

void LabEditor::showGoToRow()
{
  if (m_path.isEmpty()) return;
  m_findRow->hide();
  m_findResult->hide();
  m_goToRow->show();
  m_goToField->setText(QString::number(m_edit->textCursor().blockNumber() + 1));
  m_goToField->selectAll();
  m_goToField->setFocus(Qt::ShortcutFocusReason);
}

void LabEditor::setExamplesFolder(const QString& folder)
{
  m_examplesFolder = folder;
  updateState();
}

QStringList LabEditor::exampleFiles() const
{
  if (m_examplesFolder.isEmpty()) return {};
  return QDir(m_examplesFolder).entryList(QStringList{QStringLiteral("*.lsl")}, QDir::Files, QDir::Name);
}

void LabEditor::fillExampleMenu()
{
  m_exampleMenu->clear();
  for (const QString& file : exampleFiles())
  {
    QAction* action = m_exampleMenu->addAction(file);
    connect(action, &QAction::triggered, this, [this, file]() { newFromExample(file); });
  }
}

bool LabEditor::newFromExample(const QString& exampleFile)
{
  if (isModified())
  {
    setMessage(tr("Save or undo your changes first."), 2);
    return false;
  }
  if (m_targetFolder.isEmpty())
  {
    setMessage(tr("Watch a folder first. The new script is saved there."), 2);
    return false;
  }
  QFile in(QDir(m_examplesFolder).filePath(exampleFile));
  if (!in.open(QIODevice::ReadOnly))
  {
    setMessage(tr("The example %1 cannot be read.").arg(exampleFile), 2);
    return false;
  }
  QString text = QString::fromUtf8(in.read(MaxReadBytes));
  text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  // its own name in the folder, or name_2.lsl and so on when that is taken
  const QDir target(m_targetFolder);
  const QString base = QFileInfo(exampleFile).completeBaseName();
  QString name = exampleFile;
  for (int i = 2; target.exists(name); ++i) name = QStringLiteral("%1_%2.lsl").arg(base).arg(i);
  m_path = target.filePath(name);
  m_name = name;
  m_saved.clear();
  m_outsidePending = false;
  m_acknowledgedDisk.clear();
  m_waitingForRun = false;
  showOutsideBar(false);
  loadText(text, false);
  m_edit->setProblems({});
  m_edit->document()->setModified(true);   // not on disk yet
  setMessage(tr("New script %1 from an example. Press Ctrl+S to save and run it.").arg(name), 0);
  updateState();
  m_edit->setFocus(Qt::OtherFocusReason);
  return true;
}

void LabEditor::setHintsOn(bool on)
{
  m_hintsOn = on;
  m_edit->setSuggestHints(on);
  updateState();
}

void LabEditor::setMessage(const QString& text, int tone)
{
  m_message->setText(text);
  m_message->setVisible(!text.isEmpty());
  m_messageTone = tone;
  const bool dark = paletteIsDark(palette());
  QPalette p = m_message->palette();
  p.setColor(QPalette::WindowText, token(tone == 1 ? Theme::Token::Success : tone == 2 ? Theme::Token::Danger : Theme::Token::TextMuted, dark));
  m_message->setPalette(p);
}

void LabEditor::updateState()
{
  const bool open = !m_path.isEmpty();
  m_starter->setVisible(!open);
  m_rlvCard->setVisible(!open && m_hintsOn);
  const bool haveExamples = !exampleFiles().isEmpty();
  m_exampleButton->setEnabled(haveExamples);
  m_exampleButton->setToolTip(haveExamples ? tr("Open an example script as a new file in this folder")
                                           : tr("The example scripts are not next to the program."));
  for (QWidget* w : QList<QWidget*>{m_save, m_findButton, m_goToButton, m_edit}) w->setVisible(open);
  applyLanguage();
  if (!open)
  {
    m_findRow->hide();
    m_findResult->hide();
    m_goToRow->hide();
  }
  const bool modified = isModified();
  const bool canSave = open && (modified || !QFileInfo::exists(m_path));
  m_save->setEnabled(canSave);
  m_save->setToolTip(canSave ? tr("Save the script and run it (Ctrl+S)") : tr("Nothing to save. Change the script first."));
  // its line is kept while a file is open (nothing moves when it shows), and gone with no file
  QSizePolicy keep = m_unsaved->sizePolicy();
  if (keep.retainSizeWhenHidden() != open)
  {
    keep.setRetainSizeWhenHidden(open);
    m_unsaved->setSizePolicy(keep);
  }
  m_unsaved->setVisible(open && modified);
  if (modified != m_lastModified)
  {
    m_lastModified = modified;
    emit modifiedChanged(modified);
  }
}

void LabEditor::applyStyle()
{
  const bool dark = paletteIsDark(palette());
  const QColor border = token(Theme::Token::Border, dark);
  const QColor surface = token(Theme::Token::Surface, dark);
  const QColor warning = token(Theme::Token::Warning, dark);
  const QColor disabled = token(Theme::Token::TextDisabled, dark);
  const QColor text = token(Theme::Token::Text, dark);
  m_starter->setLook(border, QColor(), radiusPanel, true);
  m_rlvCard->setLook(border, Theme::mix(surface, token(Theme::Token::AccentText, dark), 0.08), radiusPanel, false);
  m_rlvIcon->setPixmap(LucideIcons::icon(QStringLiteral("lightbulb"), token(Theme::Token::AccentText, dark), disabled).pixmap(iconSmall, iconSmall));
  m_outsideBar->setLook(warning, Theme::mix(surface, warning, 0.10), radiusControl, false);
  m_outsideIcon->setPixmap(LucideIcons::icon(QStringLiteral("triangle-alert"), warning, disabled).pixmap(iconSmall, iconSmall));
  QPalette muted = m_starterText->palette();
  muted.setColor(QPalette::WindowText, token(Theme::Token::TextMuted, dark));
  m_starterText->setPalette(muted);
  // normal buttons (surface_raised fill, border, text), Save with its icon; greyed with text_muted and a
  // half border (job U3: higher contrast, so the word on a greyed button stays readable at 4.5:1)
  const QString normal = QStringLiteral(
    "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: 0 %5px; }"
    "QPushButton:disabled { color: %6; border: 1px solid %8; }"
    "QPushButton:focus { border: 2px solid %7; }")
    .arg(token(Theme::Token::SurfaceRaised, dark).name(), text.name(), border.name())
    .arg(radiusControl).arg(spacingM)
    .arg(token(Theme::Token::TextMuted, dark).name(), token(Theme::Token::FocusRing, dark).name(),
         Theme::mix(token(Theme::Token::SurfaceRaised, dark), border, 0.5).name());
  QPalette unsaved = m_unsaved->palette();
  unsaved.setColor(QPalette::WindowText, warning);
  m_unsaved->setPalette(unsaved);
  for (QPushButton* b : findChildren<QPushButton*>()) b->setStyleSheet(normal);
  m_save->setIcon(LucideIcons::icon(QStringLiteral("save"), text, disabled));
  m_exampleButton->setIcon(LucideIcons::icon(QStringLiteral("file-code"), text, disabled));
  setMessage(m_message->text(), m_messageTone);
}

void LabEditor::changeEvent(QEvent* event)
{
  QWidget::changeEvent(event);
  if (event->type() == QEvent::PaletteChange) applyStyle();
}

bool LabEditor::event(QEvent* event)
{
  return QWidget::event(event);
}
