/*
 * PinglyMotion - the Setup dialog (docs/UX_DECISIONS.md, section 6c;
 * docs/mockup/index.html, #dlgSetup), UX phase 1d
 *
 * Beginner or experienced, mouse and keys habit, theme, text size, hints
 * and the language in one dialog, reachable from the gear button in the top bar, View > Setup
 * and Help > Setup, so the welcome choices can be found and changed at any
 * time. Every choice applies at once and is remembered (src/usersettings.*);
 * nothing here moves the panels. The dialog only shows and changes the
 * settings; PinglyMotionWindow does the actual work (theme, text size,
 * hints switch, status messages) through the same code path as its own
 * menu actions, so the two stay in sync.
 *
 * "Show all mouse and keys" opens the Camera and keys dialog
 * (src/camerakeysdialog.*); Help > Keys and mouse opens the general keys and
 * mouse page (src/keysmousedialog.*) on its own.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef SETUPDIALOG_H
#define SETUPDIALOG_H

#include <QCoreApplication>
#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;

namespace SetupText
{
  inline constexpr const char* title = QT_TRANSLATE_NOOP("SetupDialog", "Setup");
  inline constexpr const char* intro = QT_TRANSLATE_NOOP("SetupDialog",
    "Change these any time. PinglyMotion remembers them. Nothing here moves the panels.");
  inline constexpr const char* experienceLabel = QT_TRANSLATE_NOOP("SetupDialog", "Have you made animations before?");
  inline constexpr const char* beginnerChoice = QT_TRANSLATE_NOOP("SetupDialog", "New to animation (Beginner mode)");
  inline constexpr const char* expertChoice = QT_TRANSLATE_NOOP("SetupDialog", "Experienced (Expert mode)");
  inline constexpr const char* experienceCaption = QT_TRANSLATE_NOOP("SetupDialog",
    "Expert mode shows more controls (curves, Paste mirrored). Beginner mode keeps the screen calm.");
  inline constexpr const char* cameraLabel = QT_TRANSLATE_NOOP("SetupDialog", "Mouse and keys like");
  inline constexpr const char* showAllKeys = QT_TRANSLATE_NOOP("SetupDialog", "Show all mouse and keys");
  inline constexpr const char* themeLabel = QT_TRANSLATE_NOOP("SetupDialog", "Theme");
  inline constexpr const char* darkChoice = QT_TRANSLATE_NOOP("SetupDialog", "Dark");
  inline constexpr const char* lightChoice = QT_TRANSLATE_NOOP("SetupDialog", "Light");
  inline constexpr const char* textSizeLabel = QT_TRANSLATE_NOOP("SetupDialog", "Text size");
  inline constexpr const char* guidanceLabel = QT_TRANSLATE_NOOP("SetupDialog", "Guidance");
  inline constexpr const char* hintsChoice = QT_TRANSLATE_NOOP("SetupDialog", "Show hints, tips and the next-step line");
  inline constexpr const char* welcomeAgain = QT_TRANSLATE_NOOP("SetupDialog", "Show the welcome card again");
  // Script Lab editor (lane 1, jobs F2 and F3)
  inline constexpr const char* scriptEditorLabel = QT_TRANSLATE_NOOP("SetupDialog", "Script editor");
  inline constexpr const char* suggestOnRequestChoice = QT_TRANSLATE_NOOP("SetupDialog", "Show suggestions only when I press Ctrl+Space");
  inline constexpr const char* suggestOnRequestTip = QT_TRANSLATE_NOOP("SetupDialog",
    "Off: suggestions come up while you type. Enter never picks one by itself.");
  inline constexpr const char* luaSwitchChoice = QT_TRANSLATE_NOOP("SetupDialog", "Lua (trial): show the language choice in the editor");
  inline constexpr const char* luaSwitchTip = QT_TRANSLATE_NOOP("SetupDialog",
    "Lua is a trial. With this on, SLua script files (.luau, .slua) in the watched folder are checked and run.");
  // Connections (docs/UX_DECISIONS.md 6h): the same two switches as the status bar. The state line
  // under each one is the status bar's own text (ControlIndicator::text, AuroraIndicator::text).
  inline constexpr const char* connectionsLabel = QT_TRANSLATE_NOOP("SetupDialog", "Connections");
  inline constexpr const char* aiAssistantChoice = QT_TRANSLATE_NOOP("SetupDialog", "AI Assistant");
  inline constexpr const char* auroraChoice = QT_TRANSLATE_NOOP("SetupDialog", "Live link to Aurora");
  // WP-32: where the live pose shows in Aurora; the line under it is the window's state text
  inline constexpr const char* auroraTargetLabel = QT_TRANSLATE_NOOP("SetupDialog", "Show the pose on");
  inline constexpr const char* auroraTargetAvatar = QT_TRANSLATE_NOOP("SetupDialog", "My avatar");
  inline constexpr const char* auroraTargetAnimesh = QT_TRANSLATE_NOOP("SetupDialog", "Selected Animesh");
  inline constexpr const char* auroraTargetAvatarTip = QT_TRANSLATE_NOOP("SetupDialog",
    "The live pose shows on your own avatar in Aurora.");
  inline constexpr const char* auroraTargetAnimeshTip = QT_TRANSLATE_NOOP("SetupDialog",
    "The live pose shows on one of your own Animesh objects (a pet, a creature, an NPC): the one Aurora's Poser has open. Only you see it.");
  inline constexpr const char* doneButton = QT_TRANSLATE_NOOP("SetupDialog", "Done");
  // Language (docs/TRANSLATION.md): "system" first, then English, then every language with a file
  inline constexpr const char* languageLabel = QT_TRANSLATE_NOOP("SetupDialog", "Language");
  inline constexpr const char* languageSystem = QT_TRANSLATE_NOOP("SetupDialog", "Same as this computer");
  inline constexpr const char* languageTip = QT_TRANSLATE_NOOP("SetupDialog",
    "The language of menus, buttons and help. The translations are first drafts and can have mistakes.");
  inline constexpr const char* languageCaption = QT_TRANSLATE_NOOP("SetupDialog",
    "A new language is used the next time PinglyMotion starts.");

  // the five text size choices (docs/UX_DECISIONS.md, section 8: 100 to 200, steps of 25)
  inline constexpr int sizes[] = {100, 125, 150, 175, 200};
}

class SetupDialog : public QDialog
{
  Q_OBJECT

  public:
    explicit SetupDialog(QWidget* parent = nullptr);

    // read back for tests: the controls show what UserSettings held when the dialog opened
    bool expertChecked() const;
    QString cameraHabitChecked() const;
    bool darkChecked() const;
    int textSizeChecked() const;
    bool hintsChecked() const;
    bool suggestOnRequestChecked() const;
    bool luaSwitchChecked() const;
    QCheckBox* suggestOnRequestBox() const { return m_suggestOnRequestCheck; }
    QCheckBox* luaSwitchBox() const { return m_luaSwitchCheck; }
    QPushButton* welcomeButton() const { return m_welcomeButton; }

    // Connections: the dialog opens with both off and shows what the window tells it (the real
    // state of the AI Assistant and the Aurora link). Setting the state never sends a request.
    void setAiAssistant(bool running, const QString& statusText);
    void setAuroraLink(bool enabled, const QString& statusText);
    bool aiAssistantChecked() const;
    bool auroraLinkChecked() const;
    QCheckBox* aiAssistantBox() const { return m_aiCheck; }
    QCheckBox* auroraLinkBox() const { return m_auroraCheck; }

    // Language: the setting's value of the chosen entry ("system", "en", "ja", ...)
    QString languageChecked() const;
    QComboBox* languageBox() const { return m_languageCombo; }
    QString aiAssistantStatus() const;
    QString auroraLinkStatus() const;

    // WP-32: where the live pose shows, and the state line under the choice
    void setAuroraTarget(bool animesh, const QString& statusText);
    bool auroraTargetAnimeshChecked() const;
    QRadioButton* auroraTargetAvatarRadio() const { return m_auroraAvatarRadio; }
    QRadioButton* auroraTargetAnimeshRadio() const { return m_auroraAnimeshRadio; }
    QString auroraTargetStatus() const;

  signals:
    // the user changed a choice; PinglyMotionWindow stores it and applies it (same path as its
    // own menu actions, so the window and the dialog never disagree)
    void expertModeRequested(bool expert);
    void cameraHabitRequested(const QString& habit);
    void darkThemeRequested(bool dark);
    void textSizeRequested(int percent);
    void hintsRequested(bool on);
    // Script Lab editor: suggestions only with Ctrl+Space; the Lua switch (job F3)
    void suggestOnRequestRequested(bool on);
    void luaSwitchRequested(bool on);
    void showCameraKeysRequested();
    // Connections: the user clicked a switch. The window calls the code the status bar switches
    // use (setRemoteControl, the Aurora action) and then shows the real state again.
    void aiAssistantRequested(bool on);
    void auroraLinkRequested(bool on);
    // WP-32: the user chose where the live pose shows (true: the selected Animesh)
    void auroraTargetRequested(bool animesh);
    // Language: the user picked another entry; the window stores it, the next start uses it
    void languageRequested(const QString& code);
    // "Show the welcome card again": the window closes Setup and shows the card (UX phase 6a)
    void welcomeRequested();

  private:
    QRadioButton* m_beginnerRadio;
    QRadioButton* m_expertRadio;
    QList<QRadioButton*> m_cameraRadios;
    QRadioButton* m_darkRadio;
    QRadioButton* m_lightRadio;
    QList<QRadioButton*> m_textSizeRadios;
    QCheckBox* m_hintsCheck;
    QCheckBox* m_suggestOnRequestCheck = nullptr;
    QCheckBox* m_luaSwitchCheck = nullptr;
    QPushButton* m_welcomeButton = nullptr;
    QCheckBox* m_aiCheck = nullptr;
    QCheckBox* m_auroraCheck = nullptr;
    QLabel* m_aiStatus = nullptr;
    QLabel* m_auroraStatus = nullptr;
    QRadioButton* m_auroraAvatarRadio = nullptr;
    QRadioButton* m_auroraAnimeshRadio = nullptr;
    QLabel* m_auroraTargetStatus = nullptr;
    QComboBox* m_languageCombo = nullptr;
};

#endif
