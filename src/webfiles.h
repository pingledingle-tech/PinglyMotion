/*
 * PinglyMotion - files in and out of the browser (the web build, WP-05 part 3)
 *
 * A web page cannot read or write the user's folders. The browser lets the user pick a file
 * (an upload: its name and its bytes) and hands a file back as a download. The program's file
 * features read and write files by path, so an upload is first written into the browser's own
 * memory file system and the feature opens that path; a save or an export writes into the same
 * memory, then the browser downloads the file (docs/DEV.md, "Web-ready code", rule 2).
 *
 * On the desktop nothing here is used by the program: its own file dialogs pick real files.
 * The functions build there too, so the tests check them (tests/webfiles).
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef WEBFILES_H
#define WEBFILES_H

#include <QByteArray>
#include <QString>

#include <functional>

class QObject;

namespace WebFiles
{
  // the biggest upload kept; every importer then checks its own, smaller limit
  constexpr qint64 MAX_UPLOAD_BYTES=128*1024*1024;

  // the part of a picked name that is used: the last part only (no folders), no control
  // characters, at most 120 characters; "file" when nothing is left
  QString safeName(const QString& name);

  // the folders in the memory file system that uploads and downloads go to
  QString uploadFolder();
  QString downloadFolder();

  struct Stored
  {
    QString path;
    QString error;
    bool ok() const { return error.isEmpty(); }
  };

  // writes an upload into uploadFolder() under its safe name; a file with that name is replaced
  Stored storeUpload(const QString& name,const QByteArray& bytes);

  // where a save or an export writes before it is downloaded: downloadFolder() plus the file
  // name of the suggestion
  QString downloadPath(const QString& suggested);

  // the browser downloads the file at path under its own name (only the web build does anything);
  // an empty text when it worked, otherwise why not
  QString offerDownload(const QString& path);

  // the browser's file picker (web build): the picked file is stored with storeUpload() and done()
  // gets its path. Nothing happens when the user cancels, when the context object is gone by then,
  // or when the file cannot be stored (done() gets an empty path and the error then).
  void pickFile(const QString& filter,QObject* context,
                const std::function<void(const QString& path,const QString& error)>& done);
}

#endif
