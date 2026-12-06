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
 *                      [--no-floor] [--no-plant-hands]
 *        motion2sl_bvh --floor-only input-folder output-folder
 *        motion2sl_bvh --plant-hands-only input-folder output-folder [--limits SL.lim]
 *        motion2sl_bvh --report folder
 *        motion2sl_bvh --hands-report folder
 *
 * The last step of a conversion puts the body on the floor (src/floorfit.h):
 * the retarget stands the first frame of the source at standing height, so a
 * clip that starts crouched, kneeling or on the floor would float without it.
 * --no-floor leaves it out. After it, a clip on all fours (a crawl) gets its
 * hands put on the floor (src/handplant.h); --no-plant-hands leaves that out.
 *
 * --plant-hands-only takes files already on the Second Life skeleton and only
 * puts the hands of the all-fours frames on the floor; a file that is never
 * on all fours, or whose hands already touch the floor, is copied unchanged.
 * --hands-report writes nothing: for every file on all fours it says how high
 * the hands are above the floor and how fast a resting hand slides.
 *
 * --floor-only takes files that are already on the Second Life skeleton (for
 * example a library converted before the floor step existed) and only puts
 * the body on the floor; files already within FloorFit::TOLERANCE of the
 * floor are copied unchanged. --report writes nothing: it measures every file
 * of the folder and says whether it floats, sinks or stands on the floor, and
 * counts each kind at the end.
 *
 * One line per file goes to stdout ("made", "skipped" or "FAILED" with the
 * reason; with --report "floats", "sinks" or "on the floor"), and a count at
 * the end. The exit code is 0 when no file failed, 1 when at least one failed
 * and 2 for a bad command line.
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
#include <cmath>

#include "animfile.h"
#include "floorfit.h"
#include "footlock.h"
#include "handplant.h"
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
                    " [--smooth] [--foot-lock] [--in-place] [--loop-seam] [--no-start-pose] [--first-frame-rest] [--no-floor]"
                    " [--no-plant-hands]\n"
                    "       motion2sl_bvh --floor-only input-folder output-folder\n"
                    "       motion2sl_bvh --plant-hands-only input-folder output-folder [--limits SL.lim]\n"
                    "       motion2sl_bvh --report folder\n"
                    "       motion2sl_bvh --hands-report folder\n";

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

  // every .bvh file below a folder, in a fixed order
  QStringList bvhFiles(const QDir& dir)
  {
    QStringList files;
    QDirIterator it(dir.absolutePath(),QStringList() << "*.bvh" << "*.BVH",QDir::Files,QDirIterator::Subdirectories);
    while(it.hasNext()) files.append(it.next());
    std::sort(files.begin(),files.end());
    files.erase(std::unique(files.begin(),files.end()),files.end());
    return files;
  }

  // --report: floats, sinks or on the floor, per file and counted
  int reportFolder(const QString& folder,QTextStream& out,QTextStream& err)
  {
    const QDir dir(folder);
    if(!dir.exists())
    {
      err << "No such folder: " << folder << "\n";
      return 2;
    }
    int floating=0,sinking=0,onFloor=0,failed=0;
    QByteArray bytes;
    for(const QString& file : bvhFiles(dir))
    {
      const QString relative=dir.relativeFilePath(file);
      QString problem;
      FloorFit::Measure m;
      if(!readFile(file,bytes)) problem=QStringLiteral("cannot read the file");
      else
      {
        const AnimFile::Result parsed=AnimFile::parseBvh(bytes);
        if(!parsed.ok()) problem=QStringLiteral("not a BVH file that can be read: ")+parsed.error;
        else
        {
          m=FloorFit::measure(*parsed.animation,1);
          if(!m.ok()) problem=m.error;
        }
      }
      if(!problem.isEmpty())
      {
        failed++;
        out << "FAILED " << relative << ": " << problem << "\n";
        continue;
      }
      const QString where=QStringLiteral(" (lowest: ")+m.lowestPart+QStringLiteral(", frame ")+QString::number(m.lowestFrame+1)+")";
      if(m.floating())
      {
        floating++;
        out << "floats " << relative << ": " << QString::number(m.gap,'f',1) << " inches above the floor" << where << "\n";
      }
      else if(m.sinking())
      {
        sinking++;
        out << "sinks " << relative << ": " << QString::number(-m.gap,'f',1) << " inches under the floor" << where << "\n";
      }
      else
      {
        onFloor++;
        out << "on the floor " << relative << where << "\n";
      }
      out.flush();
    }
    out << "Finished: " << floating << " float, " << sinking << " sink, " << onFloor << " on the floor, " << failed
        << " failed (more than " << QString::number(FloorFit::TOLERANCE,'f',1) << " inch counts)\n";
    return failed>0 ? 1 : 0;
  }

  // --hands-report: for each file on all fours, how high the hands are and how they slide
  int handsReport(const QString& folder,QTextStream& out,QTextStream& err)
  {
    const QDir dir(folder);
    if(!dir.exists())
    {
      err << "No such folder: " << folder << "\n";
      return 2;
    }
    int crawls=0,inAir=0,failed=0,other=0;
    QByteArray bytes;
    for(const QString& file : bvhFiles(dir))
    {
      const QString relative=dir.relativeFilePath(file);
      QString problem;
      HandPlant::Measure m;
      if(!readFile(file,bytes)) problem=QStringLiteral("cannot read the file");
      else
      {
        const AnimFile::Result parsed=AnimFile::parseBvh(bytes);
        if(!parsed.ok()) problem=QStringLiteral("not a BVH file that can be read: ")+parsed.error;
        else
        {
          m=HandPlant::measure(*parsed.animation,1);
          if(!m.ok()) problem=m.error;
        }
      }
      if(!problem.isEmpty())
      {
        failed++;
        out << "FAILED " << relative << ": " << problem << "\n";
        continue;
      }
      if(!m.onAllFours()) { other++; continue; }
      crawls++;
      const bool air=m.handGap>FloorFit::TOLERANCE;
      if(air) inAir++;
      out << (air ? "hands in the air " : "hands on the floor ") << relative << ": " << m.allFoursFrames << " of " << m.frames
          << " frames on all fours, hands " << QString::number(m.handGap,'f',1) << " inches up, resting hand slides "
          << QString::number(m.handSlide,'f',1) << " inches a second\n";
      out.flush();
    }
    out << "Finished: " << crawls << " on all fours (" << inAir << " with the hands in the air), " << other
        << " never on all fours, " << failed << " failed\n";
    return failed>0 ? 1 : 0;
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
  bool floorOnly=false,report=false,handsOnly=false,handsReportOnly=false;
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
    else if(a=="--no-floor") options.floor=false;
    else if(a=="--no-plant-hands") options.plantHands=false;
    else if(a=="--floor-only") floorOnly=true;
    else if(a=="--plant-hands-only") handsOnly=true;
    else if(a=="--hands-report") handsReportOnly=true;
    else if(a=="--report") report=true;
    else if(a.startsWith("--"))
    {
      err << "Bad option: " << a << "\n" << USAGE;
      return 2;
    }
    else positional.append(a);
  }
  if(handsReportOnly)
  {
    if(positional.size()!=1 || floorOnly || handsOnly || report)
    {
      err << USAGE;
      return 2;
    }
    return handsReport(positional[0],out,err);
  }
  if(report)
  {
    if(positional.size()!=1 || floorOnly || handsOnly)
    {
      err << USAGE;
      return 2;
    }
    return reportFolder(positional[0],out,err);
  }
  if(positional.size()!=2 || skeletonPath.isEmpty() || (floorOnly && handsOnly))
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
  // the hands keep inside the joint limits when the file is there
  else if(!limitsPath.isEmpty() && readFile(limitsPath,bytes)) options.limits=FootLock::parseLimits(bytes);

  // every .bvh file below the input folder, in a fixed order
  QStringList files=bvhFiles(inDir);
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
    else if(floorOnly)
    {
      const AnimFile::Result parsed=AnimFile::parseBvh(bytes);
      double shift=0.0;
      MotionCleanup::Result fitted;
      if(!parsed.ok()) problem=QStringLiteral("not a BVH file that can be read: ")+parsed.error;
      else
      {
        const FloorFit::Measure m=FloorFit::measure(*parsed.animation,1);
        if(!m.ok()) problem=m.error;
        else if(std::abs(m.gap)<=FloorFit::TOLERANCE) fitted.animation=*parsed.animation;
        else fitted=FloorFit::fit(*parsed.animation,1,&shift);
        if(problem.isEmpty() && !fitted.ok()) problem=fitted.error;
      }
      if(problem.isEmpty())
      {
        const bool same=shift==0.0;
        const QByteArray written=same ? bytes : AnimFile::write(*fitted.animation);
        if(!QDir().mkpath(QFileInfo(target).absolutePath()) || !writeFile(target,written))
          problem=QStringLiteral("cannot write ")+target;
        else
        {
          made++;
          if(same) out << "made " << relative << " (already on the floor, copied)\n";
          else out << "made " << relative << " (hip moved " << (shift>0 ? "up " : "down ") << QString::number(std::abs(shift),'f',1)
                   << " inches)\n";
        }
      }
    }
    else if(handsOnly)
    {
      const AnimFile::Result parsed=AnimFile::parseBvh(bytes);
      MotionCleanup::Result planted;
      double bend=0.0;
      bool same=true;
      if(!parsed.ok()) problem=QStringLiteral("not a BVH file that can be read: ")+parsed.error;
      else
      {
        const HandPlant::Measure m=HandPlant::measure(*parsed.animation,1);
        if(!m.ok()) problem=m.error;
        else if(m.onAllFours() && m.handGap>FloorFit::TOLERANCE)
        {
          HandPlant::Options plant;
          plant.limits=options.limits;
          planted=HandPlant::plant(*parsed.animation,plant,&bend);
          if(!planted.ok()) problem=planted.error;
          else same=false;
        }
      }
      if(problem.isEmpty())
      {
        const QByteArray written=same ? bytes : AnimFile::write(*planted.animation);
        if(!QDir().mkpath(QFileInfo(target).absolutePath()) || !writeFile(target,written))
          problem=QStringLiteral("cannot write ")+target;
        else
        {
          made++;
          if(same) out << "made " << relative << " (hands not in the air on all fours, copied)\n";
          else out << "made " << relative << " (hands put on the floor, back bent up to " << QString::number(bend,'f',0)
                   << " degrees)\n";
        }
      }
    }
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
