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

#ifdef __APPLE__
#include <OpenGL/gl.h>
#else
#include <GL/gl.h>
#endif

#include <QSharedPointer>
#include <QVector3D>

#include "constants.h"

#include "prop.h"
#include "scenestate.h"

Prop::Prop(unsigned int propId, PropType propType, const QString& newName, QSharedPointer<Mesh> mesh)
  : m_rotation(),
    m_position(),
    m_scale(),
    m_meshModel(mesh)
{
  m_id = propId;
  setPropType(propType);

  m_name = newName;
  setText(m_name);

  m_attachmentPoint = 0;
}

Prop::~Prop()
{
}

int Prop::type() const
{
  return static_cast<int>(Constants::ItemType::Prop);
}

Prop::PropType Prop::propType() const
{
  return m_propType;
}

void Prop::setPropType(PropType propType)
{
  m_propType = propType;
}

void Prop::setShape(PropType propType, QSharedPointer<Mesh> mesh)
{
  m_propType = propType;
  if (mesh) m_meshModel.setMesh(mesh);
}

unsigned int Prop::id() const
{
  return m_id;
}

const QString& Prop::name() const
{
  return m_name;
}

unsigned int Prop::isAttached() const
{
  return m_attachmentPoint;
}

const QVector3D& Prop::rotation() const
{
  return m_rotation;
}

float Prop::xRotation() const
{
  return m_rotation.x();
}

float Prop::yRotation() const
{
  return m_rotation.y();
}

float Prop::zRotation() const
{
  return m_rotation.z();
}

const QVector3D& Prop::position() const
{
  return m_position;
}

float Prop::xPosition() const
{
  return m_position.x();
}

float Prop::yPosition() const
{
  return m_position.y();
}

float Prop::zPosition() const
{
  return m_position.z();
}

const QVector3D& Prop::scale() const
{
  return m_scale;
}

float Prop::xScale() const
{
  return m_scale.x();
}

float Prop::yScale() const
{
  return m_scale.y();
}

float Prop::zScale() const
{
  return m_scale.z();
}

void Prop::setPosition(double xp,double yp,double zp)
{
  m_position.setX(xp);
  m_position.setY(yp);
  m_position.setZ(zp);
}

void Prop::setScale(double scx,double scy,double scz)
{
  m_scale.setX(scx);
  m_scale.setY(scy);
  m_scale.setZ(scz);
}

void Prop::setRotation(double rx,double ry,double rz)
{
  m_rotation.setX(rx);
  m_rotation.setY(ry);
  m_rotation.setZ(rz);
}

void Prop::draw(State state) const
{
  draw(state,QColor());
}

void Prop::draw(State state, const QColor& flash) const
{
  glEnable(GL_DEPTH_TEST);
  // lighting on: the shader lights the prop
  SceneState::setLighting(true);

  SceneState::pushMatrix();

  SceneState::translate(m_position.x(), m_position.y(), m_position.z());

  SceneState::rotate(m_rotation.x(), 1, 0, 0);
  SceneState::rotate(m_rotation.y(), 0, 1, 0);
  SceneState::rotate(m_rotation.z(), 0, 0, 1);

  // a tint from a script (lane 1 job E) replaces the prop's own colour; picked and hovered props
  // keep their colours so they can still be told apart, with the tint's transparency
  const float alpha=drawAlpha();
  // the 3D view blends already; turned on here only if it was off, and back off after
  const bool blendOn=alpha<1.0f && !glIsEnabled(GL_BLEND);
  if(blendOn) glEnable(GL_BLEND);
  const QColor colour=stateColour(state,flash);
  SceneState::setColor(colour.redF(), colour.greenF(), colour.blueF(), alpha);

  // each prop type has its own base sizes and positions; a mesh is fitted into the box -0.5..0.5
  // like the cube (src/meshfile.h), so it draws like a box
  if(m_propType == Box || m_propType == MeshShape)
  {
    SceneState::scale(m_scale.x(), m_scale.y(), m_scale.z());
    m_meshModel.draw();
  }
  else if(m_propType == Sphere)
  {
    SceneState::scale(m_scale.x() / 2, m_scale.y() / 2, m_scale.z() / 2);
    m_meshModel.draw();
  }
  else if(m_propType == Cone)
  {
    SceneState::translate(0,0,-5);
    SceneState::scale(m_scale.x() / 2, m_scale.y() / 2, m_scale.z() / 2);
    m_meshModel.draw();
  }
  else if(m_propType == Torus)
  {
    SceneState::scale(m_scale.x() / 4, m_scale.y() / 4, m_scale.z() / 2);
    m_meshModel.draw();
  }

  SceneState::popMatrix();
  if(blendOn) glDisable(GL_BLEND);
}

void Prop::setTint(const QColor& colour, float alpha)
{
  m_hasTint = true;
  m_tintColour = colour.isValid() ? colour.toRgb() : QColor(Qt::white);
  m_tintAlpha = qBound(0.0f, alpha, 1.0f);
}

void Prop::clearTint()
{
  m_hasTint = false;
  m_tintColour = QColor();
  m_tintAlpha = 1.0f;
}

QColor Prop::drawColour() const
{
  // the prop's own colour, as before tints existed
  return m_hasTint ? m_tintColour : QColor::fromRgbF(0.3f, 0.4f, 1.0f);
}

float Prop::drawAlpha() const
{
  return m_hasTint ? m_tintAlpha : 1.0f;
}

QColor Prop::stateColour(State state, const QColor& flash) const
{
  if(flash.isValid()) return flash;
  if(state==Normal) return drawColour();
  if(state==Highlighted) return QColor::fromRgbF(0.4f, 0.5f, 0.3f);
  return QColor::fromRgbF(0.6f, 0.3f, 0.3f);
}

void Prop::attach(unsigned int where)
{
  m_attachmentPoint = where;
  if(where)
  {
    setPosition(0,0,0);
  }
  else
  {
    setPosition(10,40,10);
  }
}
