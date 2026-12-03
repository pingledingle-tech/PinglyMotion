/*
 * PinglyMotion - layered animations: a small motion on top of a dance (WP-11)
 *
 * Second Life plays several animations at once and decides per joint: the
 * animation with the higher priority wins that joint. A joint an animation does
 * not have keeps what the other animation does. So a "layer" is an animation
 * that only moves a few joints (for example the hips) and has a higher priority
 * than the dance under it.
 *
 * This file holds the parts without a window: which joints an animation moves,
 * which frame of the dance plays at a frame of the layer, and the texts of the
 * File menu items, the status line and the export dialog. The 3D view
 * (AnimationView::setDanceBase) draws the layer on top of the dance with them,
 * and the export (AnimExport::Options::layer) leaves the other joints out.
 * tests/animlayer checks every text and rule exactly.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#ifndef ANIMLAYER_H
#define ANIMLAYER_H

#include <QCoreApplication>
#include <QString>
#include <QStringList>

class BVHNode;

namespace AnimLayer
{
  inline constexpr const char* context = "AnimLayer";

  // a rotation closer than this to frame 1 (degrees per axis) counts as not moved
  inline constexpr double rotationTolerance = 0.05;
  // a hip position closer than this to frame 1 (inches per axis) counts as not moved
  inline constexpr double positionTolerance = 0.05;
  // the priority the export dialog suggests for a layer: higher than most dances (3 or 4)
  inline constexpr int layerPriority = 5;

  // File menu, under Export
  inline constexpr const char* previewItem = QT_TRANSLATE_NOOP("AnimLayer", "Preview on top of a dance...");
  inline constexpr const char* previewTip = QT_TRANSLATE_NOOP("AnimLayer",
    "Plays your animation on top of another one, as in Second Life. "
    "The joints you move come from it, the rest from the dance.");
  inline constexpr const char* stopItem = QT_TRANSLATE_NOOP("AnimLayer", "Stop the dance preview");
  inline constexpr const char* stopTip = QT_TRANSLATE_NOOP("AnimLayer", "Shows your animation alone again.");
  // why Stop the dance preview is greyed
  inline constexpr const char* noDance = QT_TRANSLATE_NOOP("AnimLayer", "No dance is playing under your animation. Use Preview on top of a dance first.");
  // the file dialog
  inline constexpr const char* dialogTitle = QT_TRANSLATE_NOOP("AnimLayer", "Choose the dance to play under your animation");
  inline constexpr const char* fileTypes = QT_TRANSLATE_NOOP("AnimLayer", "Animations (*.dingle *.bvh *.avm *.anim)");
  // the status line
  inline constexpr const char* onWithJoints = QT_TRANSLATE_NOOP("AnimLayer", "Playing on top of %1. Your animation moves: %2. The dance moves the rest.");
  inline constexpr const char* onNoJoints = QT_TRANSLATE_NOOP("AnimLayer",
    "Playing on top of %1. Your animation moves no joint yet, so you see only the dance. Set keys on the joints you want to change.");
  inline constexpr const char* off = QT_TRANSLATE_NOOP("AnimLayer", "The dance preview is off. Your animation plays alone.");
  inline constexpr const char* notRead = QT_TRANSLATE_NOOP("AnimLayer", "The dance could not be read.\n%1\nPick another file, then try again.");

  // the export dialog
  inline constexpr const char* exportBox = QT_TRANSLATE_NOOP("AnimLayer", "Only the joints this animation moves (a layer)");
  inline constexpr const char* exportBoxTip = QT_TRANSLATE_NOOP("AnimLayer",
    "For a small motion on top of a dance. The file holds only the joints you changed.\n"
    "The dance keeps every other joint. Give it a higher priority than the dance.");
  inline constexpr const char* exportJoints = QT_TRANSLATE_NOOP("AnimLayer", "Writes %1: %2.");
  inline constexpr const char* oneJoint = QT_TRANSLATE_NOOP("AnimLayer", "1 joint");
  inline constexpr const char* manyJoints = QT_TRANSLATE_NOOP("AnimLayer", "%1 joints");
  inline constexpr const char* exportNoJoints = QT_TRANSLATE_NOOP("AnimLayer", "This animation moves no joint yet, so there is nothing to write.");
  inline constexpr const char* exportPriority = QT_TRANSLATE_NOOP("AnimLayer", "Priority %1 beats most dances, which use 3 or 4.");
  inline constexpr const char* exportPriorityLow = QT_TRANSLATE_NOOP("AnimLayer", "Priority %1 may lose to the dance. Most dances use 3 or 4. Choose 5 or 6.");

  inline QString tr(const char* text) { return QCoreApplication::translate(context, text); }

  // true when the joint's rotation (or, with position, the hip position of the Avatar Position
  // track) is somewhere away from frame 1, the reference pose that Second Life does not play.
  // Only the key frames are looked at: between two keys the value never leaves them. End Sites
  // and a null node never move.
  bool moves(const BVHNode* node, bool position = false);

  // the joints under root (root included, End Sites left out) that move, in skeleton order
  QStringList movingJoints(BVHNode* root);

  // the frame of the dance (0-based, frame 0 is its reference) that plays at layerFrame of the
  // layer: both start together at their first played frame, and the dance plays again from its
  // start when it is shorter. Frame 0 gives frame 0.
  int danceFrame(int layerFrame, double layerFrameTime, int danceFrames, double danceFrameTime);

  // the status line after the dance was put under the animation
  QString statusText(const QString& danceName, const QStringList& joints);

  // "Writes 2 joints: mPelvis, mTorso." or the line for none
  QString exportJointsText(const QStringList& slJoints);

  // the note under the export dialog's layer box: the joints, then what the priority means
  QString exportNoteText(const QStringList& slJoints, int priority);
}

#endif
