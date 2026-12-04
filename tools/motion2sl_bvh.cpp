/*
 * PinglyMotion - motion2sl_bvh: turn a whole folder of BVH files from another
 * skeleton into Second Life BVH files (issue #18, wish "Kimodo batch").
 *
 * Every .bvh file in the input folder (and its subfolders) is imported onto
 * the Second Life skeleton of the program (bin/data/SLFemale.bvh) with the
 * same code as File > Import BVH from another skeleton and the import_motion
 * control command (src/motionimport.cpp): known skeletons such as NVIDIA
 * Kimodo's SOMA 77, Mixamo or CMU, or matching by joint names. The result is
 * written to the output folder with the same relative path and name. A file
 * that already exists in the output folder is not made again, so a stopped
 * run can be started again. It is built with the tests (target motion2sl_bvh)
 * and is not part of the program.
 *
 * Usage: motion2sl_bvh input-folder output-folder [--skeleton skeleton.bvh]
 *                      [--limits SL.lim] [--smooth] [--foot-lock] [--in-place]
 *                      [--loop-seam] [--no-start-pose] [--first-frame-rest]
 *
 * One line per file goes to stdout ("made", "skipped" or "FAILED" with the
 * reason), and a count at the end. The exit code is 0 when no file failed,
 * 1 when at least one failed and 2 for a bad command line.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include <algorithm>

#include "animfile.h"
#include "footlock.h"
#include "motionimport.h"
#include "retarget.h"

#ifndef PINGLYMOTION_DEFAULT_SKELETON
#define PINGLYMOTION_DEFAULT_SKELETON ""
#endif
#ifndef PINGLYMOTION_DEFAULT_LIMITS
#define PINGLYMOTION_DEFAULT_LIMITS ""
#endif

namespace
{
  const char* USAGE="Usage: motion2sl_bvh input-folder output-folder [--skeleton skeleton.bvh] [--limits SL.lim]"
                    " [--smooth] [--foot-lock] [--in-place] [--loop-seam] [--no-start-pose] [--first-frame-rest]\n";

  bool readFile(const QString& path,QByteArray& bytes)
  {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) return false;
    bytes=file.read(AnimFile::MAX_FILE_BYTES+1);
    return true;
  }

  // writes through a temporary file, so a stopped run never leaves half a file
  bool writeFile(const QString& path,const QByteArray& bytes)
  {
    const QString part=path+".part";
    QFile out(part);
    if(!out.open(QIODevice::WriteOnly|QIODevice::Truncate) || out.write(bytes)!=bytes.size())
    {
      out.remove();
      return false;
    }
    out.close();
    QFile::remove(path);
    return QFile::rename(part,path);
  }
}

int main(int argc,char** argv)
{
  QCoreApplication app(argc,argv);
  QTextStream out(stdout);
  QTextStream err(stderr);

  QStringList positional;
  QString skeletonPath=QStringLiteral(PINGLYMOTION_DEFAULT_SKELETON);
  QString limitsPath=QStringLiteral(PINGLYMOTION_DEFAULT_LIMITS);
  MotionImport::Options options;
  const QStringList args=app.arguments().mid(1);
  for(int i=0;i<args.size();i++)
  {
    const QString& a=args[i];
    if(a=="--skeleton" && i+1<args.size()) skeletonPath=args[++i];
    else if(a=="--limits" && i+1<args.size()) limitsPath=args[++i];
    else if(a=="--smooth") options.smooth=true;
    else if(a=="--foot-lock") options.footLock=true;
    else if(a=="--in-place") options.inPlace=true;
    else if(a=="--loop-seam") options.loopSeam=true;
    else if(a=="--no-start-pose") options.startPose=false;
    else if(a=="--first-frame-rest") options.firstFrameAsRest=true;
    else if(a.startsWith("--"))
    {
      err << "Bad option: " << a << "\n" << USAGE;
      return 2;
    }
    else positional.append(a);
  }
  if(positional.size()!=2 || skeletonPath.isEmpty())
  {
    err << USAGE;
    return 2;
  }

  const QDir inDir(positional[0]);
  if(!inDir.exists())
  {
    err << "No such folder: " << positional[0] << "\n";
    return 2;
  }
  const QDir outDir(positional[1]);
  if(QFileInfo(inDir.absolutePath())==QFileInfo(outDir.absolutePath()))
  {
    err << "The output folder must not be the input folder.\n";
    return 2;
  }

  QByteArray bytes;
  if(!readFile(skeletonPath,bytes))
  {
    err << "Cannot read the skeleton " << skeletonPath << "\n";
    return 2;
  }
  const AnimFile::Result skeleton=AnimFile::parseBvh(bytes);
  if(!skeleton.ok())
  {
    err << "Not a valid skeleton: " << skeleton.error << "\n";
    return 2;
  }
  if(options.footLock)
  {
    if(limitsPath.isEmpty() || !readFile(limitsPath,bytes))
    {
      err << "--foot-lock needs the joint limits file (--limits SL.lim).\n";
      return 2;
    }
    options.limits=FootLock::parseLimits(bytes);
  }

  // every .bvh file below the input folder, in a fixed order
  QStringList files;
  QDirIterator it(inDir.absolutePath(),QStringList() << "*.bvh" << "*.BVH",QDir::Files,QDirIterator::Subdirectories);
  while(it.hasNext()) files.append(it.next());
  std::sort(files.begin(),files.end());
  files.erase(std::unique(files.begin(),files.end()),files.end());
  // never read back what this run writes, when the output folder is inside the input folder
  const QString outPrefix=QDir::cleanPath(outDir.absolutePath())+"/";
  files.erase(std::remove_if(files.begin(),files.end(),[&](const QString& f){ return f.startsWith(outPrefix); }),files.end());

  int made=0,skipped=0,failed=0;
  for(const QString& file : files)
  {
    const QString relative=inDir.relativeFilePath(file);
    const QString target=outDir.absoluteFilePath(relative);
    if(QFileInfo::exists(target))
    {
      skipped++;
      out << "skipped " << relative << " (already made)\n";
      continue;
    }
    QString problem;
    if(!readFile(file,bytes)) problem=QStringLiteral("cannot read the file");
    else
    {
      const MotionImport::Result result=MotionImport::convert(bytes,*skeleton.animation,options);
      if(!result.ok()) problem=result.error;
      else
      {
        const QString check=Retarget::validate(*result.animation,true);
        if(!check.isEmpty()) problem=check;
        else if(!QDir().mkpath(QFileInfo(target).absolutePath()) || !writeFile(target,AnimFile::write(*result.animation)))
          problem=QStringLiteral("cannot write ")+target;
        else
        {
          made++;
          const QString from=result.direct ? QStringLiteral("Second Life")
                            : result.known!=Retarget::KnownSkeleton::None ? Retarget::knownSkeletonName(result.known)
                            : QStringLiteral("joint names");
          out << "made " << relative << " (" << from << ", " << result.animation->frames << " frames)\n";
        }
      }
    }
    if(!problem.isEmpty())
    {
      failed++;
      out << "FAILED " << relative << ": " << problem << "\n";
    }
    out.flush();
  }
  out << "Finished: " << made << " made, " << skipped << " skipped, " << failed << " failed, in " << outDir.absolutePath() << "\n";
  return failed>0 ? 1 : 0;
}
