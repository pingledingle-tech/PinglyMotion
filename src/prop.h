/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree   *
 *   Zi Ree @ SecondLife   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.             *
 ***************************************************************************/

#ifndef PROP_H
#define PROP_H

/**
  @author Zi Ree
*/

#include <QColor>
#include <QStandardItem>

#include "meshmodel.h"

class Prop : public QStandardItem
{
  public:
    typedef enum
    {
      Box=0,
      Sphere=1,
      Cone=2,
      Torus=3,
      // the shape of a mesh file (WP-10 A1, src/meshfile.h), fitted into the prop's size like a box
      MeshShape=4
    } PropType;

    typedef enum
    {
      Normal=0,
      Highlighted=1,
      Selected=2
    } State;

    Prop(unsigned int propId,PropType propType,const QString& name, QSharedPointer<Mesh> mesh);
    ~Prop();

    int type() const;

    PropType propType() const;
    void setPropType(PropType propType);
    // another shape with its mesh (the Selected prop panel's Shape choice)
    void setShape(PropType propType, QSharedPointer<Mesh> mesh);
    // the mesh file of a MeshShape prop (an absolute path; empty for the other shapes). It stays
    // when the file cannot be read, so saving keeps it; the prop then shows a box.
    const QString& meshFile() const { return m_meshFile; }
    void setMeshFile(const QString& file) { m_meshFile = file; }
    // WP-10 A2: a MeshShape prop whose file is bound to the Second Life skeleton can be worn: the
    // view then draws it bent with the figure (src/wornmeshes.h), and its place, turn, size and
    // joint are not used while it is worn (as with rigged mesh in Second Life). It stays set when
    // the file cannot bend; the prop then shows standing still.
    bool worn() const { return m_worn; }
    void setWorn(bool worn) { m_worn = worn; }

    unsigned int id() const;
    const QString& name() const;
    unsigned int isAttached() const;

    const QVector3D& rotation() const;
    float xRotation() const;
    float yRotation() const;
    float zRotation() const;

    const QVector3D& position() const;
    float xPosition() const;
    float yPosition() const;
    float zPosition() const;

    const QVector3D& scale() const;
    float xScale() const;
    float yScale() const;
    float zScale() const;

    void setPosition(double xp,double yp,double zp);
    void setScale(double scx,double scy,double scz);
    void setRotation(double rx,double ry,double rz);

    void draw(State state) const;
    // WP-01 C2: drawn in this colour in place of the state's colour (the brief blink after a
    // click); an invalid colour draws as draw(state)
    void draw(State state, const QColor& flash) const;

    // Script Lab, lane 1 job E: a script can give the prim of the same name a colour and a
    // transparency, and the prop then shows them in place of its own colour. clearTint() gives the
    // prop its own colour back. Alpha 1 is solid, 0 is fully clear (as in Second Life).
    void setTint(const QColor& colour, float alpha);
    void clearTint();
    bool hasTint() const { return m_hasTint; }
    QColor tintColour() const { return m_tintColour; }
    float tintAlpha() const { return m_tintAlpha; }
    // the colour and alpha the prop is drawn with in the Normal state
    QColor drawColour() const;
    float drawAlpha() const;
    // the colour draw() uses for a state (and the blink colour, when valid)
    QColor stateColour(State state, const QColor& flash = QColor()) const;

    void attach(unsigned int where);

  private:
    PropType m_propType;
    unsigned int m_id;

    QString m_name;

    QVector3D m_rotation;
    QVector3D m_position;
    QVector3D m_scale;

    unsigned int m_attachmentPoint;
    QString m_meshFile;
    bool m_worn = false;

    MeshModel m_meshModel;

    bool m_hasTint = false;
    QColor m_tintColour;
    float m_tintAlpha = 1.0f;
};

#endif
