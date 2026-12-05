/*
 * PinglyMotion - the body shape of your own avatar on the figure (WP-26)
 *
 * A shape XML (the viewer's Appearance to XML, or the same text sent by our
 * Aurora fork over the live link, "shape-read" in src/auroralink.h) holds the
 * position and size of every bone of the avatar. src/avatarprofile.* reads it;
 * this module compares it with the default Second Life shape and gives, per
 * bone, what the 3D view needs to draw the figure with those proportions
 * (src/avatarskin.h, setBodyShape()):
 *
 * - scale: the bone's size against the default, per axis. Like the male
 *   skeleton, a bigger bone makes the body around it bigger and moves its
 *   children further out (Second Life scales a child's offset by its parent's
 *   own scale, LLXformMatrix::update with getScaleChildOffset).
 * - shift: how far the bone's offset from its parent moves, in inches, already
 *   scaled by the parent's new size, so that
 *     default offset * parent's scale + shift = the shape's offset.
 *
 * Both are in the program's BVH axes (x left, y up, z forward). Only the
 * skeleton comes over: no mesh, no texture, no name (src/avatarprofile.h keeps
 * none of those). It changes only what the view draws, never the animation.
 *
 * No Qt widgets and no OpenGL in here; the window reads the file or the
 * answer and hands the result to the view.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef BODYSHAPE_H
#define BODYSHAPE_H

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector3D>

#include "avatarprofile.h"

namespace BodyShape
{
  // where a shape came from, for the status line
  enum class Source { Aurora, File };

  struct Joint
  {
    QVector3D scale{1, 1, 1};   // against the default shape, BVH axes
    QVector3D shift;            // inches, BVH axes, added to the default offset
  };

  struct Shape
  {
    Source source = Source::File;
    QString fileName;                 // only for Source::File: the file's name without folders
    QHash<QString, Joint> joints;     // by Second Life bone name (mKneeLeft); only bones that differ
    double heightCm = 0;              // standing height of the shape, feet to the top of the head
    double defaultHeightCm = 0;       // the same for the default shape
    int leftOut = 0;                  // Aurora: worn items whose sliders it left out (no modify rights)
    QStringList warnings;
    bool isEmpty() const { return joints.isEmpty(); }
  };

  // a scale is kept between these, a shift at most this long (a real shape stays far inside)
  constexpr float MIN_SCALE = 0.25f;
  constexpr float MAX_SCALE = 4.0f;
  constexpr float MAX_SHIFT_INCHES = 40.0f;
  // smaller differences are no difference (rounding in the file)
  constexpr float SAME_SCALE = 0.0005f;
  constexpr float SAME_SHIFT_INCHES = 0.002f;

  // compares a profile read from a shape with the default profile
  Shape fromProfiles(const AvatarProfile::Profile& shape, const AvatarProfile::Profile& defaults);

  // reads a shape XML on top of the default profile; error empty when it worked
  QString read(const QByteArray& xml, Source source, const QString& fileName, Shape& out);

  // the status line after a shape was put on the figure
  QString message(const Shape& shape);
}

#endif
