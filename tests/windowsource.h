// The main window's source is split into several files by what each part does
// (pinglymotionwindow.cpp and pinglymotionwindow{build,view,joints,scene,fields}.cpp). The tests that
// check the window's code by reading its text read all six through this header, in the
// order below, so what they look for does not depend on which file a function is in.
#pragma once

#include <QFile>
#include <QFileInfo>
#include <QString>

namespace WindowSource
{
  // mainFile: the path of pinglymotionwindow.cpp; the other parts are in the same folder
  inline QString read(const QString& mainFile)
  {
    const QString folder = QFileInfo(mainFile).absolutePath();
    QString text;
    for (const char* name : {"pinglymotionwindow.cpp", "pinglymotionwindowbuild.cpp", "pinglymotionwindowview.cpp",
                             "pinglymotionwindowjoints.cpp", "pinglymotionwindowscene.cpp", "pinglymotionwindowfields.cpp"})
    {
      QFile file(folder + QLatin1Char('/') + QLatin1String(name));
      if (!file.open(QIODevice::ReadOnly)) return QString();
      text += QString::fromUtf8(file.readAll());
      text += QLatin1Char('\n');
    }
    return text;
  }
}

// The 3D view's source is split the same way (animationview.cpp and animationview{input,draw,select}.cpp).
// Tests that read the view's code read all four through ViewSource::read, in the order below.
namespace ViewSource
{
  // viewFile: the path of animationview.cpp; the other parts are in the same folder
  inline QString read(const QString& viewFile)
  {
    const QString folder = QFileInfo(viewFile).absolutePath();
    QString text;
    for (const char* name : {"animationview.cpp", "animationviewinput.cpp", "animationviewdraw.cpp", "animationviewselect.cpp"})
    {
      QFile file(folder + QLatin1Char('/') + QLatin1String(name));
      if (!file.open(QIODevice::ReadOnly)) return QString();
      text += QString::fromUtf8(file.readAll());
      text += QLatin1Char('\n');
    }
    return text;
  }
}
