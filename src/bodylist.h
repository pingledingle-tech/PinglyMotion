/*
 * PinglyMotion - the named body list (View > Body, after the body shape of WP-26)
 *
 * People who play more than one avatar, or one avatar with more than one mesh
 * body, need more than one body shape. Each body in this list has a name the
 * user chose (for example "Body A"), the shape XML it was made from (a file
 * saved with Appearance to XML, or what our Aurora build sent) and its own
 * hover table: one row per pose with the Second Life hover in cm and whether
 * the pose is on the ground. One click in View > Body puts a body's shape on
 * the figure (src/pinglymotionwindowbodies.cpp); the list and which body was
 * chosen are kept for the next start.
 *
 * One file on the user's own computer, bodies.json next to the settings file
 * (as body_shape.json, src/bodyshape.h):
 *
 *   {"version":1,"active":<name or "">,"bodies":[{"name":..,"source":"aurora"|"file",
 *    "file":<name without folders>,"left_out":n,"xml":<the shape XML>,
 *    "hover":[{"pose":..,"cm":..,"ground":true|false}]}]}
 *
 * It never leaves the computer. No Qt widgets in here; the window and the
 * dialog (src/bodylistdialog.h) use it, and fuzz_bodyshape reads it.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef BODYLIST_H
#define BODYLIST_H

#include <QByteArray>
#include <QList>
#include <QString>

#include "bodyshape.h"

namespace BodyList
{
  // at most this many bodies, this many hover rows a body, names this long
  constexpr int MAX_BODIES = 16;
  constexpr int MAX_HOVER_ROWS = 100;
  constexpr int MAX_NAME = 40;
  constexpr int MAX_POSE_NAME = 63;
  // a hover value is kept between these, in cm (Second Life's hover slider goes from -2 m to 2 m)
  constexpr double MIN_HOVER_CM = -200.0;
  constexpr double MAX_HOVER_CM = 200.0;
  // the file may be at most this big
  constexpr qint64 FILE_LIMIT = 48LL * 1024 * 1024;

  struct HoverRow
  {
    QString pose;
    double cm = 0;
    bool ground = false;
  };

  struct Body
  {
    QString name;
    BodyShape::Source source = BodyShape::Source::File;
    QString fileName;        // only for Source::File: the file's name without folders
    int leftOut = 0;
    QByteArray xml;          // the shape XML
    QList<HoverRow> hover;
  };

  struct List
  {
    QList<Body> bodies;
    QString active;          // the name of the body on the figure, empty when none of them

    int indexOf(const QString& name) const;       // -1 when not there (names are compared without case)
    int activeIndex() const { return indexOf(active); }
    bool isFull() const { return bodies.size() >= MAX_BODIES; }
  };

  // a name as it is kept: control characters out, spaces squeezed, at most MAX_NAME long
  QString cleanName(const QString& name);
  QString cleanPose(const QString& pose);
  double cleanHover(double cm);
  // why a name cannot be used for the body at index (-1: a new body); empty when it can
  QString nameProblem(const List& list, const QString& name, int index);
  // a free name made from the shape: its file name without .xml, or "Aurora body"; "(2)" and up when taken
  QString suggestedName(const List& list, const BodyShape::Shape& shape);

  // the index of a body with exactly this shape XML, or -1
  int indexOfShape(const List& list, const QByteArray& xml);
  // adds the shape as a new body with this name (cleaned) and an empty hover table; the index, or -1
  // with error set when the list is full or the name cannot be used
  int add(List& list, const QString& name, const BodyShape::Shape& shape, QString* error = nullptr);
  // reads a body's shape XML; error empty when it worked
  QString shapeOf(const Body& body, BodyShape::Shape& out);

  // the hover table as an AO notecard (BodyMeasure::notecard: name|hover in cm|stand or ground)
  QString notecard(const Body& body);

  // ---- kept for the next start ----
  QString path();
  QByteArray toJson(const List& list);
  // what load() does with the bytes of the file (also fuzz_bodyshape); false with error set when they cannot be used
  bool loadFrom(const QByteArray& bytes, List& out, QString* error = nullptr);
  // false when no list is kept, with error set when one is kept but cannot be used (the file is then left alone)
  bool load(List& out, QString* error = nullptr);
  // error empty when it worked; an empty list deletes the file
  QString save(const List& list);
}

#endif
