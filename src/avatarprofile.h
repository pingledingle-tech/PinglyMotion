/*
 * PinglyMotion - avatar profile: the body read from a Second Life shape XML
 * (WP-02, task B1)
 *
 * The program's own skeleton is the default Second Life skeleton. A real
 * avatar has other proportions, and its skin lies around the joints, so
 * measuring between joint centres (joint_positions) cannot say whether a knee
 * goes through the floor or a hand through a thigh. This module gives the
 * body measuring commands (src/bodymeasure.*) a body with volume:
 *
 * - The skeleton and the 26 collision volumes of avatar_skeleton.xml (from the
 *   Firestorm viewer, LGPL, in bin/data/firestorm): the default shape.
 * - A shape XML saved in the viewer (Develop > Avatar > Character Tests >
 *   Appearance to XML) replaces the bone positions and scales and the
 *   collision volumes with the avatar's own, and adds the joint_rig_info
 *   boxes: per bone a box around every mesh point that bone moves (clothes,
 *   hair and shoes included).
 *
 * The two limits used for measuring (docs/packages/WP-02, "Why B1 and B2"):
 * the collision volumes ("blue", ellipsoids) lie inside the skin, so two of
 * them overlapping is surely wrong; the rig boxes ("yellow") lie outside, so
 * two of them apart is surely free. Everything in between is uncertain.
 *
 * Only body data is kept from the file: no avatar name, no texture or mesh ids.
 * Parsing works on bytes (docs/DEV.md, "Web-ready code"); the caller reads the
 * file.
 *
 * Positions in the files are metres in Second Life's axes (x forward, y left,
 * z up). posed() gives metres in the program's axes (x the figure's left, y up,
 * z forward), so they can sit on the program's world transforms.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef AVATARPROFILE_H
#define AVATARPROFILE_H

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QQuaternion>
#include <QString>
#include <QStringList>
#include <QVector3D>

class Animation;
class BVHNode;

namespace AvatarProfile
{
  // a shape XML is about 100 to 400 KB; this leaves room for many attachments
  constexpr qint64 MAX_SHAPE_BYTES = 8 * 1024 * 1024;
  constexpr int MAX_ELEMENTS = 50000;

  // body part groups, used for the contact sets of hover and the floor report
  QStringList groupNames();            // feet, lower_legs, thighs, hips, torso, arms, hands, head, extra
  QString groupOfBone(const QString& slBone);

  struct Bone
  {
    QString name;                      // Second Life name, e.g. mKneeLeft
    QStringList aliases;               // e.g. lShin avatar_mKneeLeft
    int parent = -1;
    QVector3D pos;                     // relative to the parent, metres, Second Life axes
    QVector3D scale{1, 1, 1};
  };

  struct Volume
  {
    QString name;                      // e.g. L_LOWER_LEG
    int bone = -1;
    QVector3D pos;                     // relative to the bone, metres, Second Life axes
    QVector3D rot;                     // degrees around x, y, z
    QVector3D scale;                   // half sizes of the ellipsoid, metres
  };

  struct RigBox
  {
    int bone = -1;
    QVector3D min, max;                // in the bone's own space (bind pose), metres
    QVector3D tmin, tmax;              // in the pose it was saved in, from the avatar root
  };

  struct Param
  {
    int id = 0;
    QString name;
    double value = 0;
  };

  struct Profile
  {
    QString source;                    // "default" or the shape file's name
    bool fromShape = false;
    QList<Bone> bones;                 // parents before children
    QHash<QString, int> boneIndex;
    QList<Volume> volumes;
    QList<RigBox> rigBoxes;            // only bones that carry mesh
    QList<Param> params;               // shape sliders kept for the answer (height, hover, shoes)
    int jointOffsets = 0;              // bones moved by a rigged mesh (counted, not used)
    double pelvisFixup = 0;
    bool hasPelvisFixup = false;
    QStringList warnings;

    int bone(const QString& name) const { return boneIndex.value(name, -1); }
    const RigBox* rigBox(int bone) const;
  };

  // avatar_skeleton.xml (the default shape); error empty when it worked
  QString readSkeleton(const QByteArray& xml, Profile& out);
  // the default profile from bin/data/firestorm/avatar_skeleton.xml, read once
  const Profile& defaultProfile(QString* error = nullptr);
  // a shape XML on top of the default profile; error empty when it worked
  QString applyShape(const QByteArray& xml, const QString& fileName, Profile& inout);

  // the profile in plain numbers: sizes in centimetres, shoes, counts, notes
  QJsonObject summary(const Profile& profile);

  // ------------------------------------------------------------ the posed body

  // a shape in the program's axes, metres: an ellipsoid (collision volume) or a box (rig box)
  struct Shape
  {
    QString name;                      // volume name, or the bone name for a box
    QString bone;
    QString group;
    bool box = false;
    QVector3D centre;
    QVector3D axis[3];                 // unit axes
    float half[3] = {0, 0, 0};
    double mass = 0;                   // ellipsoid volume, for the centre of mass
  };

  struct Body
  {
    QList<Shape> blue;                 // one per collision volume, profile order
    QList<Shape> yellow;               // one per rig box, profile order
    QHash<QString, int> yellowOfBone;  // bone name to index in yellow
    QList<QVector3D> joints;           // one per profile bone
  };

  // how a profile sits on the program's skeleton, computed once per animation
  struct Fit
  {
    QList<BVHNode*> nodes;             // the program's joint for each profile bone, or nullptr
    QList<QVector3D> acc;              // accumulated scale per bone
    double shift = 0;                  // metres added to the hip height
    double standHip = 0;               // the program's hip height when standing straight, inches
    double floorBlue = 0;              // lowest point of the feet standing straight, metres
    double floorYellow = 0;
    bool hasYellow = false;
  };
  Fit fit(const Profile& profile, Animation* animation);

  // the body on a frame (0-based)
  Body posed(const Profile& profile, const Fit& fit, Animation* animation, int frame);
  // standing straight (every angle 0)
  Body standing(const Profile& profile, const Fit& fit, Animation* animation);

  // the lowest point of a shape (smallest y)
  double lowest(const Shape& shape);
  // the point of a shape furthest along a direction
  QVector3D support(const Shape& shape, const QVector3D& direction);
  // the gap between two shapes in metres; 0 when they touch or overlap
  double gap(const Shape& a, const Shape& b);
  // for two ellipsoids that overlap: how deep along the line between their centres
  // (negative), 0 when that line does not show it
  double overlapDepth(const Shape& a, const Shape& b);

  // Second Life axes (x forward, y left, z up) to the program's (x left, y up, z forward)
  inline QVector3D toProgram(const QVector3D& v) { return QVector3D(v.y(), v.z(), v.x()); }
}

#endif
