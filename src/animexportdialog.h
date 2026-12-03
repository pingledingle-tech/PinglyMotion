/*
 * PinglyMotion - the dialog and the plain-words helpers for File > Export as
 * Second Life .anim (issue #10, menu step)
 *
 * The helpers (namespace AnimExportUi) have no window and no disk access, so
 * they can be tested. The dialog only asks for the settings that end up in
 * the file. The writer itself is src/animexport.*.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef ANIMEXPORTDIALOG_H
#define ANIMEXPORTDIALOG_H

#include <QDialog>
#include <QString>
#include <QStringList>

#include "animexport.h"
#include "animfile.h"

class QCheckBox;
class QLabel;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;

namespace AnimExportUi
{
  // what the user chooses in the dialog
  struct Settings
  {
    int priority=2;            // 0 to 6
    int fingerPriority=-1;     // 0 to 6 for the finger joints; -1: the same as priority
    double slowStart=0.3;      // seconds
    double slowFinish=0.3;
    bool loop=false;
    int handPose=1;            // 0 to 13
    bool layer=false;          // only the joints that move, for on top of a dance (WP-11)
  };

  // the playing time of the animation: frame 0 is a reference frame and is not played
  double durationSeconds(const AnimFile::Animation& anim);

  // "Length: 4.2 seconds. Second Life accepts up to 60 seconds."
  QString lengthText(double seconds);

  // empty when the animation can be exported; otherwise what is wrong and how to fix it
  QString problemBeforeExport(const AnimFile::Animation& anim);

  // the message of a failed export, with a line that says what to do
  QString explainFailure(const QString& writerError);

  // a suggested file name: the open file's name with .anim, or pingle.anim
  QString suggestedFileName(const QString& currentFile,const QString& untitledName);

  // the file name with .anim added when it has no ending
  QString withAnimEnding(const QString& fileName);

  // the settings as options of the writer. loopInFrame and loopOutFrame are
  // the animation's loop points (frames, as the program stores them).
  AnimExport::Options toOptions(const Settings& settings,double frameTime,int loopInFrame,int loopOutFrame);

  // the names of the 14 hand poses, in the order of the file format
  QStringList handPoseNames();

  // the line under Hands: the hand pose only works on the classic hands
  QString handPoseNote();
}

class AnimExportDialog : public QDialog
{
  Q_OBJECT

  public:
    // movingJoints: the Second Life names of the joints the animation moves
    // (AnimExport::movingJoints), shown when Only the joints this animation moves is on;
    // layer: that box starts ticked (a dance plays under the animation)
    explicit AnimExportDialog(double seconds,QWidget* parent=nullptr,
                              const QStringList& movingJoints=QStringList(),bool layer=false);
    AnimExportUi::Settings settings() const;

  private:
    // the layer box changed: the note follows it, and a priority under the suggested one goes up
    void layerChanged(bool on);
    void updateLayerNote();
    QStringList m_movingJoints;
    QCheckBox* layerBox;
    QLabel* layerNote;
    QSpinBox* priority;
    QSpinBox* fingerPriority;
    QDoubleSpinBox* slowStart;
    QDoubleSpinBox* slowFinish;
    QCheckBox* loop;
    QComboBox* handPose;
};

#endif
