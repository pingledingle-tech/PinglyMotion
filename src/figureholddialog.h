/*
 * PinglyMotion - Edit > Hold a hand on the other figure... (WP-19 task 2)
 *
 * Expert mode, two figures in the scene: the active figure's left or right
 * hand is held on a joint of the other figure (src/figurehold.h), so hug,
 * couple and dance poses fit even when the two bodies differ. This file holds
 * the texts and reasons (FigureHoldSpec, one table for the window and
 * tests/figurehold) and the small window that asks:
 *
 *  - which hand (Right hand or Left hand);
 *  - which joint of the other figure it holds on to (hands, forearms, upper
 *    arms, collars, chest, neck, head, belly, hip, thighs, knees);
 *  - where: on the joint, or where the hand is now (in the current frame; the
 *    spot then moves and turns with the joint);
 *  - which frames: all (frame 2 to the end; frame 1 is the start pose), or
 *    from one frame to another, counted from 1 as the timeline counts.
 *
 * Colours, sizes and buttons follow docs/DESIGN_SYSTEM.md (theme tokens). The
 * window runs nothing itself: the main window reads options() and runs
 * FigureHoldOpen::apply() (src/pinglymotionwindowhold.cpp).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef FIGUREHOLDDIALOG_H
#define FIGUREHOLDDIALOG_H

#include "figurehold.h"

#include <QCoreApplication>
#include <QDialog>
#include <QString>
#include <QVector>

class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;

namespace FigureHoldSpec
{
  inline constexpr const char* context = "FigureHoldSpec";
  // why the menu item is greyed (with MenuSpec::openFirst and setKeyStopPlaying)
  inline constexpr const char* needTwo = QT_TRANSLATE_NOOP("FigureHoldSpec", "Add a second figure first.");
  // the window
  inline constexpr const char* title = QT_TRANSLATE_NOOP("FigureHoldSpec", "Hold a hand on the other figure");
  inline constexpr const char* line = QT_TRANSLATE_NOOP("FigureHoldSpec", "The active figure's hand follows a joint of the other figure. Only its arm moves.");
  inline constexpr const char* handLabel = QT_TRANSLATE_NOOP("FigureHoldSpec", "Hand");
  inline constexpr const char* rightHand = QT_TRANSLATE_NOOP("FigureHoldSpec", "Right hand");
  inline constexpr const char* leftHand = QT_TRANSLATE_NOOP("FigureHoldSpec", "Left hand");
  inline constexpr const char* targetLabel = QT_TRANSLATE_NOOP("FigureHoldSpec", "Hold on to");
  inline constexpr const char* whereLabel = QT_TRANSLATE_NOOP("FigureHoldSpec", "Where");
  inline constexpr const char* whereItIs = QT_TRANSLATE_NOOP("FigureHoldSpec", "Where the hand is now");
  inline constexpr const char* whereItIsLine = QT_TRANSLATE_NOOP("FigureHoldSpec", "The spot moves and turns with the joint.");
  inline constexpr const char* onJoint = QT_TRANSLATE_NOOP("FigureHoldSpec", "On the joint");
  inline constexpr const char* framesLabel = QT_TRANSLATE_NOOP("FigureHoldSpec", "Frames");
  inline constexpr const char* allFrames = QT_TRANSLATE_NOOP("FigureHoldSpec", "All frames");
  inline constexpr const char* someFrames = QT_TRANSLATE_NOOP("FigureHoldSpec", "From frame");
  inline constexpr const char* toFrame = QT_TRANSLATE_NOOP("FigureHoldSpec", "to");
  inline constexpr const char* cancel = QT_TRANSLATE_NOOP("FigureHoldSpec", "Cancel");
  inline constexpr const char* hold = QT_TRANSLATE_NOOP("FigureHoldSpec", "Hold the hand");

  // one joint of the other figure that a hand can hold on to
  struct Target
  {
    const char* label;   // as the list shows it
    const char* joint;   // the joint's name in the program's skeleton
  };
  inline constexpr Target targets[] = {
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right hand"), "rHand"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left hand"), "lHand"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right forearm"), "rForeArm"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left forearm"), "lForeArm"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right upper arm"), "rShldr"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left upper arm"), "lShldr"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right collar"), "rCollar"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left collar"), "lCollar"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Chest"), "chest"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Neck"), "neck"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Head"), "head"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Belly"), "abdomen"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Hip"), "hip"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right thigh"), "rThigh"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left thigh"), "lThigh"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Right knee"), "rShin"},
    {QT_TRANSLATE_NOOP("FigureHoldSpec", "Left knee"), "lShin"}};

  QString tr(const char* source);

  // why Edit > Hold a hand on the other figure... cannot be used now, empty when it can
  QString blocked(bool animationOpen, int figures, bool playing);
}

class FigureHoldDialog : public QDialog
{
  Q_OBJECT

  public:
    // frames: the active figure's number of frames; currentFrame: the frame it shows (0-based)
    FigureHoldDialog(int frames, int currentFrame, QWidget* parent = nullptr);

    // hand, target, spot and frames as chosen; the places in the scene are the caller's
    FigureHold::Options options() const;

    QLabel* titleLabel() const { return m_title; }
    QComboBox* handBox() const { return m_hand; }
    QComboBox* targetBox() const { return m_target; }
    QRadioButton* whereItIsButton() const { return m_whereItIs; }
    QRadioButton* onJointButton() const { return m_onJoint; }
    QRadioButton* allFramesButton() const { return m_all; }
    QRadioButton* someFramesButton() const { return m_some; }
    QSpinBox* fromBox() const { return m_from; }
    QSpinBox* toBox() const { return m_to; }
    QPushButton* holdButton() const { return m_hold; }
    QPushButton* cancelButton() const { return m_cancel; }

  private:
    void updateFrames();

    int m_frames = 0;
    int m_currentFrame = 0;
    QLabel* m_title = nullptr;
    QComboBox* m_hand = nullptr;
    QComboBox* m_target = nullptr;
    QRadioButton* m_whereItIs = nullptr;
    QRadioButton* m_onJoint = nullptr;
    QRadioButton* m_all = nullptr;
    QRadioButton* m_some = nullptr;
    QSpinBox* m_from = nullptr;
    QSpinBox* m_to = nullptr;
    QPushButton* m_hold = nullptr;
    QPushButton* m_cancel = nullptr;
};

#endif
