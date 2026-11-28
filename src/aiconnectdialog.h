/*
 * PinglyMotion - "Connect an AI" (issue 7)
 *
 * Opens from the AI Assistant button in the status bar: the first time it is
 * clicked (no AI has ever connected), and from "Connect another AI..." in its
 * menu. It asks "Which AI do you use?" (Claude, ChatGPT, Other); each choice
 * shows only its own steps:
 *
 *  - Claude: install PinglyMotion.mcpb in the Claude app. "Show the file"
 *    opens the mcp folder with the file selected; a link to Anthropic's help.
 *  - ChatGPT (not yet tested): "Connect ChatGPT" adds PinglyMotion to the
 *    config.toml that the ChatGPT desktop app reads (src/aiassistant.*,
 *    CodexConfig), says whether Node is installed; a link to OpenAI's page.
 *  - Other (not tested by us): the command and file, "Copy the command",
 *    "Show the file", and where to tell us what worked.
 *
 * Under the steps: "How it's kept safe", "What an AI can see and do" and
 * "Folders an AI may read scripts from" (WP-03): the PinglyMotion folder
 * (always first, cannot be removed) and the folders the user added with
 * "Add folder..."; "Remove" takes one off. Only the user changes this list,
 * here; it is saved at once (AiAssistant::setReadFolders) and
 * readFoldersChanged() hands it to the control commands. The list shows each
 * folder's name; its whole path is only in the item's tooltip. At the bottom, outside the scroll
 * area (src/dialogfit.*): "Turn on AI Assistant" and "Close". The dialog
 * never turns anything on by itself and never shows a path of the user's
 * account: files are named, and shown in the file manager or copied.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef AICONNECTDIALOG_H
#define AICONNECTDIALOG_H

#include <QDialog>
#include <QStringList>

#include <functional>

class QLabel;
class QListWidget;
class QPushButton;
class QRadioButton;
class QStackedWidget;

class AiConnectDialog : public QDialog
{
  Q_OBJECT

  public:
    enum Page { Choose, Claude, ChatGpt, Other };

    // running: the AI Assistant is on already (then the turn-on button says so and is greyed)
    explicit AiConnectDialog(bool running, QWidget* parent = nullptr);

    Page page() const;
    void showPage(Page page);
    void setRunning(bool running);

    // the texts of the plain-text guides, also in mcp/README.txt
    static QString nodeStatusText(bool installed);

    // the folders the user added (not the PinglyMotion folder), as shown in the list
    QStringList readFolders() const;
    // tests only: what "Add folder..." asks instead of the folder dialog (empty function: the real dialog)
    static void setFolderPickerForTests(const std::function<QString()>& picker);

  signals:
    void turnOnRequested();
    // the user added or removed a folder; the list is saved already
    void readFoldersChanged(const QStringList& folders);

  private:
    QWidget* makeClaudePage();
    QWidget* makeChatGptPage();
    QWidget* makeOtherPage();
    void connectChatGpt();
    void showMcpFile(const QString& file, QLabel* message);
    QWidget* makeReadFolders();
    void fillReadFolders(const QStringList& folders);
    void addReadFolder();
    void removeReadFolder();
    void updateRemoveButton();

    QStackedWidget* m_pages;
    QRadioButton* m_claudeRadio;
    QRadioButton* m_chatGptRadio;
    QRadioButton* m_otherRadio;
    QPushButton* m_turnOn;
    QLabel* m_chatGptResult;
    QLabel* m_claudeMessage;
    QLabel* m_otherMessage;
    QListWidget* m_readFolderList;
    QPushButton* m_removeReadFolder;
};

#endif
