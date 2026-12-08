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

#include <memory>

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
    // the whole shape as the measuring commands of the control API use it (WP-26 part 2,
    // src/controlapibody.cpp); its source names where it came from
    std::shared_ptr<const AvatarProfile::Profile> profile;
    // the shape XML it was read from (the named body list, src/bodylist.h, keeps it)
    QByteArray xml;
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

  // ---- WP-26 part 2: the shape taken in the window is remembered for the next start ----
  //
  // One file on the user's own computer, body_shape.json next to the settings file
  // (QSettings, IniFormat, UserScope): {"version":1,"source":"aurora"|"file","file":<name
  // without folders>,"left_out":n,"xml":<the shape XML>}. It never leaves the computer, and
  // Default body shape deletes it.

  // where the file is
  QString rememberedPath();
  // keeps this shape XML for the next start (replacing the one kept before); error empty when it worked
  QString remember(const QByteArray& xml, Source source, const QString& fileName, int leftOut);
  // reads the kept shape back; false when none is kept, with error set when one is kept but
  // cannot be used (the file is then left alone, so a newer version may still read it)
  bool recall(Shape& out, QString* error = nullptr);
  // the file may be at most this big: the XML may be up to MAX_SHAPE_BYTES, and JSON escaping can make it a little longer
  constexpr qint64 RECALL_LIMIT = qint64(AvatarProfile::MAX_SHAPE_BYTES) * 2 + 4096;
  // what recall() does with the bytes of the file (also the fuzz target fuzz_bodyshape); false with error set when they cannot be used
  bool recallFrom(const QByteArray& bytes, Shape& out, QString* error = nullptr);
  // forgets the kept shape (Default body shape)
  void forget();
  // the status line at start when the kept shape is put on the figure again
  QString recalledMessage(const Shape& shape);
}

#endif
