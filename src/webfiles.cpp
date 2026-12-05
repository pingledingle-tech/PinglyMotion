/*
 * PinglyMotion - files in and out of the browser (the web build, WP-05 part 3)
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "webfiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>

namespace WebFiles
{

QString safeName(const QString& name)
{
  // a browser gives only a name, but a path is cut off anyway: the last part after / or \ counts
  QString last=name;
  const qsizetype slash=qMax(last.lastIndexOf(QLatin1Char('/')),last.lastIndexOf(QLatin1Char('\\')));
  if(slash>=0) last=last.mid(slash+1);
  QString clean;
  for(const QChar c : last)
    if(c.unicode()>=32 && c!=QChar(0x7f)) clean+=c;
  clean=clean.trimmed();
  if(clean.size()>120) clean=clean.right(120);
  // "." and ".." name folders, not files
  if(clean.isEmpty() || clean==QLatin1String(".") || clean==QLatin1String(".."))
    clean=QStringLiteral("file");
  return clean;
}

QString uploadFolder()
{
  return QDir(QDir::tempPath()).filePath(QStringLiteral("pinglymotion-uploads"));
}

QString downloadFolder()
{
  return QDir(QDir::tempPath()).filePath(QStringLiteral("pinglymotion-downloads"));
}

Stored storeUpload(const QString& name,const QByteArray& bytes)
{
  Stored stored;
  if(bytes.size()>MAX_UPLOAD_BYTES)
  {
    stored.error=QCoreApplication::translate("WebFiles","This file is too big to open in the browser.");
    return stored;
  }
  if(!QDir().mkpath(uploadFolder()))
  {
    stored.error=QCoreApplication::translate("WebFiles","The browser has no room for the file.");
    return stored;
  }
  const QString path=QDir(uploadFolder()).filePath(safeName(name));
  QSaveFile out(path);
  if(!out.open(QIODevice::WriteOnly) || out.write(bytes)!=bytes.size() || !out.commit())
  {
    stored.error=QCoreApplication::translate("WebFiles","The browser has no room for the file.");
    return stored;
  }
  stored.path=path;
  return stored;
}

QString downloadPath(const QString& suggested)
{
  QDir().mkpath(downloadFolder());
  return QDir(downloadFolder()).filePath(safeName(QFileInfo(suggested).fileName()));
}

QString offerDownload(const QString& path)
{
  QFile written(path);
  if(!written.open(QIODevice::ReadOnly)) return written.errorString();
#ifdef Q_OS_WASM
  const QByteArray bytes=written.readAll();
  // the test of the web build (tools/web/files.mjs) waits for this line
  qInfo("Web download: %s (%lld bytes)",qUtf8Printable(QFileInfo(path).fileName()),static_cast<long long>(bytes.size()));
  QFileDialog::saveFileContent(bytes,QFileInfo(path).fileName());
#endif
  return QString();
}

void pickFile(const QString& filter,QObject* context,
              const std::function<void(const QString& path,const QString& error)>& done)
{
  const QPointer<QObject> guard(context);
  QFileDialog::getOpenFileContent(filter,[guard,done](const QString& fileName,const QByteArray& content)
  {
    if(fileName.isEmpty() || !guard) return;
    const Stored stored=storeUpload(fileName,content);
    if(stored.ok())
      qInfo("Web upload: %s (%lld bytes)",qUtf8Printable(QFileInfo(stored.path).fileName()),static_cast<long long>(content.size()));
    done(stored.path,stored.error);
  });
}

}
