/*
 * PinglyMotion - View > Body > Bodies and hover... (the named body list, src/bodylist.h)
 *
 * The window that looks after the bodies in the list:
 *
 *  - the bodies on the left, the one on the figure marked "(on the figure)";
 *  - the chosen body's name, and which shape it was made from;
 *  - its hover table: one row per pose with the hover in cm and whether the
 *    pose is on the ground, with Add pose, Remove pose and Copy as notecard
 *    (the table as AO notecard text, BodyMeasure::notecard);
 *  - Remove body.
 *
 * Nothing changes until Keep these bodies; Cancel and Esc leave the list as it
 * was. Colours, sizes and buttons follow docs/DESIGN_SYSTEM.md (theme tokens).
 * The window changes nothing itself: the main window reads list()
 * (src/pinglymotionwindowbodies.cpp).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef BODYLISTDIALOG_H
#define BODYLISTDIALOG_H

#include <QDialog>

#include "bodylist.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;

namespace BodyListSpec
{
  inline constexpr const char* context = "BodyListSpec";
  inline constexpr const char* title = QT_TRANSLATE_NOOP("BodyListSpec", "Bodies and hover");
  inline constexpr const char* line = QT_TRANSLATE_NOOP("BodyListSpec", "Each body keeps its own shape and its own hover table. Pick a body in View > Body to put it on the figure.");
  inline constexpr const char* name = QT_TRANSLATE_NOOP("BodyListSpec", "Name");
  inline constexpr const char* hover = QT_TRANSLATE_NOOP("BodyListSpec", "Hover table");
  inline constexpr const char* pose = QT_TRANSLATE_NOOP("BodyListSpec", "Pose");
  inline constexpr const char* hoverCm = QT_TRANSLATE_NOOP("BodyListSpec", "Hover (cm)");
  inline constexpr const char* ground = QT_TRANSLATE_NOOP("BodyListSpec", "On the ground");
  inline constexpr const char* addPose = QT_TRANSLATE_NOOP("BodyListSpec", "Add pose");
  inline constexpr const char* removePose = QT_TRANSLATE_NOOP("BodyListSpec", "Remove pose");
  inline constexpr const char* copy = QT_TRANSLATE_NOOP("BodyListSpec", "Copy as notecard");
  inline constexpr const char* removeBody = QT_TRANSLATE_NOOP("BodyListSpec", "Remove body");
  inline constexpr const char* onFigure = QT_TRANSLATE_NOOP("BodyListSpec", "%1 (on the figure)");
  inline constexpr const char* fromFile = QT_TRANSLATE_NOOP("BodyListSpec", "Shape from %1");
  inline constexpr const char* fromAurora = QT_TRANSLATE_NOOP("BodyListSpec", "Shape from your avatar in Aurora");
  inline constexpr const char* noBodies = QT_TRANSLATE_NOOP("BodyListSpec", "No bodies left. Keep these bodies empties the list.");
  inline constexpr const char* newPose = QT_TRANSLATE_NOOP("BodyListSpec", "New pose");
  inline constexpr const char* tableFull = QT_TRANSLATE_NOOP("BodyListSpec", "The table is full: remove a pose first.");
  inline constexpr const char* pickPose = QT_TRANSLATE_NOOP("BodyListSpec", "Pick a pose in the table first.");
  inline constexpr const char* emptyTable = QT_TRANSLATE_NOOP("BodyListSpec", "Add a pose to the table first.");
  // the line under an empty hover table, and under a filled one (audit 8 Dec, M4)
  inline constexpr const char* noPoses = QT_TRANSLATE_NOOP("BodyListSpec", "No poses yet. Press Add pose to start.");
  inline constexpr const char* editHint = QT_TRANSLATE_NOOP("BodyListSpec", "Double-click a cell to change it.");
  inline constexpr const char* cancel = QT_TRANSLATE_NOOP("BodyListSpec", "Cancel");
  inline constexpr const char* keep = QT_TRANSLATE_NOOP("BodyListSpec", "Keep these bodies");
  QString tr(const char* source);
  // "Copied 3 poses as notecard text."
  QString copiedLine(int rows);
}

class BodyListDialog : public QDialog
{
  Q_OBJECT
  public:
    // list: the bodies now; selected: the body to show first (-1: the one on the figure, or the first)
    BodyListDialog(const BodyList::List& list, int selected = -1, QWidget* parent = nullptr);
    // the bodies as changed (the one on the figure keeps its place, also when renamed)
    BodyList::List list() const;
    // the body shown now, -1 when the list is empty
    int current() const { return m_current; }
    void select(int index);

    QListWidget* bodyList() const { return m_list; }
    QLineEdit* nameField() const { return m_name; }
    QLabel* nameError() const { return m_nameError; }
    QLabel* shapeLabel() const { return m_shape; }
    QTableWidget* hoverTable() const { return m_table; }
    QPushButton* addPoseButton() const { return m_addPose; }
    QPushButton* removePoseButton() const { return m_removePose; }
    QPushButton* copyButton() const { return m_copy; }
    QPushButton* removeBodyButton() const { return m_removeBody; }
    QLabel* statusLabel() const { return m_status; }
    QLabel* tableHint() const { return m_tableHint; }
    QPushButton* keepButton() const { return m_keep; }
    QPushButton* cancelButton() const { return m_cancel; }

    void addPose();
    void removePose();
    void copyNotecard();
    void removeBody();

  private:
    void storeCurrent();
    void showCurrent();
    void refillList();
    void updateState();
    void setReason(QPushButton* button, const QString& reason, const QString& tip);
    BodyList::Body tableBody() const;

    BodyList::List m_bodies;
    int m_active = -1;
    int m_current = -1;
    bool m_filling = false;
    QListWidget* m_list = nullptr;
    QLineEdit* m_name = nullptr;
    QLabel* m_nameError = nullptr;
    QLabel* m_shape = nullptr;
    QTableWidget* m_table = nullptr;
    QPushButton* m_addPose = nullptr;
    QPushButton* m_removePose = nullptr;
    QPushButton* m_copy = nullptr;
    QPushButton* m_removeBody = nullptr;
    QLabel* m_status = nullptr;
    QLabel* m_tableHint = nullptr;
    QPushButton* m_keep = nullptr;
    QPushButton* m_cancel = nullptr;
};

#endif
