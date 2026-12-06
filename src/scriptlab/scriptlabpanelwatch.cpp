/*
 * PinglyMotion Script Lab - the Script Lab panel: the watched folder, the editor link, the log and refreshing the Live page
 *
 * Part of the class ScriptLabPanel; scriptlabpanellive.cpp builds the Live page.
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

void ScriptLabPanel::updateWorldParts()
{
  // the effects box, Objects and Send input belong to a run: a watched folder, or the
  // world of an lsl_run (an AI assistant's), which needs no folder
  const bool watching = m_watcher && m_watcher->watching();
  const bool world = m_session && m_session->sandbox();
  for (QWidget* w : QList<QWidget*>{m_effectsBox, m_objectsSection, m_inputSection, m_inventorySection})
    w->setVisible(watching || world);
}

QJsonArray ScriptLabPanel::lintWarnings(const QString& source)
{
  if (source != m_lintSource)
  {
    m_lintSource = source;
    m_lintWarnings = QJsonArray();
    const lsl::Lint::Result result = lsl::Lint::lint(source);
    for (const lsl::LintWarning& w : result.warnings)
      m_lintWarnings.append(QJsonObject{{"line", w.line}, {"column", w.column}, {"id", w.id}, {"message", w.message}});
  }
  return m_lintWarnings;
}

QString ScriptLabPanel::exampleScriptsFolder() const
{
  if (!m_examplesFolder.isEmpty()) return m_examplesFolder;
  return QDir::cleanPath(EffectsPreview::defaultExamplesFolder() + QStringLiteral("/scriptlab"));
}

bool ScriptLabPanel::tryExampleScripts()
{
  const QString folder = exampleScriptsFolder();
  if (folder.isEmpty() || !QFileInfo(folder).isDir())
  {
    m_refusal = tr("Error: the example scripts are not next to the program.");
    refreshLive();
    return false;
  }
  // the examples are separate scripts, not one object: each runs on its own
  if (!watchWith(folder, QJsonObject())) return false;
  // the RLV example first, so the restrictions show at once
  if (m_watcher->scripts().contains(QStringLiteral("rlv_lock.lsl"))) m_watcher->runScript(QStringLiteral("rlv_lock.lsl"));
  return true;
}

void ScriptLabPanel::setWatcher(LabWatcher* watcher)
{
  for (const QMetaObject::Connection& c : m_watcherConnections) disconnect(c);
  m_watcherConnections.clear();
  m_watcher = watcher;
  if (watcher)
  {
    watcher->setSluaFiles(UserSettings::luaSwitch());
    m_watcherConnections << connect(watcher, &LabWatcher::resultChanged, this, &ScriptLabPanel::refreshLive);
    m_watcherConnections << connect(watcher, &LabWatcher::watchChanged, this, &ScriptLabPanel::refreshLive);
    m_watcherConnections << connect(watcher, &LabWatcher::resultChanged, this, &ScriptLabPanel::refreshMenuBox);
    m_watcherConnections << connect(watcher, &LabWatcher::watchChanged, this, &ScriptLabPanel::refreshMenuBox);
    m_watcherConnections << connect(watcher, &LabWatcher::recipeChanged, this, &ScriptLabPanel::refreshRecipe);
    m_watcherConnections << connect(watcher, &LabWatcher::watchChanged, this, &ScriptLabPanel::refreshRecipe);
  }
  m_refusal.clear();
  connectEffectsToWatcher();
  refreshLive();
  refreshRecipe();
}

bool ScriptLabPanel::watchFolder(const QString& folder)
{
  // the folder is one object (lane 1 job D): every save runs all its scripts together
  return watchWith(folder, QJsonObject{{"linkset", true}});
}

bool ScriptLabPanel::watchWith(const QString& folder, const QJsonObject& options)
{
  if (!m_watcher) return false;
  m_pickedFile.clear();
  const LabWatcher::Result result = m_watcher->watch(QDir::fromNativeSeparators(folder), options);
  if (!result.ok())
  {
    m_refusal = tr("Error: %1").arg(result.error);
    refreshLive();
    return false;
  }
  m_refusal.clear();
  refreshLive();
  return true;
}

void ScriptLabPanel::stopWatching()
{
  m_pickedFile.clear();
  if (m_watcher) m_watcher->unwatch();
  m_refusal.clear();
  refreshLive();
}

void ScriptLabPanel::chooseFolder()
{
#ifdef Q_OS_WASM
  // a web page cannot read or watch a folder on the computer (docs/DEV.md, "Web-ready code", rule 3)
  setLiveStatus(tr("Error: watching a script folder needs the desktop program. A web page cannot read the folders on your computer."), 2);
  return;
#endif
  const QString start = (m_watcher && m_watcher->watching()) ? m_watcher->folder() : QDir::homePath();
  const QString folder = QFileDialog::getExistingDirectory(this, tr("Choose the folder with your scripts"), start);
  if (!folder.isEmpty()) watchFolder(folder);
}

void ScriptLabPanel::openInEditor()
{
  if (!m_watcher) return;
  const QString path = m_watcher->absolutePath(m_shownFile);
  if (path.isEmpty()) return;
#ifdef Q_OS_WASM
  setLiveStatus(tr("Error: opening a script in your editor needs the desktop program."), 2);
  return;
#endif
  // the system's own program for .lsl files; nothing is written here
  if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
    setLiveStatus(tr("Error: no program on this computer opens .lsl files. Open %1 in your editor yourself, "
                     "or choose a program for .lsl files in the system settings.").arg(QDir::toNativeSeparators(path)), 2);
}

void ScriptLabPanel::showProblem(int index)
{
  if (index < 0 || index >= m_shownProblems.size()) return;
  const QJsonObject problem = m_shownProblems.at(index);
  showScriptPlace(problem.value("line").toInt(), problem.value("column").toInt());
}

bool ScriptLabPanel::showLogLine(int logLine)
{
  const QTextBlock entry = m_runLog->document()->findBlockByNumber(logLine);
  if (!entry.isValid()) return false;
  const QString text = entry.text();
  // a folder run: the line came from another script of the object, so show that script first
  const QString from = m_logFiles.value(logLine);
  if (!from.isEmpty() && from != m_shownFile && !showScript(from)) return false;
  static const QRegularExpression at(QStringLiteral("at line (\\d+), column (\\d+)"));
  const QRegularExpressionMatch m = at.match(text);
  if (m.hasMatch())
  {
    showScriptPlace(m.captured(1).toInt(), m.captured(2).toInt());
    return true;
  }
  // an RLV line: the first script line that holds the same text
  const int start = int(text.indexOf(QStringLiteral("rlv_command: ")));
  if (start < 0) return false;
  QString command = text.mid(start + 13);
  for (const QString& end : {QStringLiteral(" (refused: "), QStringLiteral("; reply on channel ")})
  {
    const int cut = int(command.indexOf(end));
    if (cut >= 0) command = command.left(cut);
  }
  if (command.isEmpty()) return false;
  const QTextDocument* script = m_scriptView->document();
  for (QTextBlock block = script->begin(); block.isValid(); block = block.next())
  {
    const int column = int(block.text().indexOf(command, 0, Qt::CaseInsensitive));
    if (column >= 0)
    {
      showScriptPlace(block.blockNumber() + 1, column + 1);
      return true;
    }
  }
  return false;
}

bool ScriptLabPanel::eventFilter(QObject* watched, QEvent* event)
{
  // AZ2: the floating window is dragged: the windows of its parts follow, so the whole of Script Lab moves.
  // A drag changes the place and keeps the size; a resize from the top or left edge changes both.
  if (QDockWidget* dock = qobject_cast<QDockWidget*>(parentWidget()); dock && watched == static_cast<QObject*>(dock))
  {
    const QEvent::Type type = event->type();
    if (type == QEvent::Move || type == QEvent::Resize || type == QEvent::Show)
    {
      const QRect now = dock->geometry();
      const bool dragged = type == QEvent::Move && dock->isFloating() && dock->isVisible() && !s_layoutRestoring &&
                           m_dockRect.isValid() && now.size() == m_dockRect.size() && now.topLeft() != m_dockRect.topLeft();
      const QPoint delta = now.topLeft() - m_dockRect.topLeft();
      m_dockRect = now;
      if (dragged) moveWindowsBy(delta);
    }
  }
  // job UX-B: the Live page changed its width (in the window or in a window of its own)
  if (watched == m_pages[LivePage] && event->type() == QEvent::Resize) updateWorkLayout();
  // a click on a log line shows its code line (job R3)
  if (m_runLog && watched == m_runLog->viewport() && event->type() == QEvent::MouseButtonRelease)
  {
    const QMouseEvent* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() == Qt::LeftButton && !m_runLog->textCursor().hasSelection())
      showLogLine(m_runLog->cursorForPosition(mouse->position().toPoint()).blockNumber());
  }
  // job A2: in "What the avatar may do" the arrow keys pick a row, and Space or Enter switches it
  // between Allowed and Blocked, so the list is one Tab stop (charter P8)
  if (m_actions && watched == m_actions && event->type() == QEvent::KeyPress)
  {
    const QKeyEvent* key = static_cast<QKeyEvent*>(event);
    QTreeWidgetItem* item = m_actions->currentItem();
    if (item && key->modifiers() == Qt::NoModifier &&
        (key->key() == Qt::Key_Space || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter))
    {
      chooseAction(item->data(0, Qt::UserRole).toString(), item->data(1, Qt::UserRole).toBool());
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void ScriptLabPanel::showScriptPlace(int line, int column)
{
  const QTextBlock block = m_scriptView->document()->findBlockByNumber(line - 1);
  if (!block.isValid()) return;
  QTextCursor cursor(block);
  cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, qBound(0, column - 1, block.length() - 1));
  m_scriptView->setTextCursor(cursor);
  m_scriptView->centerCursor();
  m_scriptView->setFocus(Qt::OtherFocusReason);
}

void ScriptLabPanel::setLiveStatus(const QString& text, int tone)
{
  m_liveStatusPlain = text;
  m_liveTone = tone;
  styleLiveStatus();
}

void ScriptLabPanel::styleLiveStatus()
{
  const bool dark = isDark(palette());
  const Tokens& t = tokens(dark);
  const int tone = m_liveTone;
  const QString& text = m_liveStatusPlain;
  // the tone's colour: success, danger, or the border token while nothing ran (the mockup's .idle)
  const QColor colour = tone == 1 ? successColour(dark) : tone == 2 ? dangerColour(dark) : QColor(QLatin1String(t.border));
  const QColor surface = Theme::color(Theme::Token::Surface, dark);
  m_liveStatusFrame->setLook(colour, Theme::mix(surface, colour, 0.10), RadiusControl, false);
  m_liveStatusFrame->setAccessibleName(text);
  const QString icon = tone == 1 ? QStringLiteral("circle-check") : tone == 2 ? QStringLiteral("circle-x") : QStringLiteral("info");
  m_liveStatusIcon->setPixmap(LucideIcons::icon(icon, tone == 0 ? mutedColour(dark) : colour, QColor(QLatin1String(t.textDisabled))).pixmap(16, 16));
  // the word before the first colon in bold and in the tone's colour, the rest in the text colour;
  // while nothing ran the whole line is muted
  QPalette p = m_liveStatus->palette();
  p.setColor(QPalette::WindowText, tone == 1 ? successColour(dark) : tone == 2 ? dangerColour(dark) : mutedColour(dark));
  m_liveStatus->setPalette(p);
  const int colon = text.indexOf(QLatin1Char(':'));
  if (tone == 0 || colon <= 0)
  {
    m_liveStatus->setText(text.toHtmlEscaped());
    return;
  }
  m_liveStatus->setText(QStringLiteral("<b>%1</b><span style=\"color:%2\">%3</span>")   // tr-ok: markup, the words are translated above
                          .arg(text.left(colon + 1).toHtmlEscaped(), QLatin1String(t.text), text.mid(colon + 1).toHtmlEscaped()));
}

bool ScriptLabPanel::showScript(const QString& file)
{
  if (!m_watcher || !m_watcher->watching() || !m_watcher->linkset() || m_watcher->result(file).isEmpty()) return false;
  m_pickedFile = file;
  m_pickedRun = m_watcher->runCount();
  refreshLive();
  return m_shownFile == file;
}

bool ScriptLabPanel::runAgain()
{
  if (!m_watcher || !m_watcher->watching() || m_shownFile.isEmpty() || m_watcher->absolutePath(m_shownFile).isEmpty()) return false;
  m_watcher->runScript(m_shownFile);   // reads the saved file again; the result comes through resultChanged
  return true;
}

QString ScriptLabPanel::logLine(const QJsonObject& entry)
{
  const QString type = entry.value("type").toString();
  QString time = QString::number(entry.value("t").toDouble(), 'f', 3) + QStringLiteral(" s  ");
  // a folder run (lane 1 job D) names the source of each line: "main (Root): " or, for an input, "Root: "
  const bool tagged = entry.contains("prim");
  // job A1: a click on a prop in the 3D view, before the touch it sends
  if (type == QLatin1String("clicked") && entry.contains("button"))   // job A2: a button of the menu box
    return time + tr("You clicked \"%1\" in the menu (channel %2).").arg(entry.value("button").toString(), fieldText(entry.value("channel")));
  if (type == QLatin1String("clicked")) return time + tr("You clicked %1.").arg(entry.value("prim").toString());
  if (tagged)
    time += entry.contains("script") ? QStringLiteral("%1 (%2): ").arg(entry.value("script").toString(), entry.value("prim").toString())
                                     : QStringLiteral("%1: ").arg(entry.value("prim").toString());
  if (type == QLatin1String("owner_say")) return time + QStringLiteral("owner_say: ") + entry.value("text").toString();
  if (type == QLatin1String("say") || type == QLatin1String("whisper") || type == QLatin1String("shout") || type == QLatin1String("region_say"))
    return time + QStringLiteral("%1 on channel %2: %3").arg(type, fieldText(entry.value("channel")), entry.value("text").toString());
  if (type == QLatin1String("state")) return time + QStringLiteral("state: ") + entry.value("name").toString();
  if (type == QLatin1String("event"))
    return time + QStringLiteral("event: %1(%2)").arg(entry.value("name").toString(), fieldText(entry.value("args")));
  if (type == QLatin1String("error") || type == QLatin1String("limit") || type == QLatin1String("unsupported"))
    return time + QStringLiteral("%1 at line %2, column %3: %4").arg(type, fieldText(entry.value("line")),
                                                                      fieldText(entry.value("column")), entry.value("message").toString());
  if (type == QLatin1String("rlv_command"))
  {
    QString line = time + QStringLiteral("rlv_command: ") + entry.value("text").toString();
    if (entry.contains("error")) line += QStringLiteral(" (refused: %1)").arg(entry.value("error").toString());
    // Anafin HUD test: a force command is accepted but not carried out in the sandbox; say so plainly (a real RLV viewer
    // sends the script no reply to a force command, so nothing is said in chat either)
    for (const QJsonValue& result : entry.value("results").toArray())
      if (result.toObject().value("result").toString() == QLatin1String("retained"))
      {
        QString command = result.toObject().value("command").toString();
        if (!command.startsWith(QLatin1Char('@'))) command.prepend(QLatin1Char('@'));
        line += QStringLiteral("; ") + tr("force command %1 was accepted but is not carried out in the Script Lab sandbox").arg(command);
      }
    for (const QJsonValue& reply : entry.value("replies").toArray())
    {
      const QJsonObject r = reply.toObject();
      line += QStringLiteral("; reply on channel %1: %2").arg(fieldText(r.value("channel")), r.value("text").toString());
      // the replies option (Anafin HUD test, gap 6): a reply that never comes, or comes later
      if (r.value("lost").toBool()) line += QStringLiteral(" ") + tr("(lost: the script never hears it)");
      else if (r.contains("delay")) line += QStringLiteral(" ") + tr("(comes after %1 s)").arg(fieldText(r.value("delay")));
    }
    return line;
  }
  // every other entry: its fields in a fixed order
  QStringList parts;
  const QStringList keys = entry.keys();
  static const QStringList sourceKeys = {QStringLiteral("script"), QStringLiteral("prim"), QStringLiteral("file"), QStringLiteral("source")};
  for (const QString& key : keys)
    if (key != QLatin1String("t") && key != QLatin1String("type") && !(tagged && sourceKeys.contains(key)))
      parts << key + QStringLiteral("=") + fieldText(entry.value(key));
  return time + type + (parts.isEmpty() ? QString() : QStringLiteral(": ") + parts.join(QStringLiteral(", ")));
}

void ScriptLabPanel::runSavedScript(const QString& path)
{
  // the editor wrote the file: the folder watch checks and runs it now, not after its pause
  if (!m_watcher || !m_watcher->watching())
  {
    m_editor->reportRun(0, 0, tr("no folder is watched."));
    return;
  }
  m_runAtSave = m_watcher->runCount();
  m_watcher->rescan();
  // the same time and size as before (saved twice in one second): run it anyway
  const QString relative = QDir(m_watcher->folder()).relativeFilePath(path);
  if (m_watcher->runCount() == m_runAtSave && !m_watcher->absolutePath(relative).isEmpty()) m_watcher->runScript(relative);
  if (m_watcher->runCount() == m_runAtSave) m_editor->reportRun(0, 0, tr("the folder watch did not find the file."));
}

void ScriptLabPanel::refreshLive()
{
  if (!m_liveStatus || !m_editor) return;
  // job U3: the steps' ticks and the word tips follow every change, also after an early return below
  const auto followUp = qScopeGuard([this]() { refreshSteps(); refreshTips(); refreshUseInScript(); });
  const bool dark = isDark(palette());
  const bool watching = m_watcher && m_watcher->watching();

  m_liveFolder->setText(watching ? QDir::toNativeSeparators(m_watcher->folder()) : QString());
  // a folder watch that just started (here or through lab_watch) brings the Live page to the front
  // (in the window: a popped-out Live page is not pulled to the front of other programs)
  if (watching && !m_wasWatching && tabIndex(LivePage) >= 0) m_tabs->setCurrentIndex(tabIndex(LivePage));
  m_wasWatching = watching;
  m_unwatch->setEnabled(watching);
  m_unwatch->setToolTip(watching ? tr("Stop running the scripts when they change")
                                 : tr("Not watching a folder. Choose one with Watch folder first."));
  const QString examples = exampleScriptsFolder();
  const bool haveExamples = !examples.isEmpty() && QFileInfo(examples).isDir();
  m_example->setEnabled(haveExamples);
  m_example->setToolTip(haveExamples ? tr("Watch the example scripts that come with the program. One runs at once.")
                                     : tr("The example scripts are not next to the program."));

  // the empty state while no folder is watched; the folder, status, script and its parts while watching
  m_liveEmpty->setVisible(!watching);
  // New folder needs a place it may write to; the root is made when missing
  m_newFolder->setToolTip(tr("Makes an empty folder for your scripts and watches it.") + QLatin1Char(' ')
                          + QDir::toNativeSeparators(scriptsRoot()));
  for (QWidget* w : QList<QWidget*>{m_liveFolderLabel, m_liveFolder, m_unwatch, m_runAgain, m_openEditor,
                                    m_problemsSection, m_logSection, m_liveRestrictionsSection, m_openFolder, m_moreExamples})
    w->setVisible(watching);
  // WP-01 C4: an example project can be removed while it is open, watched or not
  m_removeExample->setVisible(!m_projectFolder.isEmpty());
  m_liveFolderButtons->setVisible(watching || !m_projectFolder.isEmpty());
  updateWorldParts();

  // the folder as one object (lane 1 job D): the tree, and the script picked in it
  const bool linkset = watching && m_watcher->linkset();
  const QJsonObject folder = linkset ? m_watcher->folderResult() : QJsonObject();
  m_folderTree->setFolderResult(folder);
  m_treeSection->setVisible(linkset);
  m_treeSection->setCount(m_folderTree->countText());
  updatePrimProps();
  int folderScripts = 0;
  for (const QJsonValue& p : folder.value("linkset").toObject().value("prims").toArray())
    folderScripts += int(p.toObject().value("scripts").toArray().size());
  // a pick holds until the next run; then the editor follows the script whose save started it
  const bool picked = linkset && !m_pickedFile.isEmpty() && m_pickedRun == m_watcher->runCount()
                      && !m_watcher->result(m_pickedFile).isEmpty();
  if (!picked) m_pickedFile.clear();
  const QJsonObject last = !watching ? QJsonObject() : picked ? m_watcher->result(m_pickedFile) : m_watcher->lastResult();
  const QString file = last.value("file").toString();

  // the editor: it shows the script of the newest run, but never replaces unsaved edits
  // (another file waits until they are saved or undone; the same file changed on disk asks first)
  m_editor->setTargetFolder(watching ? m_watcher->folder() : QString());
  m_editor->setExamplesFolder(exampleScriptsFolder());
  QString text;
  QString shownPath;
  if (last.isEmpty())
  {
    m_shownFile.clear();
    // closed when the watch stops, or its file is gone; a file just saved and not run yet stays
    if (!watching || (!m_editor->filePath().isEmpty() && !QFileInfo::exists(m_editor->filePath()))) m_editor->closeFile();
  }
  else
  {
    m_shownFile = file;
    shownPath = m_watcher->absolutePath(file);
    QFile in(shownPath);
    if (QFileInfo(in.fileName()).size() <= LabWatcher::MAX_FILE_BYTES && in.open(QIODevice::ReadOnly))
      text = QString::fromUtf8(in.read(LabWatcher::MAX_FILE_BYTES));
    if (!shownPath.isEmpty()) m_editor->openFile(shownPath, file);
  }
  // the marks belong to the text the run used: shown only while the editor holds that file
  // and no changed-outside question is open
  const bool marksFit = !shownPath.isEmpty() && m_editor->filePath() == shownPath && !m_editor->outsideChangePending();
  const QString editorName = m_editor->fileName().isEmpty() ? file : m_editor->fileName();
  m_scriptSection->setVisible(watching || m_editor->isModified());
  m_scriptSection->setTitle(editorName.isEmpty() ? tr("Script") : tr("Script: %1").arg(editorName));
  m_scriptSection->setCount(m_editor->unsavedMark());
  m_openEditor->setEnabled(!m_shownFile.isEmpty());
  if (QTreeWidgetItem* row = m_folderTree->itemForFile(m_shownFile)) m_folderTree->setCurrentItem(row);
  // Run again needs the shown script still in the folder
  const bool canRunAgain = !m_shownFile.isEmpty() && !m_watcher->absolutePath(m_shownFile).isEmpty();
  m_runAgain->setEnabled(canRunAgain);
  m_runAgain->setToolTip(m_shownFile.isEmpty() ? tr("No script yet. Watch a folder and save a .lsl file in it first.")
                         : canRunAgain ? tr("Runs the last saved script again from the start, with a fresh clock.")
                                       : tr("The script is not in the folder any more."));
  m_openEditor->setToolTip(m_shownFile.isEmpty() ? tr("No script yet. Watch a folder and save a .lsl file in it first.")
                                                 : tr("Open the script in the program your computer uses for .lsl files"));
  // the reason as a readable line, not only in the tip (job U3): "Run again, Open in editor: <why>"
  m_runAgain->setStatusTip(canRunAgain ? QString() : m_runAgain->toolTip());
  m_openEditor->setStatusTip(m_openEditor->isEnabled() ? QString() : m_openEditor->toolTip());
  QString reasonLine;
  if (!canRunAgain && !m_openEditor->isEnabled())
    reasonLine = tr("%1, %2: %3").arg(m_runAgain->text(), m_openEditor->text(), m_runAgain->toolTip());
  else if (!canRunAgain)
    reasonLine = tr("%1: %2").arg(m_runAgain->text(), m_runAgain->toolTip());
  m_scriptButtonsReason->setText(reasonLine);
  m_scriptButtonsReason->setVisible(watching && !reasonLine.isEmpty());

  // errors and warnings, with marks in the script
  m_problems->clear();
  m_shownProblems.clear();
  QSet<QString> seen;
  int errorCount = 0;
  int warningCount = 0;
  QList<LabProblem> marks;
  const auto addProblems = [&](const QJsonArray& list, bool error)
  {
    for (const QJsonValue& value : list)
    {
      const QJsonObject p = value.toObject();
      const int line = p.value("line").toInt();
      const int column = p.value("column").toInt();
      const QString itemText = (error ? tr("Error, line %1, column %2: %3") : tr("Warning, line %1, column %2: %3"))
                                 .arg(line).arg(column).arg(p.value("message").toString());
      if (seen.contains(itemText)) continue;   // a lint warning the checker already gave
      seen.insert(itemText);
      QListWidgetItem* item = new QListWidgetItem(itemText, m_problems);
      item->setForeground(error ? dangerColour(dark) : QColor(QString::fromLatin1(tokens(dark).warning)));
      m_shownProblems << p;
      if (error) ++errorCount;
      else ++warningCount;
      marks << LabProblem{line, column, item->text(), error};
    }
  };
  addProblems(last.value("errors").toArray(), true);
  // a run that a runtime error or a limit stopped also marks its line
  const QJsonObject run = last.value("result").toObject();
  if (run.value("stopped").toBool())
  {
    const QJsonArray log = run.value("log").toArray();
    for (const QJsonValue& value : log)
    {
      const QJsonObject entry = value.toObject();
      const QString type = entry.value("type").toString();
      if (type == QLatin1String("error") || type == QLatin1String("limit") || type == QLatin1String("unsupported"))
        addProblems(QJsonArray{QJsonObject{{"line", entry.value("line")}, {"column", entry.value("column")},
                                           {"message", entry.value("message")}}}, true);
    }
  }
  // job 1 of the 6 Dec script checker list: an error Second Life shows on the debug channel (llDialog with 13 buttons)
  // is an error here too, with the line of the call
  for (const QJsonValue& value : run.value("log").toArray())
  {
    const QJsonObject entry = value.toObject();
    if (entry.value("type").toString() == QLatin1String("debug"))
      addProblems(QJsonArray{QJsonObject{{"line", entry.value("line")}, {"column", entry.value("column")},
                                         {"message", tr("Shown on the debug channel: %1").arg(entry.value("text").toString())}}}, true);
  }
  addProblems(last.value("warnings").toArray(), false);
  // a folder run: the limits and rules the folder breaks (nothing ran), and what was left out
  const auto addFolderProblems = [&](const QJsonArray& list, bool error)
  {
    for (const QJsonValue& value : list)
    {
      const QJsonObject p = value.toObject();
      const QString where = p.value("file").toString();
      const QString itemText = where.isEmpty() ? (error ? tr("Folder error: %1") : tr("Folder note: %1")).arg(p.value("message").toString())
                                               : (error ? tr("Folder error, %1: %2") : tr("Folder note, %1: %2")).arg(where, p.value("message").toString());
      QListWidgetItem* item = new QListWidgetItem(itemText, m_problems);
      item->setForeground(error ? dangerColour(dark) : QColor(QString::fromLatin1(tokens(dark).warning)));
      m_shownProblems << QJsonObject();   // no line to show
      if (error) ++errorCount;
      else ++warningCount;
    }
  };
  addFolderProblems(folder.value("linkset").toObject().value("problems").toArray(), true);
  addFolderProblems(folder.value("linkset").toObject().value("notes").toArray(), false);
  // the static warnings (lsl_lint) of a script that compiled: valid LSL that is most likely a mistake
  // (an SLua file's check already holds the SLua lint: WP-20 part 2)
  if (last.value("valid").toBool() && !text.isEmpty() && !(m_watcher && m_watcher->sluaFiles() && lsl::Slua::isSluaFileName(shownPath)))
    addProblems(lintWarnings(text), false);
  if (marksFit || shownPath.isEmpty()) m_editor->codeEdit()->setProblems(marksFit ? marks : QList<LabProblem>());
  // the run after the editor's Save: "Saved and run 15:30. 0 errors."
  if (m_editor->waitingForRun() && marksFit && last.value("run").toInt() > m_runAtSave)
  {
    QString notRun = last.value("read_error").toString();
    // a folder that did not run because of this script's own errors: the errors say it
    if (notRun.isEmpty() && last.contains("not_run") && last.value("errors").toArray().isEmpty()) notRun = last.value("not_run").toString();
    m_editor->reportRun(errorCount, warningCount, notRun);
  }
  QStringList problemCount;
  if (errorCount) problemCount << (errorCount == 1 ? tr("1 error") : tr("%1 errors").arg(errorCount));
  if (warningCount) problemCount << (warningCount == 1 ? tr("1 warning") : tr("%1 warnings").arg(warningCount));
  m_problemsSection->setCount(problemCount.isEmpty() ? tr("none") : problemCount.join(QStringLiteral(", ")));

  // the event log of the run
  QStringList lines;
  m_logFiles.clear();
  const QJsonArray runLog = run.value("log").toArray();
  for (const QJsonValue& value : runLog)
  {
    QJsonObject entry = value.toObject();
    // with one script in the folder every line has the same source, so it is not repeated on each line
    if (folderScripts <= 1) entry.remove(QStringLiteral("prim"));
    lines << logLine(entry);
    m_logFiles << entry.value("file").toString();
  }
  if (run.value("log_truncated").toBool()) lines << tr("(the log was cut here: the run wrote more than it keeps)");
  const QString logText = lines.join(QLatin1Char('\n'));
  if (m_runLog->toPlainText() != logText) m_runLog->setPlainText(logText);
  if (last.isEmpty()) m_logSection->setCount(tr("none"));
  else if (!last.contains("result")) m_logSection->setCount(tr("not run"));
  else m_logSection->setCount(runLog.size() == 1 ? tr("1 line") : tr("%1 lines").arg(runLog.size()));
  refreshChannelMap(linkset ? folder : QJsonObject());
  refreshImprove();

  // the status line, a word first; with no folder the empty state says what to do
  m_liveStatus->setVisible(watching || !m_refusal.isEmpty());
  m_liveStatusFrame->setVisible(watching || !m_refusal.isEmpty());
  if (!m_refusal.isEmpty()) { setLiveStatus(m_refusal, 2); return; }
  if (!watching)
  {
    setLiveStatus(tr("No folder is watched. Choose the folder with your .lsl scripts: each time you save one, it is checked and run again here."), 0);
    return;
  }
  if (last.isEmpty())
  {
    setLiveStatus(m_watcher->scripts().isEmpty()
                    ? tr("Watching. No .lsl file in this folder yet: save one here and it runs at once.")
                    : tr("Watching %n script(s). Save one to run it.", nullptr, int(m_watcher->scripts().size())), 0);
    return;
  }
  const int runNumber = last.value("run").toInt();
  // a folder of several scripts is named as the object; a folder of one script by its file, as before
  const QString objectName = folder.value("linkset").toObject().value("object").toString();
  const QString subject = linkset && folderScripts > 1 ? tr("the object %1").arg(objectName) : file;
  if (last.contains("read_error"))
  {
    setLiveStatus(tr("Error: %1 was not run (run %2). %3").arg(file).arg(runNumber).arg(last.value("read_error").toString()), 2);
    return;
  }
  const int errors = last.value("errors").toArray().size();
  if (errors > 0)
  {
    setLiveStatus(tr("Error: %1 has %n error(s) and was not run (run %2). Fix the line shown below and save.", nullptr, errors)
                    .arg(file).arg(runNumber), 2);
    return;
  }
  if (linkset && !folder.value("ok").toBool())
  {
    // the shown script is fine, but the folder did not run: a limit, or another script that does not compile
    const int limits = int(folder.value("linkset").toObject().value("problems").toArray().size());
    QStringList broken;
    for (const QJsonValue& v : folder.value("check").toObject().value("scripts").toArray())
      if (!v.toObject().value("valid").toBool()) broken << v.toObject().value("file").toString();
    if (limits > 0)
      setLiveStatus(tr("Error: the object %1 was not run (run %2): it breaks %n limit(s) or rule(s), listed under Errors and warnings.", nullptr, limits)
                      .arg(objectName).arg(runNumber), 2);
    else if (!broken.isEmpty())
      setLiveStatus(tr("Error: the object %1 was not run (run %2): %3 does not compile. Pick it in the tree to see why.")
                      .arg(objectName).arg(runNumber).arg(broken.join(QStringLiteral(", "))), 2);
    else
      setLiveStatus(tr("Error: the object %1 was not run (run %2). %3").arg(objectName).arg(runNumber).arg(folder.value("error").toString()), 2);
    return;
  }
  QString rlvText;
  const QJsonArray held = run.value("rlv").toObject().value("state").toObject().value("restrictions").toArray();
  // only for a script that sent RLV lines (or left restrictions held)
  if (run.value("rlv").toObject().value("lines").toInt() > 0 || !held.isEmpty())
  {
    QStringList names;
    for (const QJsonValue& r : held)
    {
      const QJsonObject o = r.toObject();
      names << (o.value("option").toString().isEmpty() ? o.value("behaviour").toString()
                                                       : o.value("behaviour").toString() + QLatin1Char(':') + o.value("option").toString());
    }
    rlvText = names.isEmpty() ? tr(" No RLV restrictions at the end.") : tr(" RLV restrictions at the end: %1.").arg(names.join(QStringLiteral(", ")));
  }
  if (run.value("stopped").toBool())
  {
    setLiveStatus(tr("Error: %1 ran and was stopped (run %2): %3").arg(subject).arg(runNumber).arg(run.value("stop_reason").toString()) + rlvText, 2);
    return;
  }
  // job 1 of the 6 Dec script checker list: errors on the debug channel are script errors in Second Life, so not OK
  int debugErrors = 0;
  for (const QJsonValue& value : run.value("log").toArray())
    if (value.toObject().value("type").toString() == QLatin1String("debug")) ++debugErrors;
  if (debugErrors > 0)
  {
    setLiveStatus(tr("Error: %1 ran, but showed %n script error(s) on the debug channel (run %2). Second Life shows them too; see the list below.", nullptr, debugErrors)
                    .arg(subject).arg(runNumber) + rlvText, 2);
    return;
  }
  setLiveStatus(tr("OK: %1 ran without errors (run %2), %n log line(s).", nullptr, int(run.value("log").toArray().size()))
                  .arg(subject).arg(runNumber) + rlvText, 1);
}
