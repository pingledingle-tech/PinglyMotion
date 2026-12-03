/*
 * PinglyMotion - layered animations: a small motion on top of a dance (WP-11).
 * See animlayer.h.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */
#include "animlayer.h"

#include <cmath>

#include "bvhnode.h"

namespace AnimLayer
{
  namespace
  {
    bool apart(const QVector3D& a, const QVector3D& b, double tolerance)
    {
      return std::fabs(a.x() - b.x()) > tolerance || std::fabs(a.y() - b.y()) > tolerance ||
             std::fabs(a.z() - b.z()) > tolerance;
    }

    void collect(BVHNode* node, QStringList& out)
    {
      if (!node || node->type == BVH_END) return;
      if (moves(node)) out << node->name();
      for (int i = 0; i < node->numChildren(); i++) collect(node->child(i), out);
    }
  }

  bool moves(const BVHNode* node, bool position)
  {
    if (!node || node->type == BVH_END) return false;
    const QMap<int, FrameData>& keys = node->keyframeMap();
    if (keys.isEmpty()) return false;
    const FrameData reference = node->frameData(0);
    for (auto it = keys.constBegin(); it != keys.constEnd(); ++it)
    {
      if (it.key() <= 0) continue;
      if (position ? apart(it.value().position(), reference.position(), positionTolerance)
                   : apart(it.value().rotation(), reference.rotation(), rotationTolerance))
        return true;
    }
    return false;
  }

  QStringList movingJoints(BVHNode* root)
  {
    QStringList out;
    collect(root, out);
    return out;
  }

  int danceFrame(int layerFrame, double layerFrameTime, int danceFrames, double danceFrameTime)
  {
    if (layerFrame <= 0 || danceFrames <= 1) return 0;
    const int played = danceFrames - 1;   // frames 1 .. danceFrames-1
    if (played == 1 || !(layerFrameTime > 0.0) || !(danceFrameTime > 0.0)) return 1;
    const double seconds = (layerFrame - 1) * layerFrameTime;
    const long long step = std::llround(seconds / danceFrameTime);
    return 1 + static_cast<int>(step % played);
  }

  QString statusText(const QString& danceName, const QStringList& joints)
  {
    if (joints.isEmpty()) return tr(onNoJoints).arg(danceName);
    return tr(onWithJoints).arg(danceName, joints.join(QStringLiteral(", ")));
  }

  QString exportJointsText(const QStringList& slJoints)
  {
    if (slJoints.isEmpty()) return tr(exportNoJoints);
    const QString count = slJoints.size() == 1 ? tr(oneJoint) : tr(manyJoints).arg(slJoints.size());
    return tr(exportJoints).arg(count, slJoints.join(QStringLiteral(", ")));
  }

  QString exportNoteText(const QStringList& slJoints, int priority)
  {
    QString note = exportJointsText(slJoints);
    if (slJoints.isEmpty()) return note;
    note += QLatin1Char('\n') + tr(priority >= layerPriority ? exportPriority : exportPriorityLow).arg(priority);
    return note;
  }
}
