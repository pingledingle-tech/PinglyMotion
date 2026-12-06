/***************************************************************************
 *   Copyright (C) 2006 by Zi Ree                                          *
 *   Zi Ree @ SecondLife                                                   *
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

#include <algorithm>

#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include "versionnumber.h"

VersionNumber::VersionNumber(const QString& versionNumber) :
  m_versionNumber(versionNumber),
  m_isValid(true)
{
  // the dots are real dots, not "any character" (issue 252)
  QRegularExpression regularExpression("^(0|([1-9][0-9]*))\\.(0|([1-9][0-9]*))(\\.(0|([1-9][0-9]*)))*$");
  auto matchResult = regularExpression.match(m_versionNumber);
  if (!matchResult.hasMatch())
  {
    m_versionNumber = "0.0";
    m_isValid = false;
  }
}

VersionNumber::~VersionNumber()
{
}

const QString& VersionNumber::toString() const
{
  return m_versionNumber;
}

bool VersionNumber::isValid() const
{
  return m_isValid;
}

namespace
{
  // compares two parts made of digits only (the constructor checks there are no leading zeros), at any
  // length: a longer part is the bigger number, else digit by digit. Before, toUShort() read a part over
  // 65535 as 0, so 0.70000 counted as older than 0.1 (old finding R1a-07).
  int comparePart(const QString& lhs, const QString& rhs)
  {
    if (lhs.size() != rhs.size()) return lhs.size() < rhs.size() ? -1 : 1;
    const int order = lhs.compare(rhs);
    return order < 0 ? -1 : (order > 0 ? 1 : 0);
  }

  bool isZero(const QString& part)
  {
    return part == QLatin1String("0");
  }
}

int VersionNumber::compare(const VersionNumber& rhs) const
{
  const QStringList lhsTokens = m_versionNumber.split(QLatin1Char('.'));
  const QStringList rhsTokens = rhs.toString().split(QLatin1Char('.'));
  const int common = int(std::min(lhsTokens.size(), rhsTokens.size()));
  for (int i = 0; i < common; ++i)
  {
    const int order = comparePart(lhsTokens.at(i), rhsTokens.at(i));
    if (order != 0) return order;
  }
  // 1.2 and 1.2.0 are the same version; 1.2.1 is newer than 1.2
  for (int i = common; i < lhsTokens.size(); ++i)
    if (!isZero(lhsTokens.at(i))) return 1;
  for (int i = common; i < rhsTokens.size(); ++i)
    if (!isZero(rhsTokens.at(i))) return -1;
  return 0;
}
