/*
 * PinglyMotion - the Setup dialog (see setupdialog.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "setupdialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "camerahabitspec.h"
#include "dialogfit.h"
#include "lucideicons.h"
#include "theme.h"
#include "translation.h"
#include "usersettings.h"

namespace
{
  QString tr2(const char* text) { return QCoreApplication::translate("SetupDialog", text); }

  QLabel* sectionLabel(QWidget* parent, const QString& text)
  {
    QLabel* label = new QLabel(text, parent);
    QFont font = label->font();
    font.setWeight(QFont::DemiBold);
    label->setFont(font);
    return label;
  }

  QLabel* captionLabel(QWidget* parent, const QString& text)
  {
    QLabel* label = new QLabel(text, parent);
    label->setWordWrap(true);
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, Theme::color(Theme::Token::TextMuted));
    label->setPalette(palette);
    return label;
  }
}

SetupDialog::SetupDialog(QWidget* parent) :
  QDialog(parent),
  m_beginnerRadio(nullptr), m_expertRadio(nullptr), m_darkRadio(nullptr), m_lightRadio(nullptr), m_hintsCheck(nullptr)
{
  setObjectName(QStringLiteral("setupDialog"));
  setWindowTitle(tr2(SetupText::title));
  setWindowIcon(LucideIcons::icon(QStringLiteral("settings"), Theme::color(Theme::Token::Text), Theme::color(Theme::Token::TextDisabled)));

  QVBoxLayout* outer = DialogFit::contentLayout(this);
  outer->setSpacing(Theme::Size::spacingL);

  QHBoxLayout* header = new QHBoxLayout();
  QLabel* icon = new QLabel(this);
  icon->setPixmap(LucideIcons::icon(QStringLiteral("settings"), Theme::color(Theme::Token::Text),
                                     Theme::color(Theme::Token::TextDisabled)).pixmap(24, 24));
  header->addWidget(icon);
  QLabel* title = new QLabel(tr2(SetupText::title), this);
  QFont titleFont = title->font();
  titleFont.setBold(true);
  titleFont.setPointSizeF(titleFont.pointSizeF() * 1.3);
  title->setFont(titleFont);
  header->addWidget(title);
  header->addStretch(1);
  outer->addLayout(header);

  outer->addWidget(captionLabel(this, tr2(SetupText::intro)));

  // Have you made animations before? New to animation (Beginner mode) / Experienced (Expert mode)
  outer->addWidget(sectionLabel(this, tr2(SetupText::experienceLabel)));
  QHBoxLayout* experienceRow = new QHBoxLayout();
  QButtonGroup* experienceGroup = new QButtonGroup(this);
  m_beginnerRadio = new QRadioButton(tr2(SetupText::beginnerChoice), this);
  m_beginnerRadio->setToolTip(tr("Fewer buttons and more help. Good for your first animations."));
  m_expertRadio = new QRadioButton(tr2(SetupText::expertChoice), this);
  m_expertRadio->setToolTip(tr("All tools at once, such as curves and the finger grid."));
  experienceGroup->addButton(m_beginnerRadio);
  experienceGroup->addButton(m_expertRadio);
  experienceRow->addWidget(m_beginnerRadio);
  experienceRow->addWidget(m_expertRadio);
  experienceRow->addStretch(1);
  outer->addLayout(experienceRow);
  outer->addWidget(captionLabel(this, tr2(SetupText::experienceCaption)));
  m_expertRadio->setChecked(UserSettings::expertMode());
  m_beginnerRadio->setChecked(!UserSettings::expertMode());
  connect(m_expertRadio, &QRadioButton::toggled, this, [this](bool on) { if (on) emit expertModeRequested(true); });
  connect(m_beginnerRadio, &QRadioButton::toggled, this, [this](bool on) { if (on) emit expertModeRequested(false); });

  // Mouse and keys like: PinglyMotion, Maya, Blender, Second Life
  outer->addWidget(sectionLabel(this, tr2(SetupText::cameraLabel)));
  QVBoxLayout* cameraColumn = new QVBoxLayout();
  QButtonGroup* cameraGroup = new QButtonGroup(this);
  const QString habit = UserSettings::cameraHabit();
  for (const CameraHabitSpec::Habit* candidate : CameraHabitSpec::all)
  {
    QRadioButton* radio = new QRadioButton(CameraHabitSpec::name(*candidate), this);
    radio->setToolTip(CameraHabitSpec::choiceTipFor(*candidate));
    radio->setChecked(QLatin1String(candidate->id) == habit);
    const QString id = QLatin1String(candidate->id);
    connect(radio, &QRadioButton::toggled, this, [this, id](bool on) { if (on) emit cameraHabitRequested(id); });
    cameraGroup->addButton(radio);
    cameraColumn->addWidget(radio);
    m_cameraRadios.append(radio);
  }
  outer->addLayout(cameraColumn);
  QPushButton* showKeys = new QPushButton(tr2(SetupText::showAllKeys), this);
  showKeys->setToolTip(tr("Show a list of every mouse move and key for the camera."));
  showKeys->setIcon(LucideIcons::icon(QStringLiteral("keyboard"), Theme::color(Theme::Token::Text), Theme::color(Theme::Token::TextDisabled)));
  connect(showKeys, &QPushButton::clicked, this, [this]() { emit showCameraKeysRequested(); });
  outer->addWidget(showKeys, 0, Qt::AlignLeft);

  // Theme: Dark / Light
  outer->addWidget(sectionLabel(this, tr2(SetupText::themeLabel)));
  QHBoxLayout* themeRow = new QHBoxLayout();
  QButtonGroup* themeGroup = new QButtonGroup(this);
  m_darkRadio = new QRadioButton(tr2(SetupText::darkChoice), this);
  m_darkRadio->setToolTip(tr("Light text on a dark background."));
  m_darkRadio->setIcon(LucideIcons::icon(QStringLiteral("moon"), Theme::color(Theme::Token::Text), Theme::color(Theme::Token::TextDisabled)));
  m_lightRadio = new QRadioButton(tr2(SetupText::lightChoice), this);
  m_lightRadio->setToolTip(tr("Dark text on a light background."));
  m_lightRadio->setIcon(LucideIcons::icon(QStringLiteral("sun"), Theme::color(Theme::Token::Text), Theme::color(Theme::Token::TextDisabled)));
  themeGroup->addButton(m_darkRadio);
  themeGroup->addButton(m_lightRadio);
  themeRow->addWidget(m_darkRadio);
  themeRow->addWidget(m_lightRadio);
  themeRow->addStretch(1);
  outer->addLayout(themeRow);
  m_darkRadio->setChecked(UserSettings::darkTheme());
  m_lightRadio->setChecked(!UserSettings::darkTheme());
  connect(m_darkRadio, &QRadioButton::toggled, this, [this](bool on) { if (on) emit darkThemeRequested(true); });
  connect(m_lightRadio, &QRadioButton::toggled, this, [this](bool on) { if (on) emit darkThemeRequested(false); });

  // Text size: 100% to 200%, steps of 25 (docs/UX_DECISIONS.md, section 8)
  outer->addWidget(sectionLabel(this, tr2(SetupText::textSizeLabel)));
  QHBoxLayout* sizeRow = new QHBoxLayout();
  QButtonGroup* sizeGroup = new QButtonGroup(this);
  const int currentSize = UserSettings::textSizePercent();
  for (int percent : SetupText::sizes)
  {
    QRadioButton* radio = new QRadioButton(QStringLiteral("%1%").arg(percent), this);
    radio->setToolTip(tr("Make all text in PinglyMotion this big. 100% is the normal size."));
    radio->setChecked(percent == currentSize);
    connect(radio, &QRadioButton::toggled, this, [this, percent](bool on) { if (on) emit textSizeRequested(percent); });
    sizeGroup->addButton(radio);
    sizeRow->addWidget(radio);
    m_textSizeRadios.append(radio);
  }
  sizeRow->addStretch(1);
  outer->addLayout(sizeRow);

  // Guidance: show hints, tips and the next-step line (the same setting as Help > Show hints
  // and the status bar's Tips switch)
  outer->addWidget(sectionLabel(this, tr2(SetupText::guidanceLabel)));
  m_hintsCheck = new QCheckBox(tr2(SetupText::hintsChoice), this);
  m_hintsCheck->setToolTip(tr("Short help cards and a line that says what to do next."));
  m_hintsCheck->setChecked(UserSettings::tipsOn());
  connect(m_hintsCheck, &QCheckBox::toggled, this, [this](bool on) { emit hintsRequested(on); });
  outer->addWidget(m_hintsCheck, 0, Qt::AlignLeft);
  m_welcomeButton = new QPushButton(tr2(SetupText::welcomeAgain), this);
  m_welcomeButton->setObjectName(QStringLiteral("setupWelcomeButton"));
  m_welcomeButton->setToolTip(tr("Open the first welcome card again, with its start choices."));
  m_welcomeButton->setIcon(LucideIcons::icon(QStringLiteral("lightbulb"), Theme::color(Theme::Token::Text), Theme::color(Theme::Token::TextDisabled)));
  connect(m_welcomeButton, &QPushButton::clicked, this, [this]() { emit welcomeRequested(); });
  outer->addWidget(m_welcomeButton, 0, Qt::AlignLeft);

  // Script editor (lane 1, jobs F2 and F3): added after everything else, so nothing above moves
  // (charter P12); both apply at once and are remembered
  outer->addWidget(sectionLabel(this, tr2(SetupText::scriptEditorLabel)));
  m_suggestOnRequestCheck = new QCheckBox(tr2(SetupText::suggestOnRequestChoice), this);
  m_suggestOnRequestCheck->setObjectName(QStringLiteral("setupSuggestOnRequest"));
  m_suggestOnRequestCheck->setToolTip(tr2(SetupText::suggestOnRequestTip));
  m_suggestOnRequestCheck->setChecked(UserSettings::suggestOnRequestOnly());
  connect(m_suggestOnRequestCheck, &QCheckBox::toggled, this, [this](bool on) { emit suggestOnRequestRequested(on); });
  outer->addWidget(m_suggestOnRequestCheck, 0, Qt::AlignLeft);
  m_luaSwitchCheck = new QCheckBox(tr2(SetupText::luaSwitchChoice), this);
  m_luaSwitchCheck->setObjectName(QStringLiteral("setupLuaSwitch"));
  m_luaSwitchCheck->setToolTip(tr2(SetupText::luaSwitchTip));
  m_luaSwitchCheck->setChecked(UserSettings::luaSwitch());
  connect(m_luaSwitchCheck, &QCheckBox::toggled, this, [this](bool on) { emit luaSwitchRequested(on); });
  outer->addWidget(m_luaSwitchCheck, 0, Qt::AlignLeft);

  // Connections (docs/UX_DECISIONS.md 6h): added last, so nothing above moves (charter P12). Both
  // start unchecked and the window sets the real state; a click only sends a request.
  outer->addWidget(sectionLabel(this, tr2(SetupText::connectionsLabel)));
  m_aiCheck = new QCheckBox(tr2(SetupText::aiAssistantChoice), this);
  m_aiCheck->setObjectName(QStringLiteral("setupAiAssistant"));
  m_aiCheck->setToolTip(tr("Let an AI app on this PC pose and play the animation."));
  connect(m_aiCheck, &QCheckBox::clicked, this, [this](bool on) { emit aiAssistantRequested(on); });
  outer->addWidget(m_aiCheck, 0, Qt::AlignLeft);
  m_aiStatus = captionLabel(this, QString());
  m_aiStatus->setObjectName(QStringLiteral("setupAiAssistantStatus"));
  outer->addWidget(m_aiStatus);
  m_auroraCheck = new QCheckBox(tr2(SetupText::auroraChoice), this);
  m_auroraCheck->setObjectName(QStringLiteral("setupAuroraLink"));
  m_auroraCheck->setToolTip(tr("Show the pose on your avatar in Aurora, a viewer for Second Life."));
  connect(m_auroraCheck, &QCheckBox::clicked, this, [this](bool on) { emit auroraLinkRequested(on); });
  outer->addWidget(m_auroraCheck, 0, Qt::AlignLeft);
  m_auroraStatus = captionLabel(this, QString());
  m_auroraStatus->setObjectName(QStringLiteral("setupAuroraLinkStatus"));
  outer->addWidget(m_auroraStatus);
  // WP-32: where the live pose shows. The choice lasts until PinglyMotion closes; the window
  // sets the real choice and its state, and a click only sends a request
  QHBoxLayout* targetRow = new QHBoxLayout();
  QLabel* targetLabel = new QLabel(tr2(SetupText::auroraTargetLabel), this);
  targetRow->addWidget(targetLabel);
  QButtonGroup* targetGroup = new QButtonGroup(this);
  m_auroraAvatarRadio = new QRadioButton(tr2(SetupText::auroraTargetAvatar), this);
  m_auroraAvatarRadio->setObjectName(QStringLiteral("setupAuroraTargetAvatar"));
  m_auroraAvatarRadio->setToolTip(tr2(SetupText::auroraTargetAvatarTip));
  m_auroraAvatarRadio->setChecked(true);
  m_auroraAnimeshRadio = new QRadioButton(tr2(SetupText::auroraTargetAnimesh), this);
  m_auroraAnimeshRadio->setObjectName(QStringLiteral("setupAuroraTargetAnimesh"));
  m_auroraAnimeshRadio->setToolTip(tr2(SetupText::auroraTargetAnimeshTip));
  for (QRadioButton* radio : {m_auroraAvatarRadio, m_auroraAnimeshRadio})
  {
    targetGroup->addButton(radio);
    targetRow->addWidget(radio);
  }
  connect(m_auroraAvatarRadio, &QRadioButton::clicked, this, [this]() { emit auroraTargetRequested(false); });
  connect(m_auroraAnimeshRadio, &QRadioButton::clicked, this, [this]() { emit auroraTargetRequested(true); });
  targetRow->addStretch(1);
  outer->addLayout(targetRow);
  m_auroraTargetStatus = captionLabel(this, QString());
  m_auroraTargetStatus->setObjectName(QStringLiteral("setupAuroraTargetStatus"));
  outer->addWidget(m_auroraTargetStatus);
  m_auroraTargetStatus->setVisible(false);

  // Language (docs/TRANSLATION.md): added last, so nothing above moves (charter P12). Each language
  // is written in its own name, so a user who cannot read the current one still finds theirs.
  outer->addWidget(sectionLabel(this, tr2(SetupText::languageLabel)));
  m_languageCombo = new QComboBox(this);
  m_languageCombo->setObjectName(QStringLiteral("setupLanguage"));
  m_languageCombo->setAccessibleName(tr2(SetupText::languageLabel));
  m_languageCombo->setToolTip(tr2(SetupText::languageTip));
  m_languageCombo->addItem(tr2(SetupText::languageSystem), QStringLiteral("system"));
  m_languageCombo->addItem(QStringLiteral("English"), QStringLiteral("en"));   // tr-ok: a language in its own name
  for (const Translation::Language& language : Translation::available())
    m_languageCombo->addItem(language.name, language.code);
  const int current = m_languageCombo->findData(UserSettings::language());
  m_languageCombo->setCurrentIndex(current < 0 ? 0 : current);
  connect(m_languageCombo, &QComboBox::currentIndexChanged, this, [this](int index)
  {
    emit languageRequested(m_languageCombo->itemData(index).toString());
  });
  outer->addWidget(m_languageCombo, 0, Qt::AlignLeft);
  QLabel* languageCaption = captionLabel(this, tr2(SetupText::languageCaption));
  languageCaption->setObjectName(QStringLiteral("setupLanguageCaption"));
  outer->addWidget(languageCaption);

  QHBoxLayout* actions = new QHBoxLayout();
  actions->addStretch(1);
  QPushButton* done = new QPushButton(tr2(SetupText::doneButton), this);
  done->setDefault(true);
  connect(done, &QPushButton::clicked, this, &QDialog::accept);
  actions->addWidget(done);
  DialogFit::finish(this, actions);
}

bool SetupDialog::expertChecked() const { return m_expertRadio && m_expertRadio->isChecked(); }

QString SetupDialog::cameraHabitChecked() const
{
  for (int i = 0; i < m_cameraRadios.size(); ++i)
    if (m_cameraRadios.at(i)->isChecked()) return QLatin1String(CameraHabitSpec::all[i]->id);
  return QStringLiteral("pinglymotion");
}

bool SetupDialog::darkChecked() const { return m_darkRadio && m_darkRadio->isChecked(); }

int SetupDialog::textSizeChecked() const
{
  for (int i = 0; i < m_textSizeRadios.size(); ++i)
    if (m_textSizeRadios.at(i)->isChecked()) return SetupText::sizes[i];
  return 100;
}

bool SetupDialog::hintsChecked() const { return m_hintsCheck && m_hintsCheck->isChecked(); }
bool SetupDialog::suggestOnRequestChecked() const { return m_suggestOnRequestCheck && m_suggestOnRequestCheck->isChecked(); }
bool SetupDialog::luaSwitchChecked() const { return m_luaSwitchCheck && m_luaSwitchCheck->isChecked(); }

void SetupDialog::setAiAssistant(bool running, const QString& statusText)
{
  QSignalBlocker block(m_aiCheck);
  m_aiCheck->setChecked(running);
  m_aiStatus->setText(statusText);
}

void SetupDialog::setAuroraLink(bool enabled, const QString& statusText)
{
  QSignalBlocker block(m_auroraCheck);
  m_auroraCheck->setChecked(enabled);
  m_auroraStatus->setText(statusText);
}

bool SetupDialog::aiAssistantChecked() const { return m_aiCheck && m_aiCheck->isChecked(); }
bool SetupDialog::auroraLinkChecked() const { return m_auroraCheck && m_auroraCheck->isChecked(); }
QString SetupDialog::aiAssistantStatus() const { return m_aiStatus ? m_aiStatus->text() : QString(); }
QString SetupDialog::languageChecked() const
{
  return m_languageCombo ? m_languageCombo->currentData().toString() : QStringLiteral("system");
}

QString SetupDialog::auroraLinkStatus() const { return m_auroraStatus ? m_auroraStatus->text() : QString(); }

void SetupDialog::setAuroraTarget(bool animesh, const QString& statusText)
{
  QSignalBlocker blockAvatar(m_auroraAvatarRadio);
  QSignalBlocker blockAnimesh(m_auroraAnimeshRadio);
  (animesh ? m_auroraAnimeshRadio : m_auroraAvatarRadio)->setChecked(true);
  m_auroraTargetStatus->setText(statusText);
  m_auroraTargetStatus->setVisible(!statusText.isEmpty());
}

bool SetupDialog::auroraTargetAnimeshChecked() const { return m_auroraAnimeshRadio && m_auroraAnimeshRadio->isChecked(); }
QString SetupDialog::auroraTargetStatus() const { return m_auroraTargetStatus ? m_auroraTargetStatus->text() : QString(); }
