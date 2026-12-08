/*
 * PinglyMotion - View > Body > Bodies and hover... (src/bodylistdialog.h)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "bodylistdialog.h"

#include <QClipboard>
#include <QDoubleSpinBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "dialogfit.h"
#include "lucideicons.h"
#include "textsize.h"
#include "theme.h"

using Token = Theme::Token;
namespace Size = Theme::Size;

QString BodyListSpec::tr(const char* source)
{
  return QCoreApplication::translate(context, source);
}

QString BodyListSpec::copiedLine(int rows)
{
  if (rows == 1) return tr(QT_TRANSLATE_NOOP("BodyListSpec", "Copied 1 pose as notecard text."));
  return tr(QT_TRANSLATE_NOOP("BodyListSpec", "Copied %1 poses as notecard text.")).arg(rows);
}

namespace
{
  QString hex(Token token) { return Theme::color(token).name(); }

  // QuietDanger: a normal button with danger text, for a removal that is not the dialog's task
  // (docs/DESIGN_SYSTEM.md, Buttons)
  enum class Kind { Main, Normal, Danger, QuietDanger };

  // the main, normal and danger button of docs/DESIGN_SYSTEM.md
  QString buttonStyle(Kind kind)
  {
    const QString focus = hex(Token::FocusRing);
    if (kind == Kind::Main || kind == Kind::Danger)
      return QStringLiteral(
        "QPushButton { background: %1; color: %2; border: 1px solid %1; border-radius: %3px; padding: 0 %4px; }"
        "QPushButton:focus { border: 2px solid %5; }"
        "QPushButton:disabled { background: %6; color: %7; border: 1px solid %8; }")
        .arg(hex(kind == Kind::Main ? Token::Accent : Token::DangerFill), hex(Token::OnAccent)).arg(Size::radiusControl).arg(Size::spacingM)
        .arg(focus, hex(Token::SurfaceRaised), hex(Token::TextDisabled), hex(Token::Border));
    return QStringLiteral(
      "QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: 0 %5px; }"
      "QPushButton:focus { border: 2px solid %6; }"
      "QPushButton:disabled { color: %7; }")
      .arg(hex(Token::SurfaceRaised), hex(kind == Kind::QuietDanger ? Token::Danger : Token::Text), hex(Token::Border)).arg(Size::radiusControl).arg(Size::spacingM)
      .arg(focus, hex(Token::TextDisabled));
  }

  QPushButton* button(const char* text, const QString& name, Kind kind, QWidget* parent)
  {
    QPushButton* b = new QPushButton(BodyListSpec::tr(text), parent);
    b->setObjectName(name);
    b->setMinimumHeight(TextSize::scaled(Size::controlDefault));
    b->setAutoDefault(false);
    b->setStyleSheet(buttonStyle(kind));
    return b;
  }

  QLabel* mutedLine(QWidget* parent, const QString& name)
  {
    QLabel* label = new QLabel(parent);
    label->setObjectName(name);
    label->setWordWrap(true);
    label->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(hex(Token::TextMuted)));
    return label;
  }

  // the editors of the hover table take only what is kept: a pose name of at most MAX_POSE_NAME
  // characters without | (the notecard's column mark) and a hover from MIN_HOVER_CM to MAX_HOVER_CM
  // in steps of 0.1 cm, so a value is never changed without a word when the dialog keeps it (charter P6)
  class HoverDelegate : public QStyledItemDelegate
  {
    public:
      using QStyledItemDelegate::QStyledItemDelegate;

      QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override
      {
        if (index.column() == 1)
        {
          QDoubleSpinBox* box = new QDoubleSpinBox(parent);
          box->setObjectName(QStringLiteral("bodyListHoverEditor"));
          box->setRange(BodyList::MIN_HOVER_CM, BodyList::MAX_HOVER_CM);
          box->setDecimals(1);
          box->setSingleStep(0.1);
          box->setAccelerated(true);
          return box;
        }
        QWidget* editor = QStyledItemDelegate::createEditor(parent, option, index);
        if (QLineEdit* line = qobject_cast<QLineEdit*>(editor); line && index.column() == 0)
        {
          line->setObjectName(QStringLiteral("bodyListPoseEditor"));
          line->setMaxLength(BodyList::MAX_POSE_NAME);
          line->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[^|]*")), line));
        }
        return editor;
      }
  };

  QLabel* sectionLabel(const char* text, QWidget* parent)
  {
    QLabel* label = new QLabel(BodyListSpec::tr(text), parent);
    QFont font = label->font();
    font.setWeight(QFont::DemiBold);
    label->setFont(font);
    return label;
  }
}

BodyListDialog::BodyListDialog(const BodyList::List& list, int selected, QWidget* parent)
  : QDialog(parent), m_bodies(list), m_active(list.activeIndex())
{
  setObjectName(QStringLiteral("bodyListDialog"));
  setWindowTitle(BodyListSpec::tr(BodyListSpec::title));
  QVBoxLayout* layout = DialogFit::contentLayout(this);
  layout->setContentsMargins(Size::spacingXl, Size::spacingXl, Size::spacingXl, Size::spacingXl);
  layout->setSpacing(Size::spacingM);

  QHBoxLayout* titleRow = new QHBoxLayout;
  QLabel* icon = new QLabel(this);
  icon->setPixmap(LucideIcons::icon(QStringLiteral("sliders-horizontal"), Theme::color(Token::Text), Theme::color(Token::TextDisabled))
                    .pixmap(Size::iconGrid, Size::iconGrid));
  QLabel* heading = new QLabel(BodyListSpec::tr(BodyListSpec::title), this);
  heading->setObjectName(QStringLiteral("bodyListTitle"));
  QFont titleFont = heading->font();
  titleFont.setWeight(QFont::DemiBold);
  titleFont.setPointSizeF(titleFont.pointSizeF() * 1.25);
  heading->setFont(titleFont);
  titleRow->addWidget(icon);
  titleRow->addWidget(heading, 1);
  layout->addLayout(titleRow);

  QLabel* lead = new QLabel(BodyListSpec::tr(BodyListSpec::line), this);
  lead->setObjectName(QStringLiteral("bodyListLine"));
  lead->setWordWrap(true);
  layout->addWidget(lead);

  QHBoxLayout* columns = new QHBoxLayout;
  columns->setSpacing(Size::spacingL);

  // the bodies, and Remove body under them: a normal button with danger text, only as wide as
  // its words, so the hover table stays the most visible part (audit 8 Dec, M4; charter P1)
  QVBoxLayout* left = new QVBoxLayout;
  left->setSpacing(Size::spacingS);
  m_list = new QListWidget(this);
  m_list->setObjectName(QStringLiteral("bodyListBodies"));
  m_list->setToolTip(tr("Your bodies. Pick one to change its name or hover table."));
  m_list->setAccessibleName(tr("Bodies"));
  m_list->setMinimumWidth(TextSize::scaled(180));
  left->addWidget(m_list, 1);
  m_removeBody = button(BodyListSpec::removeBody, QStringLiteral("bodyListRemoveBody"), Kind::QuietDanger, this);
  left->addWidget(m_removeBody, 0, Qt::AlignLeft);
  columns->addLayout(left);

  // the chosen body
  QVBoxLayout* right = new QVBoxLayout;
  right->setSpacing(Size::spacingS);
  right->addWidget(sectionLabel(BodyListSpec::name, this));
  m_name = new QLineEdit(this);
  m_name->setObjectName(QStringLiteral("bodyListName"));
  m_name->setToolTip(tr("The name shown in View > Body. Each body needs its own name."));
  m_name->setAccessibleName(BodyListSpec::tr(BodyListSpec::name));
  m_name->setMaxLength(BodyList::MAX_NAME);
  m_name->setMinimumHeight(TextSize::scaled(Size::controlDefault));
  right->addWidget(m_name);
  m_nameError = new QLabel(this);
  m_nameError->setObjectName(QStringLiteral("bodyListNameError"));
  m_nameError->setWordWrap(true);
  m_nameError->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(hex(Token::Danger)));
  m_nameError->hide();
  right->addWidget(m_nameError);
  m_shape = mutedLine(this, QStringLiteral("bodyListShape"));
  right->addWidget(m_shape);

  right->addSpacing(Size::spacingS);
  right->addWidget(sectionLabel(BodyListSpec::hover, this));
  m_table = new QTableWidget(0, 3, this);
  m_table->setObjectName(QStringLiteral("bodyListHover"));
  m_table->setToolTip(tr("The hover for each pose of this body, in cm. Hover lifts or lowers the avatar in Second Life."));
  m_table->setAccessibleName(BodyListSpec::tr(BodyListSpec::hover));
  m_table->setHorizontalHeaderLabels({BodyListSpec::tr(BodyListSpec::pose), BodyListSpec::tr(BodyListSpec::hoverCm),
                                      BodyListSpec::tr(BodyListSpec::ground)});
  m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  m_table->verticalHeader()->hide();
  m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
  m_table->setSelectionMode(QAbstractItemView::SingleSelection);
  m_table->setTabKeyNavigation(false);
  m_table->setItemDelegate(new HoverDelegate(m_table));
  m_table->setMinimumSize(TextSize::scaled(360), TextSize::scaled(200));
  right->addWidget(m_table, 1);
  // what to do when the table is empty, and how to change a cell when it is not
  m_tableHint = mutedLine(this, QStringLiteral("bodyListTableHint"));
  right->addWidget(m_tableHint);

  QHBoxLayout* rowButtons = new QHBoxLayout;
  rowButtons->setSpacing(Size::spacingS);
  m_addPose = button(BodyListSpec::addPose, QStringLiteral("bodyListAddPose"), Kind::Normal, this);
  m_removePose = button(BodyListSpec::removePose, QStringLiteral("bodyListRemovePose"), Kind::Normal, this);
  m_copy = button(BodyListSpec::copy, QStringLiteral("bodyListCopy"), Kind::Normal, this);
  rowButtons->addWidget(m_addPose);
  rowButtons->addWidget(m_removePose);
  rowButtons->addStretch(1);
  rowButtons->addWidget(m_copy);
  right->addLayout(rowButtons);
  m_status = mutedLine(this, QStringLiteral("bodyListStatus"));
  right->addWidget(m_status);
  columns->addLayout(right, 1);
  layout->addLayout(columns, 1);

  QHBoxLayout* actions = new QHBoxLayout;
  actions->addStretch(1);
  m_cancel = button(BodyListSpec::cancel, QStringLiteral("bodyListCancel"), Kind::Normal, this);
  m_keep = button(BodyListSpec::keep, QStringLiteral("bodyListKeep"), Kind::Main, this);
  m_keep->setDefault(true);
  actions->addWidget(m_cancel);
  actions->addWidget(m_keep);
  DialogFit::finish(this, actions);

  setStyleSheet(QStringLiteral("QDialog#bodyListDialog, QDialog#bodyListDialog QWidget#dialogFitBody { background: %1; } QLabel { color: %2; }")
                  .arg(hex(Token::Surface), hex(Token::Text)));

  setTabOrder(m_list, m_name);
  setTabOrder(m_name, m_table);
  setTabOrder(m_table, m_addPose);
  setTabOrder(m_addPose, m_removePose);
  setTabOrder(m_removePose, m_copy);
  setTabOrder(m_copy, m_removeBody);
  setTabOrder(m_removeBody, m_cancel);
  setTabOrder(m_cancel, m_keep);

  connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
    if (m_filling || row == m_current) return;
    storeCurrent();
    m_current = row;
    showCurrent();
  });
  connect(m_name, &QLineEdit::textEdited, this, [this]() {
    if (m_current < 0) return;
    m_bodies.bodies[m_current].name = BodyList::cleanName(m_name->text());
    if (QListWidgetItem* item = m_list->item(m_current))
    {
      const QString shown = m_bodies.bodies[m_current].name;
      item->setText(m_current == m_active ? BodyListSpec::tr(BodyListSpec::onFigure).arg(shown) : shown);
    }
    updateState();
  });
  connect(m_table, &QTableWidget::itemSelectionChanged, this, &BodyListDialog::updateState);
  connect(m_addPose, &QPushButton::clicked, this, &BodyListDialog::addPose);
  connect(m_removePose, &QPushButton::clicked, this, &BodyListDialog::removePose);
  connect(m_copy, &QPushButton::clicked, this, &BodyListDialog::copyNotecard);
  connect(m_removeBody, &QPushButton::clicked, this, &BodyListDialog::removeBody);
  connect(m_cancel, &QPushButton::clicked, this, &QDialog::reject);
  connect(m_keep, &QPushButton::clicked, this, [this]() {
    if (m_keep->isEnabled()) accept();
  });

  if (selected < 0 || selected >= m_bodies.bodies.size()) selected = m_active >= 0 ? m_active : (m_bodies.bodies.isEmpty() ? -1 : 0);
  m_current = selected;
  refillList();
  showCurrent();
}

void BodyListDialog::refillList()
{
  m_filling = true;
  m_list->clear();
  for (int i = 0; i < m_bodies.bodies.size(); ++i)
  {
    const QString& name = m_bodies.bodies[i].name;
    QListWidgetItem* item = new QListWidgetItem(i == m_active ? BodyListSpec::tr(BodyListSpec::onFigure).arg(name) : name, m_list);
    if (i == m_active)
    {
      QFont bold = item->font();
      bold.setWeight(QFont::DemiBold);
      item->setFont(bold);
    }
  }
  m_list->setCurrentRow(m_current);
  m_filling = false;
}

BodyList::Body BodyListDialog::tableBody() const
{
  BodyList::Body body;
  for (int row = 0; row < m_table->rowCount(); ++row)
  {
    BodyList::HoverRow hover;
    if (const QTableWidgetItem* pose = m_table->item(row, 0)) hover.pose = BodyList::cleanPose(pose->text());
    if (const QTableWidgetItem* cm = m_table->item(row, 1)) hover.cm = BodyList::cleanHover(cm->data(Qt::EditRole).toDouble());
    if (const QTableWidgetItem* ground = m_table->item(row, 2)) hover.ground = ground->checkState() == Qt::Checked;
    body.hover << hover;
  }
  return body;
}

void BodyListDialog::storeCurrent()
{
  if (m_current < 0 || m_current >= m_bodies.bodies.size()) return;
  m_bodies.bodies[m_current].hover = tableBody().hover;
}

void BodyListDialog::showCurrent()
{
  m_table->setRowCount(0);
  m_status->clear();
  const bool has = m_current >= 0 && m_current < m_bodies.bodies.size();
  m_name->setEnabled(has);
  m_table->setEnabled(has);
  if (!has)
  {
    m_name->clear();
    m_shape->setText(BodyListSpec::tr(BodyListSpec::noBodies));
    updateState();
    return;
  }
  const BodyList::Body& body = m_bodies.bodies[m_current];
  m_name->setText(body.name);
  m_shape->setText(body.source == BodyShape::Source::Aurora ? BodyListSpec::tr(BodyListSpec::fromAurora)
                                                             : BodyListSpec::tr(BodyListSpec::fromFile).arg(body.fileName));
  for (const BodyList::HoverRow& row : body.hover)
  {
    const int r = m_table->rowCount();
    m_table->insertRow(r);
    m_table->setItem(r, 0, new QTableWidgetItem(row.pose));
    QTableWidgetItem* cm = new QTableWidgetItem;
    cm->setData(Qt::EditRole, row.cm);
    m_table->setItem(r, 1, cm);
    QTableWidgetItem* ground = new QTableWidgetItem;
    ground->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    ground->setCheckState(row.ground ? Qt::Checked : Qt::Unchecked);
    ground->setToolTip(tr("Tick it when the pose sits or lies on the ground."));
    m_table->setItem(r, 2, ground);
  }
  updateState();
}

void BodyListDialog::select(int index)
{
  if (index < 0 || index >= m_bodies.bodies.size()) return;
  m_list->setCurrentRow(index);
}

void BodyListDialog::setReason(QPushButton* button, const QString& reason, const QString& tip)
{
  button->setEnabled(reason.isEmpty());
  button->setToolTip(reason.isEmpty() ? tip : reason);
  button->setStatusTip(button->toolTip());
}

void BodyListDialog::updateState()
{
  const bool has = m_current >= 0 && m_current < m_bodies.bodies.size();
  m_tableHint->setText(!has ? QString() : BodyListSpec::tr(m_table->rowCount() == 0 ? BodyListSpec::noPoses : BodyListSpec::editHint));
  m_tableHint->setVisible(has);
  const QString noBody = tr("There is no body left in the list.");
  setReason(m_addPose, !has ? noBody : m_table->rowCount() >= BodyList::MAX_HOVER_ROWS ? BodyListSpec::tr(BodyListSpec::tableFull) : QString(),
            tr("Adds a row for one more pose of this body."));
  setReason(m_removePose, !has ? noBody : m_table->currentRow() < 0 || m_table->selectedItems().isEmpty() ? BodyListSpec::tr(BodyListSpec::pickPose) : QString(),
            tr("Takes the picked pose out of the table."));
  setReason(m_copy, !has ? noBody : m_table->rowCount() == 0 ? BodyListSpec::tr(BodyListSpec::emptyTable) : QString(),
            tr("Copies the table as text for a notecard in your AO (animation overrider)."));
  setReason(m_removeBody, !has ? noBody : QString(), tr("Takes this body out of the list. Its shape file stays where it is."));

  // the name of the body shown, and every other name, must be usable
  const QString problem = has ? BodyList::nameProblem(m_bodies, m_name->text(), m_current) : QString();
  m_nameError->setText(problem);
  m_nameError->setVisible(!problem.isEmpty());
  QString blocked = problem;
  for (int i = 0; blocked.isEmpty() && i < m_bodies.bodies.size(); ++i)
    blocked = BodyList::nameProblem(m_bodies, m_bodies.bodies[i].name, i);
  if (!blocked.isEmpty()) blocked = tr("Fix the name first: %1").arg(blocked);
  setReason(m_keep, blocked, tr("Keeps the bodies and their hover tables for this and later starts."));
}

void BodyListDialog::addPose()
{
  if (!m_addPose->isEnabled()) return;
  const int r = m_table->rowCount();
  m_table->insertRow(r);
  m_table->setItem(r, 0, new QTableWidgetItem(BodyListSpec::tr(BodyListSpec::newPose)));
  QTableWidgetItem* cm = new QTableWidgetItem;
  cm->setData(Qt::EditRole, 0.0);
  m_table->setItem(r, 1, cm);
  QTableWidgetItem* ground = new QTableWidgetItem;
  ground->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
  ground->setCheckState(Qt::Unchecked);
  ground->setToolTip(tr("Tick it when the pose sits or lies on the ground."));
  m_table->setItem(r, 2, ground);
  m_table->setCurrentCell(r, 0);
  m_table->setFocus();
  m_status->clear();
  updateState();
}

void BodyListDialog::removePose()
{
  if (!m_removePose->isEnabled()) return;
  m_table->removeRow(m_table->currentRow());
  m_status->clear();
  updateState();
}

void BodyListDialog::copyNotecard()
{
  if (!m_copy->isEnabled()) return;
  BodyList::Body body = tableBody();
  QGuiApplication::clipboard()->setText(BodyList::notecard(body));
  m_status->setText(BodyListSpec::copiedLine(body.hover.size()));
}

void BodyListDialog::removeBody()
{
  if (!m_removeBody->isEnabled()) return;
  const int gone = m_current;
  m_bodies.bodies.removeAt(gone);
  if (m_active == gone) m_active = -1;
  else if (m_active > gone) --m_active;
  m_current = m_bodies.bodies.isEmpty() ? -1 : std::min(gone, int(m_bodies.bodies.size()) - 1);
  refillList();
  showCurrent();
}

BodyList::List BodyListDialog::list() const
{
  BodyList::List out = m_bodies;
  if (m_current >= 0 && m_current < out.bodies.size()) out.bodies[m_current].hover = tableBody().hover;
  out.active = m_active >= 0 && m_active < out.bodies.size() ? out.bodies[m_active].name : QString();
  return out;
}
