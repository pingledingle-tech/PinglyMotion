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

#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <QStandardItem>

class QString;

class VersionNumber;

class Constants
{
  public:
    enum class ItemType
    {
      Prop = 1 + QStandardItem::UserType
    };

    Constants() = delete;

    static const QString buildDateTime();
    static const VersionNumber& versionNumber();
    static const QString versionNumberString();
    // the version the update check compares with: the release version with its -beta part
    // when this is a release build ("0.3.0-beta.2"), otherwise versionNumberString()
    static QString releaseVersion();
    static const QString buildNumber();
    static const QString updateChannel();
    // "0.4.0" for a release, otherwise "0.4.0 · PR #12 · 5085c90 · build 345" or "0.4.0 · dev · 5085c90"
    static const QString buildLabel();
    // the same from given parts (a build number of "0" or "" is left out)
    static QString composeBuildLabel(const QString& version, bool release, const QString& source,
                                     const QString& commit, const QString& build);
    // "PinglyMotion <build label> [<file name>]", the start of the main window's title; a path is cut to its file name
    static QString windowTitle(const QString& fileName);
    // the last part of a path ("/" or "\\"), as the title shows it
    static QString titleFileName(const QString& path);
    static const QString applicationName();
    static const QString organizationName();
    static const QString organizationDomain();

    static const QString pinglyMotionDataPath();
    static const QString defaultPosePath();
    static const QString limitsFilePath();
    static const QString maleBvhPath();
    static const QString femaleBvhPath();
    static const QString cubeMeshFilePath();
    static const QString torusMeshFilePath();

    static int keyWidth();
    static int keyHeight();
    static int lineHeight();
    static int leftStrut();
    // FIXME: find out at runtime
    static int numParts();
    // number of timeline tracks: position plus every node of the skeleton
    static void setNumParts(int parts);

  private:
    enum class UpdateChannel
    {
      Development = 0,
      Beta = 1,
      Release = 2
    };

    static const QString m_buildDateTime;
    static const VersionNumber m_versionNumber;
    static const QString m_buildNumber;
    static const UpdateChannel m_updateChannel;
    static const QString m_applicationName;
    static const QString m_pinglyMotionDataPath;
    static int m_numParts;
};

#endif
