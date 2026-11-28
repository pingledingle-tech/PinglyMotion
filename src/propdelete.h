/*
 * PinglyMotion - deleting a prop, with a question first when a script uses it (WP-01 C1)
 *
 * The project owner's beta.2 test (28 November 2026): "Left click and Delete should remove a
 * prop. If you then delete a script's prop, you should get a warning." Delete or Backspace in
 * the 3D view (PropEdit::isDeleteKey) and Delete prop in the Props panel both come here:
 *
 * - a prop no script uses is deleted at once, and the status line says so;
 * - a prop that is a part of the object Script Lab watches (ScriptLabPanel::propUsedByScript)
 *   first gets the question box() with Delete prop (a danger button) and Cancel. Cancel, Esc or
 *   closing the box keeps the prop; nothing is removed until Delete prop is pressed.
 *
 * The window decides which prop and does the deleting; this file holds the question, its words
 * and the rule, so tests/propedit checks them exactly without the window.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef PROPDELETE_H
#define PROPDELETE_H

#include <functional>

#include <QCoreApplication>
#include <QString>

class QMessageBox;
class QWidget;

namespace PropDelete
{
  inline QString tr(const char* text) { return QCoreApplication::translate("PropDelete", text); }

  constexpr const char* title = QT_TRANSLATE_NOOP("PropDelete", "Delete %1?");
  constexpr const char* scriptLine = QT_TRANSLATE_NOOP("PropDelete",
    "A script in Script Lab uses %1: it is a part of the object Script Lab watches. "
    "While Show effects in 3D view is on, it comes back the next time the script runs.");
  constexpr const char* confirm = QT_TRANSLATE_NOOP("PropDelete", "Delete prop");
  constexpr const char* cancel = QT_TRANSLATE_NOOP("PropDelete", "Cancel");
  // the status line after each answer
  constexpr const char* deleted = QT_TRANSLATE_NOOP("PropDelete", "%1 deleted.");
  constexpr const char* kept = QT_TRANSLATE_NOOP("PropDelete", "%1 kept. Nothing was deleted.");

  // The question for a prop a script uses: Delete prop (danger button) and Cancel, the default
  // and Esc button. Object names: propDeleteBox, propDeleteConfirm, propDeleteCancel.
  QMessageBox* box(QWidget* parent, const QString& propName);
  // true only when Delete prop was pressed
  bool confirmed(const QMessageBox* box);

  // How the window shows the box (exec() in the program; the tests press a button instead)
  using Shower = std::function<void(QMessageBox*)>;
  // true when the prop may be deleted now: at once when no script uses it, otherwise only when
  // Delete prop is pressed in the question. `asked` is set to whether the question was shown.
  bool mayDelete(QWidget* parent, const QString& propName, bool usedByScript, const Shower& show = Shower(),
                 bool* asked = nullptr);
}

#endif
