/*
 * PinglyMotion Script Lab - the Script Lab panel: building the Live page (issue 292)
 *
 * The watched folder, the log and refreshing the page are in scriptlabpanelwatch.cpp.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QDockWidget>
#include <QCheckBox>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QTextDocument>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QJsonArray>
#include <QListWidget>
#include <QToolButton>
#include <QSet>
#include <QTextBlock>
#include <QUrl>
#include <QEvent>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QSpinBox>

#include "labtree.h"
#include "channelmapview.h"
#include "objectsview.h"
#include "lsl/lint.h"
#include "lua/sluascript.h"
#include "lucideicons.h"
#include "labplayer.h"
#include "theme.h"
#include "usersettings.h"
#include "scriptlabpanelui.h"

#include "labimproveview.h"
#include "scriptlabpanel.h"

using namespace LabUi;

// --- Live (issue 292) -------------------------------------------------------

void ScriptLabPanel::refreshCounts()
{
  if (!m_restrictionsSection || !m_liveRestrictionsSection || !m_repliesSection) return;
  const int held = m_state ? int(m_state->restrictions().size()) : 0;
  m_restrictionsSection->setCount(QString::number(held));
  m_liveRestrictionsSection->setCount(QString::number(held));
  // one entry for each line run, Reset or switch; the indented lines under it belong to it
  int entries = 0;
  for (QTextBlock block = m_log->document()->begin(); block.isValid(); block = block.next())
    if (!block.text().isEmpty() && !block.text().startsWith(QStringLiteral("  "))) ++entries;
  m_repliesSection->setCount(entries ? QString::number(entries) : tr("none"));
}

void ScriptLabPanel::buildLivePage()
{
  QWidget* page = new QWidget(m_tabs);
  page->setObjectName("scriptLabLivePage");
  QVBoxLayout* layout = new QVBoxLayout(page);
  layout->setContentsMargins(SpacingM, SpacingM, SpacingM, SpacingM);
  layout->setSpacing(SpacingS);
  // job UX-B: the channel map and record, recipe and player are tabs of their own now
  QWidget* mapPage = new QWidget(m_tabs);
  mapPage->setObjectName("scriptLabMapPage");
  QVBoxLayout* mapLayout = new QVBoxLayout(mapPage);
  mapLayout->setContentsMargins(SpacingM, SpacingM, SpacingM, SpacingM);
  mapLayout->setSpacing(SpacingS);
  m_mapEmpty = new QLabel(tr("Watch a folder as one object on Live scripts. Then this page shows who talks to whom."), mapPage);
  m_mapEmpty->setObjectName("scriptLabMapEmpty");
  m_mapEmpty->setWordWrap(true);
  mapLayout->addWidget(m_mapEmpty);
  // WP-01 BA2: how to read the map, with one example, always in sight (the owner could not tell how it works)
  m_mapHow = new QLabel(QStringList{tr("Each box is a part of your object. Each arrow is a message from one part to another."),
                                    tr("Example: the arrow from Root to Collar says link message 7002: lock."),
                                    tr("Root told Collar to lock, using the number 7002."),
                                    tr("A channel is a number scripts talk on, like a radio channel."),
                                    tr("Only scripts that listen on that channel hear the message."),
                                    tr("An arrow with a cross reached nobody. It says why.")}.join(QLatin1Char('\n')), mapPage);
  m_mapHow->setObjectName("scriptLabMapHow");
  m_mapHow->setWordWrap(true);
  m_mapHow->setTextFormat(Qt::PlainText);
  mapLayout->addWidget(m_mapHow);
  QWidget* playerPage = new QWidget(m_tabs);
  playerPage->setObjectName("scriptLabPlayerPage");
  QVBoxLayout* playerLayout = new QVBoxLayout(playerPage);
  playerLayout->setContentsMargins(SpacingM, SpacingM, SpacingM, SpacingM);
  playerLayout->setSpacing(SpacingS);
  m_playerEmpty = new QLabel(tr("Watch a folder as one object on Live scripts. Then press Record what I do here, and watch your steps again."), playerPage);
  m_playerEmpty->setObjectName("scriptLabPlayerEmpty");
  m_playerEmpty->setWordWrap(true);
  playerLayout->addWidget(m_playerEmpty);
  // queue 1 item 5, parts b and c: the page Improve a setup
  QWidget* improvePage = new QWidget(m_tabs);
  improvePage->setObjectName("scriptLabImprovePage");
  QVBoxLayout* improveLayout = new QVBoxLayout(improvePage);
  improveLayout->setContentsMargins(SpacingM, SpacingM, SpacingM, SpacingM);
  improveLayout->setSpacing(SpacingS);
  m_improve = new LabImproveView(improvePage);
  improveLayout->addWidget(m_improve);
  improveLayout->addStretch(1);
  connect(m_improve, &LabImproveView::importRequested, this, &ScriptLabPanel::chooseFolder);
  connect(m_improve, &LabImproveView::recordRequested, this, [this]()
  {
    showPage(PlayerPage);
    setRecording(true);
  });
  connect(m_improve, &LabImproveView::placeRequested, this, [this](const QString& file, int line)
  {
    if (file != m_shownFile && !showScript(file)) return;
    if (!isPoppedOut(LivePage)) showPage(LivePage);
    showScriptPlace(line, 1);
  });

  // --- the example's steps (job U3): shown after Make example project and from Help > Script Lab steps
  m_stepCard = new LabStepCard(page);
  m_stepCard->hide();
  layout->addWidget(m_stepCard);
  connect(m_stepCard, &LabStepCard::stepRequested, this, [this](int index) { doStep(index); });
  connect(m_stepCard, &LabStepCard::closeRequested, this, &ScriptLabPanel::closeSteps);

  // --- the empty state: no folder watched (charter P4)
  m_liveEmpty = new ScriptLabFrame(page);
  m_liveEmpty->setObjectName("scriptLabLiveEmpty");
  QVBoxLayout* card = new QVBoxLayout(m_liveEmpty);
  card->setContentsMargins(SpacingL, SpacingL, SpacingL, SpacingL);
  card->setSpacing(SpacingS);
  QHBoxLayout* headingRow = new QHBoxLayout;
  headingRow->setSpacing(SpacingS);
  m_liveEmptyIcon = new QLabel(m_liveEmpty);
  m_liveEmptyIcon->setObjectName("scriptLabLiveEmptyIcon");
  headingRow->addWidget(m_liveEmptyIcon);
  m_liveEmptyHeading = new QLabel(tr("No folder watched"), m_liveEmpty);
  m_liveEmptyHeading->setObjectName("scriptLabLiveEmptyHeading");
  QFont heading = m_liveEmptyHeading->font();   // the "heading" type token: 20 px next to the 13 px body
  heading.setWeight(QFont::DemiBold);
  if (heading.pointSizeF() > 0) heading.setPointSizeF(heading.pointSizeF() * 20.0 / 13.0);
  m_liveEmptyHeading->setFont(heading);
  headingRow->addWidget(m_liveEmptyHeading);
  headingRow->addStretch(1);
  card->addLayout(headingRow);
  m_liveEmptyText = new QLabel(tr("Script Lab shows your scripts from a folder on your PC. Choose a folder to see them here."), m_liveEmpty);
  m_liveEmptyText->setObjectName("scriptLabLiveEmptyText");
  m_liveEmptyText->setWordWrap(true);
  card->addWidget(m_liveEmptyText);

  // job U3: a finished example first, from one click (value first); then your own folders
  m_makeExample = new QPushButton(tr("Make example project"), m_liveEmpty);
  m_makeExample->setObjectName("scriptLabMakeExample");
  m_makeExample->setMinimumHeight(ControlLarge);
  m_makeExample->setIconSize(QSize(20, 20));
  m_makeExample->setToolTip(tr("Copies a working example to your folder and shows it in 3D."));
  m_newFolder = new QPushButton(tr("New folder"), m_liveEmpty);
  m_newFolder->setObjectName("scriptLabNewFolder");
  m_newFolder->setMinimumHeight(ControlLarge);
  m_newFolder->setToolTip(tr("Makes an empty folder for your scripts and watches it."));
  m_watch = new QPushButton(tr("Watch folder..."), m_liveEmpty);
  m_watch->setObjectName("scriptLabWatch");
  m_watch->setMinimumHeight(ControlLarge);
  m_watch->setIconSize(QSize(20, 20));
  m_watch->setToolTip(tr("Choose the folder with your .lsl scripts. Each time you save one, it is checked and run again here."));
  // WP-01 C3: the other example toys, listed in the Library under Examples
  m_moreExamplesEmpty = new QPushButton(tr("More examples..."), m_liveEmpty);
  m_moreExamplesEmpty->setObjectName("scriptLabMoreExamplesEmpty");
  m_moreExamplesEmpty->setMinimumHeight(ControlLarge);
  m_moreExamplesEmpty->setToolTip(tr("Shows every example toy with props in the Library, under Examples. Pick one and press Make this example."));
  m_example = new QPushButton(tr("Try the example scripts"), m_liveEmpty);
  m_example->setObjectName("scriptLabTryExamples");
  m_example->setMinimumHeight(ControlLarge);
  m_example->setIconSize(QSize(20, 20));
  // the two buttons in a row that wraps, so the second goes under the first in a narrow docked panel
  QWidget* emptyButtons = new QWidget(m_liveEmpty);
  emptyButtons->setObjectName("scriptLabLiveEmptyButtons");
  FlowLayout* emptyFlow = new FlowLayout(emptyButtons, SpacingS);
  m_makeExample->setParent(emptyButtons);
  m_moreExamplesEmpty->setParent(emptyButtons);
  m_watch->setParent(emptyButtons);
  m_newFolder->setParent(emptyButtons);
  m_example->setParent(emptyButtons);
  emptyFlow->addWidget(m_makeExample);
  emptyFlow->addWidget(m_moreExamplesEmpty);
  emptyFlow->addWidget(m_watch);
  emptyFlow->addWidget(m_newFolder);
  emptyFlow->addWidget(m_example);
  card->addWidget(emptyButtons);
  layout->addWidget(m_liveEmpty);

  // --- the folder and Stop watching, while watching
  m_liveFolderLabel = new QLabel(tr("Folder"), page);
  m_liveFolder = new QLineEdit(page);
  m_liveFolder->setObjectName("scriptLabLiveFolder");
  m_liveFolder->setReadOnly(true);
  m_liveFolder->setMinimumHeight(ControlHeight);
  m_liveFolder->setPlaceholderText(tr("No folder watched"));
  m_liveFolder->setToolTip(tr("The folder with your .lsl scripts. It is only read, never changed."));
  m_liveFolderLabel->setBuddy(m_liveFolder);

  m_unwatch = new QPushButton(tr("Stop watching"), page);
  m_unwatch->setObjectName("scriptLabUnwatch");
  m_unwatch->setMinimumHeight(ControlHeight);

  QHBoxLayout* folderRow = new QHBoxLayout;
  folderRow->setSpacing(SpacingS);
  folderRow->addWidget(m_liveFolderLabel);
  folderRow->addWidget(m_liveFolder, 1);
  folderRow->addWidget(m_unwatch);
  layout->addLayout(folderRow);

  // WP-01 C3 to C5: open another whole folder, find more examples, and remove the example project
  // (the project owner's beta.2 test). A row that wraps in a narrow docked panel.
  m_liveFolderButtons = new QWidget(page);
  m_liveFolderButtons->setObjectName("scriptLabLiveFolderButtons");
  FlowLayout* folderFlow = new FlowLayout(m_liveFolderButtons, SpacingS);
  m_openFolder = new QPushButton(tr("Open folder..."), m_liveFolderButtons);
  m_openFolder->setObjectName("scriptLabOpenFolder");
  m_openFolder->setMinimumHeight(ControlHeight);
  m_openFolder->setToolTip(tr("Open another folder of scripts. Its sub-folders are the parts of one object; all of it is watched."));
  m_moreExamples = new QPushButton(tr("More examples..."), m_liveFolderButtons);
  m_moreExamples->setObjectName("scriptLabMoreExamples");
  m_moreExamples->setMinimumHeight(ControlHeight);
  m_moreExamples->setToolTip(m_moreExamplesEmpty->toolTip());
  m_removeExample = new QPushButton(tr("Remove example project"), m_liveFolderButtons);
  m_removeExample->setObjectName("scriptLabRemoveExample");
  m_removeExample->setMinimumHeight(ControlHeight);
  m_removeExample->setToolTip(tr("Stops the example project, takes its props away and moves its folder to the bin. Asks first."));
  folderFlow->addWidget(m_openFolder);
  folderFlow->addWidget(m_moreExamples);
  folderFlow->addWidget(m_removeExample);
  layout->addWidget(m_liveFolderButtons);

  // what happened last, in words (colour and icon only back it up): the mockup's status line,
  // a box in the tone's colour with a circle-check or circle-x icon and the word in bold
  m_liveStatusFrame = new ScriptLabFrame(page);
  m_liveStatusFrame->setObjectName("scriptLabLiveStatusLine");
  QHBoxLayout* statusRow = new QHBoxLayout(m_liveStatusFrame);
  statusRow->setContentsMargins(SpacingS, SpacingS, SpacingS, SpacingS);
  statusRow->setSpacing(SpacingS);
  m_liveStatusIcon = new QLabel(m_liveStatusFrame);
  m_liveStatusIcon->setObjectName("scriptLabLiveStatusIcon");
  statusRow->addWidget(m_liveStatusIcon, 0, Qt::AlignTop);
  m_liveStatus = new QLabel(m_liveStatusFrame);
  m_liveStatus->setObjectName("scriptLabLiveStatus");
  m_liveStatus->setWordWrap(true);
  m_liveStatus->setTextFormat(Qt::RichText);
  m_liveStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
  statusRow->addWidget(m_liveStatus, 1);
  layout->addWidget(m_liveStatusFrame);

  m_runAgain = new QPushButton(tr("Run again"), page);
  m_runAgain->setObjectName("scriptLabRunAgain");
  m_runAgain->setMinimumHeight(ControlCompact);
  m_openEditor = new QPushButton(tr("Open in editor"), page);
  m_openEditor->setObjectName("scriptLabOpenEditor");
  m_openEditor->setMinimumHeight(ControlHeight);
  QHBoxLayout* scriptButtons = new QHBoxLayout;
  scriptButtons->setSpacing(SpacingS);
  scriptButtons->addWidget(m_runAgain);
  scriptButtons->addWidget(m_openEditor);
  scriptButtons->addStretch(1);
  layout->addLayout(scriptButtons);
  // why they are greyed, readable without hovering (job U3, charter P6)
  m_scriptButtonsReason = new QLabel(page);
  m_scriptButtonsReason->setObjectName("scriptLabScriptButtonsReason");
  m_scriptButtonsReason->setWordWrap(true);
  m_scriptButtonsReason->setTextFormat(Qt::PlainText);
  m_scriptButtonsReason->hide();
  layout->addWidget(m_scriptButtonsReason);

  // Script Lab step 7 (issue 293): the run's effects in the 3D view, off until ticked
  // a clear on/off button since job U3: on has the selection fill and a check mark
  m_effectsBox = new QPushButton(tr("Show effects in 3D view"), page);
  m_effectsBox->setObjectName("scriptLabShowEffects");
  m_effectsBox->setCheckable(true);
  m_effectsBox->setChecked(false);
  m_effectsBox->setMinimumHeight(ControlHeight);
  m_effectsBox->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
  m_effectsBox->setToolTip(tr("Play the animation the script started on a preview figure and show worn objects and locks. "
                              "Your animation is not changed; untick to see it again."));
  layout->addWidget(m_effectsBox);
  m_effectsStatus = new QLabel(page);
  m_effectsStatus->setObjectName("scriptLabEffectsStatus");
  m_effectsStatus->setWordWrap(true);
  m_effectsStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_effectsStatus->hide();
  layout->addWidget(m_effectsStatus);
  connect(m_effectsBox, &QPushButton::toggled, this, &ScriptLabPanel::effectsToggled);

  // --- job A3: record what I do, and replay it after every save. One button and one line in
  // Beginner mode; the recipe file and Replay now only in Expert mode (charter P5)
  m_recipeRow = new QWidget(playerPage);
  m_recipeRow->setObjectName("scriptLabRecipeRow");
  QVBoxLayout* recipeRow = new QVBoxLayout(m_recipeRow);
  recipeRow->setContentsMargins(0, 0, 0, 0);
  recipeRow->setSpacing(SpacingXs);
  m_recordButton = new QPushButton(tr("Record what I do"), m_recipeRow);
  m_recordButton->setObjectName("scriptLabRecord");
  m_recordButton->setCheckable(true);
  m_recordButton->setMinimumHeight(ControlHeight);
  m_recordButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
  m_recordButton->setToolTip(tr("Records your clicks on props, menu buttons and RLV lines for the viewer. "
                                "After every save, the program repeats them and says what changed."));
  recipeRow->addWidget(m_recordButton);
  m_recipeStatus = new QLabel(m_recipeRow);
  m_recipeStatus->setObjectName("scriptLabRecipeStatus");
  m_recipeStatus->setWordWrap(true);
  m_recipeStatus->setTextFormat(Qt::PlainText);
  m_recipeStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
  recipeRow->addWidget(m_recipeStatus);
  playerLayout->addWidget(m_recipeRow);
  connect(m_recordButton, &QPushButton::clicked, this, [this](bool on) { setRecording(on); });
  m_recipeSection = addSection(QStringLiteral("recipe"), tr("Recipe"), false, playerPage, playerLayout);
  m_recipeFileLine = new QLabel(m_recipeSection->body());
  m_recipeFileLine->setObjectName("scriptLabRecipeFile");
  m_recipeFileLine->setWordWrap(true);
  m_recipeFileLine->setTextFormat(Qt::PlainText);
  m_recipeFileLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_recipeSection->bodyLayout()->addWidget(m_recipeFileLine);
  m_recipeText = new QPlainTextEdit(m_recipeSection->body());
  m_recipeText->setObjectName("scriptLabRecipeText");
  m_recipeText->setReadOnly(true);
  m_recipeText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  m_recipeText->setToolTip(tr("The recipe file. You may edit it in your own editor."));
  m_recipeText->setMinimumHeight(5 * m_recipeText->fontMetrics().height() + 2 * SpacingS);
  m_recipeSection->bodyLayout()->addWidget(m_recipeText);
  m_replayButton = new QPushButton(tr("Replay now"), m_recipeSection->body());
  m_replayButton->setObjectName("scriptLabReplayNow");
  m_replayButton->setMinimumHeight(ControlCompact);
  m_replayButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
  m_replayButton->setToolTip(tr("Repeats the recipe's steps now, without a save."));
  m_recipeSection->bodyLayout()->addWidget(m_replayButton);
  connect(m_replayButton, &QPushButton::clicked, this, [this] { replayNow(); });
  // --- job B3: the player, the newest replay as a film; shown in Beginner mode too
  m_player = new LabPlayer(playerPage);
  playerLayout->addWidget(m_player);
  playerLayout->addStretch(1);
  connect(m_player, &LabPlayer::momentChanged, this, [this] { updatePrimProps(); });
  m_expert = UserSettings::expertMode();
  UserSettings::watchExpertMode(this, [this](bool on) { setExpertMode(on); });
  // WP-20 part 2: the Lua switch in Setup makes the folder watch take .luau and .slua files too
  UserSettings::watchScriptEditor(this, [this]() { if (m_watcher) m_watcher->setSluaFiles(UserSettings::luaSwitch()); });

  // --- WP-01 Part B: the parts under the buttons as sub-tabs on the left (labsubtabs.h), so the page is
  // only as tall as the part in front; "Object and Script" is one group, and each of its two parts can
  // also be popped out alone
  m_liveSub = new LabSubTabs(pageKey(LivePage), page);
  layout->addWidget(m_liveSub);
  QVBoxLayout* workGroup = m_liveSub->addGroup(QStringLiteral("work"), tr("Object and Script"),
                                               tr("The tree of your object beside the script you picked in it"));
  QVBoxLayout* problemsGroup = m_liveSub->addGroup(QStringLiteral("problems"), tr("Errors and warnings"),
                                                   tr("What is wrong in the script, with line and column"));
  QVBoxLayout* logGroup = m_liveSub->addGroup(QStringLiteral("log"), tr("Event log"), tr("What the script did in the last run"));
  QVBoxLayout* restrictionsGroup = m_liveSub->addGroup(QStringLiteral("restrictionsNow"), tr("RLV restrictions now"),
                                                       tr("The restrictions the scripts hold now"));
  QVBoxLayout* objectsGroup = m_liveSub->addGroup(QStringLiteral("objects"), tr("Objects"),
                                                  tr("The objects of the last run and the newest menu"));
  QVBoxLayout* inputGroup = m_liveSub->addGroup(QStringLiteral("input"), tr("Send input"), tr("A touch, a chat line or a menu answer"));
  QVBoxLayout* inventoryGroup = m_liveSub->addGroup(QStringLiteral("inventory"), tr("Inventory"), tr("What the object holds in the run"));

  // --- job U3: the tree on the left and the editor on the right when the panel is wide, stacked when narrow
  m_workArea = new QWidget(page);
  m_workArea->setObjectName("scriptLabWorkArea");
  m_workLayout = new QBoxLayout(QBoxLayout::TopToBottom, m_workArea);
  m_workLayout->setContentsMargins(0, 0, 0, 0);
  m_workLayout->setSpacing(SpacingS);
  m_treeColumn = new QWidget(m_workArea);
  m_treeColumn->setObjectName("scriptLabTreeColumn");
  QVBoxLayout* treeColumn = new QVBoxLayout(m_treeColumn);
  treeColumn->setContentsMargins(0, 0, 0, 0);
  treeColumn->setSpacing(SpacingS);
  m_editorColumn = new QWidget(m_workArea);
  m_editorColumn->setObjectName("scriptLabEditorColumn");
  QVBoxLayout* editorColumn = new QVBoxLayout(m_editorColumn);
  editorColumn->setContentsMargins(0, 0, 0, 0);
  editorColumn->setSpacing(SpacingS);
  m_workLayout->addWidget(m_treeColumn);
  m_workLayout->addWidget(m_editorColumn);
  workGroup->addWidget(m_workArea);

  // --- the folder as one object (lane 1 job D): a tree with icons, colour dots, sums and memory
  m_treeSection = addSection(QStringLiteral("tree"), tr("Object"), true, m_treeColumn, treeColumn);
  // one line on what the tree shows, and the switch that links it with the 3D view (job U3)
  m_treeLine = new QLabel(tr("This tree is your object. Each folder in it is one prim."), m_treeSection->body());
  m_treeLine->setObjectName("scriptLabTreeLine");
  m_treeLine->setWordWrap(true);
  m_treeSection->bodyLayout()->addWidget(m_treeLine);
  m_followBox = new QCheckBox(tr("Follow selection in 3D view"), m_treeSection->body());
  m_followBox->setObjectName("scriptLabFollowSelection");
  m_followBox->setToolTip(tr("Click a piece here to light up its prop in 3D view. "
                             "Click a prop and its row is picked here."));
  m_followBox->setChecked(UserSettings::scriptLabFollowSelection());
  m_treeSection->bodyLayout()->addWidget(m_followBox);
  connect(m_followBox, &QCheckBox::toggled, this, [](bool on) { UserSettings::setScriptLabFollowSelection(on); });
  m_folderTree = new LabFolderTree(m_treeSection->body());
  m_treeSection->bodyLayout()->addWidget(m_folderTree);
  connect(m_folderTree, &LabFolderTree::scriptPicked, this, [this](const QString& file) { showScript(file); });
  // a piece picked in the tree lights up its prop in the 3D view (the name is the link)
  connect(m_folderTree, &LabFolderTree::primPicked, this, [this](const QString& prim)
  {
    if (m_followBox->isChecked() && m_hooks.selectProp) m_hooks.selectProp(prim);
  });

  // the short maker guide ("How to lay out the folder") moved to the help view behind the ? button
  // (UX small fixes, labhelpview.h): help does not sit among the working parts

  // --- the script, read only, with line numbers
  m_scriptSection = addSection(QStringLiteral("script"), tr("Script"), true, m_editorColumn, editorColumn);
  // the script in our own text box (lane 1, job F1): editable, Save runs it (labeditor.h)
  m_editor = new LabEditor(m_scriptSection->body());
  m_scriptView = m_editor->codeEdit();
  m_scriptView->setObjectName("scriptLabScriptView");
  m_editor->setHintsOn(m_hintsOn);
  m_scriptSection->bodyLayout()->addWidget(m_editor);
  connect(m_editor, &LabEditor::modifiedChanged, this, [this](bool)
  {
    // the part's title follows the editor's file (also a new one from an example), the count its unsaved mark
    if (!m_editor->fileName().isEmpty()) m_scriptSection->setTitle(tr("Script: %1").arg(m_editor->fileName()));
    m_scriptSection->setCount(m_editor->unsavedMark());
    m_scriptSection->setVisible((m_watcher && m_watcher->watching()) || m_editor->isModified());
  });
  connect(m_editor, &LabEditor::saved, this, &ScriptLabPanel::runSavedScript);

  // --- errors and warnings with line and column (lint warnings too)
  m_problemsSection = addSection(QStringLiteral("problems"), tr("Errors and warnings"), true, page, problemsGroup);
  m_problems = new QListWidget(m_problemsSection->body());
  m_problems->setObjectName("scriptLabProblems");
  m_problems->setToolTip(tr("Click a line, or press Enter, to show it in the script"));
  m_problems->setMinimumHeight(3 * m_problems->fontMetrics().height() + 2 * SpacingS);
  m_problems->setWordWrap(true);
  m_problemsSection->bodyLayout()->addWidget(m_problems);

  // --- what the run did
  m_logSection = addSection(QStringLiteral("log"), tr("Event log"), true, page, logGroup);
  m_runLog = new QPlainTextEdit(m_logSection->body());
  m_runLog->setObjectName("scriptLabRunLog");
  m_runLog->setReadOnly(true);
  m_runLog->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  m_runLog->setToolTip(tr("What the script did in the last run, in simulated seconds. Click an error or RLV line to show it in the script."));
  m_runLog->setMinimumHeight(6 * m_runLog->fontMetrics().height() + 2 * SpacingS);
  m_logSection->bodyLayout()->addWidget(m_runLog);

  // --- job A4: the channel map, who talks to whom in the run (LabChannelMap). Folded in Beginner
  // mode and open in Expert mode (charter P5); a click on a box picks its prim in the tree, a click
  // on an arrow shows the script line that sent it
  m_mapSection = addSection(QStringLiteral("map"), tr("Who talks to whom"), false, mapPage, mapLayout);
  m_mapLine = new QLabel(tr("Each box is a part. Each arrow is a message, with its channel."), m_mapSection->body());
  m_mapLine->setObjectName("scriptLabChannelMapLine");
  m_mapLine->setWordWrap(true);
  m_mapLine->setTextFormat(Qt::PlainText);
  m_mapSection->bodyLayout()->addWidget(m_mapLine);
  m_mapView = new ChannelMapView(m_mapSection->body());
  m_mapView->setToolTip(tr("Click a box to pick it in the tree. Click an arrow to see the line that sent it."));
  m_mapSection->bodyLayout()->addWidget(m_mapView);
  m_mapProblems = new QLabel(m_mapSection->body());
  m_mapProblems->setObjectName("scriptLabChannelMapProblems");
  m_mapProblems->setWordWrap(true);
  m_mapProblems->setTextFormat(Qt::PlainText);
  m_mapProblems->hide();
  m_mapSection->bodyLayout()->addWidget(m_mapProblems);
  connect(m_mapView, &ChannelMapView::boxActivated, this, [this](int box) { activateMapBox(box); });
  connect(m_mapView, &ChannelMapView::arrowActivated, this, [this](int arrow) { activateMapArrow(arrow); });
  mapLayout->addStretch(1);

  // --- the RLV restrictions now (the same state as the Type commands page)
  m_liveRestrictionsSection = addSection(QStringLiteral("restrictionsNow"), tr("RLV restrictions now"), true, page, restrictionsGroup);
  m_liveRestrictionsEmpty = new QLabel(tr("No restrictions. A script that says @detach=n holds one."), m_liveRestrictionsSection->body());
  m_liveRestrictionsEmpty->setObjectName("scriptLabLiveRestrictionsEmpty");
  m_liveRestrictionsEmpty->setWordWrap(true);
  m_liveRestrictionsSection->bodyLayout()->addWidget(m_liveRestrictionsEmpty);
  m_liveRestrictions = makeRestrictionList(m_liveRestrictionsSection->body());
  m_liveRestrictions->setObjectName("scriptLabLiveRestrictions");
  m_liveRestrictionsSection->bodyLayout()->addWidget(m_liveRestrictions);

  // --- the objects of the last LSL run and the newest dialog (step 5); folded at first, as in the mockup
  m_objectsSection = addSection(QStringLiteral("objects"), tr("Objects"), false, page, objectsGroup);
  m_objectsView = new ScriptLabObjectsView(m_objectsSection->body());
  m_objectsView->setEmbedded(true);
  m_objectsSection->bodyLayout()->addWidget(m_objectsView);
  // the newest dialog with its buttons, under the objects, as in the mockup
  m_inputDialog = sectionLabel(QString(), m_objectsSection->body());
  m_inputDialog->setObjectName("scriptLabInputDialog");
  m_inputDialog->setWordWrap(true);
  m_inputDialog->setTextFormat(Qt::PlainText);
  m_inputDialog->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_objectsSection->bodyLayout()->addWidget(m_inputDialog);
  m_inputDialogMessage = new QLabel(m_objectsSection->body());
  m_inputDialogMessage->setObjectName("scriptLabDialogMessage");
  m_inputDialogMessage->setWordWrap(true);
  m_inputDialogMessage->setTextFormat(Qt::PlainText);
  m_inputDialogMessage->setTextInteractionFlags(Qt::TextSelectableByMouse);
  m_objectsSection->bodyLayout()->addWidget(m_inputDialogMessage);
  m_dialogButtonBox = new QWidget(m_objectsSection->body());
  m_dialogButtonBox->setObjectName("scriptLabDialogButtons");
  m_dialogGrid = new QGridLayout(m_dialogButtonBox);
  m_dialogGrid->setContentsMargins(0, 0, 0, 0);
  m_dialogGrid->setSpacing(SpacingS);
  m_objectsSection->bodyLayout()->addWidget(m_dialogButtonBox);

  // --- touch, chat and dialog answers (issue 308); folded at first, as in the mockup
  m_inputSection = addSection(QStringLiteral("input"), tr("Send input"), false, page, inputGroup);
  buildInputSection(m_inputSection->body(), m_inputSection->bodyLayout());

  // --- the simulated inventory of the object chosen under Send input (step 9b-4, slice 3); folded at
  // first, as in the mockup: Item and Type, then the caption that nothing comes from Second Life
  m_inventorySection = addSection(QStringLiteral("inventory"), tr("Inventory"), false, page, inventoryGroup);
  m_inventoryEmpty = new QLabel(tr("No inventory yet. An AI assistant gives one with lsl_run."), m_inventorySection->body());
  m_inventoryEmpty->setObjectName("scriptLabInventoryEmpty");
  m_inventoryEmpty->setWordWrap(true);
  m_inventorySection->bodyLayout()->addWidget(m_inventoryEmpty);
  m_inventory = new QTreeWidget(m_inventorySection->body());
  m_inventory->setObjectName("scriptLabInventory");
  m_inventory->setHeaderLabels({tr("Item"), tr("Type")});
  m_inventory->setRootIsDecorated(false);
  m_inventory->setUniformRowHeights(true);
  m_inventory->setSelectionMode(QAbstractItemView::NoSelection);
  m_inventory->header()->setSectionResizeMode(QHeaderView::Stretch);
  m_inventory->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_inventory->setToolTip(tr("What the object holds in the run: its scripts and the items given with it"));
  m_inventory->setMinimumHeight(4 * m_inventory->fontMetrics().height() + 2 * SpacingS);
  m_inventorySection->bodyLayout()->addWidget(m_inventory);
  m_inventoryNote = new QLabel(tr("Simulated: given with the run, nothing is read from Second Life."), m_inventorySection->body());
  m_inventoryNote->setObjectName("scriptLabInventoryNote");
  m_inventoryNote->setWordWrap(true);
  QFont noteFont = m_inventoryNote->font();   // the "caption" type token, as the mockup's .cap
  if (noteFont.pointSizeF() > 0) noteFont.setPointSizeF(noteFont.pointSizeF() * 11.0 / 13.0);
  m_inventoryNote->setFont(noteFont);
  m_inventorySection->bodyLayout()->addWidget(m_inventoryNote);
  connect(m_inputObject, &QComboBox::currentIndexChanged, this, &ScriptLabPanel::refreshInventory);
  layout->addStretch(1);

  // the page is taller than a small docked panel: it scrolls instead of forcing the panel's height up
  m_pages[LivePage] = makePageScroll(page, "scriptLabLiveScroll");
  m_pages[MapPage] = makePageScroll(mapPage, "scriptLabMapScroll");
  m_pages[PlayerPage] = makePageScroll(playerPage, "scriptLabPlayerScroll");
  m_pages[ImprovePage] = makePageScroll(improvePage, "scriptLabImproveScroll");
  // the tree beside the editor follows the Live page's own width (it may be a window of its own)
  m_pages[LivePage]->installEventFilter(this);

  connect(m_watch, &QPushButton::clicked, this, &ScriptLabPanel::chooseFolder);
  connect(m_openFolder, &QPushButton::clicked, this, &ScriptLabPanel::chooseFolder);
  connect(m_moreExamples, &QPushButton::clicked, this, &ScriptLabPanel::moreExamplesRequested);
  connect(m_moreExamplesEmpty, &QPushButton::clicked, this, &ScriptLabPanel::moreExamplesRequested);
  connect(m_removeExample, &QPushButton::clicked, this, [this]() { removeExampleProject(); });
  connect(m_makeExample, &QPushButton::clicked, this, &ScriptLabPanel::makeExampleProject);
  connect(m_newFolder, &QPushButton::clicked, this, &ScriptLabPanel::chooseNewFolder);
  connect(m_example, &QPushButton::clicked, this, &ScriptLabPanel::tryExampleScripts);
  connect(m_unwatch, &QPushButton::clicked, this, &ScriptLabPanel::stopWatching);
  connect(m_openEditor, &QPushButton::clicked, this, &ScriptLabPanel::openInEditor);
  connect(m_runAgain, &QPushButton::clicked, this, &ScriptLabPanel::runAgain);
  connect(m_problems, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) { showProblem(m_problems->row(item)); });
  // one click is enough to show the line (job R3); Enter and a double-click still work
  connect(m_problems, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) { showProblem(m_problems->row(item)); });
  m_runLog->viewport()->installEventFilter(this);

  setTabOrder(m_makeExample, m_moreExamplesEmpty);
  setTabOrder(m_moreExamplesEmpty, m_watch);
  setTabOrder(m_watch, m_newFolder);
  setTabOrder(m_newFolder, m_example);
  setTabOrder(m_example, m_liveFolder);
  setTabOrder(m_liveFolder, m_unwatch);
  setTabOrder(m_unwatch, m_openFolder);
  setTabOrder(m_openFolder, m_moreExamples);
  setTabOrder(m_moreExamples, m_removeExample);
  setTabOrder(m_removeExample, m_runAgain);
  setTabOrder(m_runAgain, m_openEditor);
  setTabOrder(m_openEditor, m_effectsBox);
  setTabOrder(m_effectsBox, m_treeSection->header());
  setTabOrder(m_treeSection->header(), m_followBox);
  setTabOrder(m_followBox, m_folderTree);
  setTabOrder(m_folderTree, m_scriptSection->header());
  setTabOrder(m_scriptSection->header(), m_editor->exampleButton());
  setTabOrder(m_editor->exampleButton(), m_editor->saveButton());
  setTabOrder(m_editor->saveButton(), m_editor->findButton());
  setTabOrder(m_editor->findButton(), m_editor->goToButton());
  setTabOrder(m_editor->goToButton(), m_editor->languageBox());   // shown only with the Lua switch on (job F3)
  setTabOrder(m_editor->languageBox(), m_editor->findField());
  setTabOrder(m_editor->findField(), m_editor->goToField());
  setTabOrder(m_editor->goToField(), m_editor->keepButton());
  setTabOrder(m_editor->keepButton(), m_editor->loadButton());
  setTabOrder(m_editor->loadButton(), m_editor->differenceButton());
  setTabOrder(m_editor->differenceButton(), m_editor->differenceView());
  setTabOrder(m_editor->differenceView(), m_scriptView);
  setTabOrder(m_scriptView, m_problemsSection->header());
  setTabOrder(m_problemsSection->header(), m_problems);
  setTabOrder(m_problems, m_logSection->header());
  setTabOrder(m_logSection->header(), m_runLog);
  setTabOrder(m_runLog, m_liveRestrictionsSection->header());
  setTabOrder(m_liveRestrictionsSection->header(), m_liveRestrictions);
  setTabOrder(m_liveRestrictions, m_objectsSection->header());
  setTabOrder(m_objectsSection->header(), m_objectsView->list());
  setTabOrder(m_objectsView->list(), m_inputSection->header());
  setTabOrder(m_inputSection->header(), m_inputObject);
  setTabOrder(m_inputObject, m_touch);
  setTabOrder(m_touch, m_chatChannel);
  setTabOrder(m_chatChannel, m_chatName);
  setTabOrder(m_chatName, m_chatText);
  setTabOrder(m_chatText, m_say);
  setTabOrder(m_say, m_inputLog);
  setTabOrder(m_inputLog, m_inventorySection->header());
  setTabOrder(m_inventorySection->header(), m_inventory);
  // WP-01 Part B: the sub-tab list and its Pop out come after the buttons, before the parts; each part
  // of "Object and Script" has its own Pop out right after its header (addPart)
  setTabOrder(m_effectsBox, m_liveSub->list());
  setTabOrder(m_liveSub->list(), m_liveSub->popOutButton());
  setTabOrder(m_liveSub->popOutButton(), m_treeSection->header());
  m_liveSub->addPart(QStringLiteral("work"), m_treeSection);
  m_liveSub->addPart(QStringLiteral("work"), m_scriptSection);
  m_liveSub->setGroupParts(QStringLiteral("problems"), {m_problemsSection});
  m_liveSub->setGroupParts(QStringLiteral("log"), {m_logSection});
  m_liveSub->setGroupParts(QStringLiteral("restrictionsNow"), {m_liveRestrictionsSection});
  m_liveSub->setGroupParts(QStringLiteral("objects"), {m_objectsSection});
  m_liveSub->setGroupParts(QStringLiteral("input"), {m_inputSection});
  m_liveSub->setGroupParts(QStringLiteral("inventory"), {m_inventorySection});
}
