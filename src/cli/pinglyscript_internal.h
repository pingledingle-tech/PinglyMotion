/*
 * PinglyMotion - the pinglyscript command-line tool: what its source files share
 *
 * cli/pinglyscript.cpp has the commands check, rlv, run, scenario, capabilities, version and help, and the helpers below;
 * cli/pinglyscript_commands.cpp has crawl, compare and capabilities. They were one file until it passed about 1200 lines (code review of
 * 8 Dec 2026; docs/DEV.md). Everything here is in the namespace pscli, used only by the tool's own files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#pragma once

#include <QDir>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

#include "scriptlab/rlvbehaviours.h"
#include "scriptlab/rlvcommand.h"

namespace pscli
{
  extern const char* const SIMULATION_NOTE;
  extern const char* const LEVEL_SYNTAX;
  extern const char* const LEVEL_SOURCE;
  extern const char* const LEVEL_SIMULATED;
  extern const qint64 MAX_TEST_FILE_BYTES;
  extern const qint64 MAX_RLV_FILE_BYTES;
  extern const int MAX_EXPECTS;
  // where print writes: standard output, or the text of pinglyscriptRun's caller (the web page, WP-15)
  extern QString* outputSink;

  // ---- one finding ----

  struct Finding
  {
    QString file;
    int line = 0;       // 0: the whole file
    int column = 0;
    QString severity;   // "error" or "warning"
    QString code;       // stable, for example "compile", "unused-local", "rlv-unknown"
    QString message;
  };

  // ---- options ----

  struct Options
  {
    bool json = false;
    bool strict = false;
    QString test;
    QString objects;
    double seconds = -1.0;
    Rlv::Mode mode = Rlv::Mode::Rlva;
    bool modeGiven = false;   // --mode was on the command line (it wins over the test file's "mode")
    QString language;   // WP-20: "lsl" or "slua" for every file; empty: from the file name (.luau and .slua are SLua)
    QStringList files;
    QString error;
    // crawl (WP-29)
    QString entry;
    QStringList textBox;
    int maxRuns = 0;
    // run --seed (Test Center): the scripts run in a shuffled order with this seed, over the test file's order
    bool seedGiven = false;
    quint32 seed = 0;
    // run --chaos (WP-08 task 36): the test runs with chaos from this seed, the test file's own chaos faults or all of them
    bool chaosGiven = false;
    quint32 chaos = 0;
  };

  void print(const QString& text);
  void printJson(const QJsonObject& object);
  QString compact(const QJsonValue& value);
  QString findingLine(const Finding& f);
  QJsonObject findingJson(const Finding& f);
  int count(const QVector<Finding>& list, const QString& severity);
  QString plural(int n, const char* word);
  QString readText(const QString& path, qint64 limit, QString& text);
  QString displayName(const QString& path);
  bool isSlua(const Options& o, const QString& path);
  Options readOptions(const QStringList& args, const QStringList& allowed);
  int usageError(const QString& message);
  QString loadObjectFiles(QJsonObject& request, const QDir& base);
  QString takeTestMode(QJsonObject& request, const Options& o);
  int commandRun(const QStringList& args);
  QString versionLines();
  QJsonObject versionInfo();
  // cli/pinglyscript_commands.cpp
  int commandCrawl(const QStringList& args);
  int commandCompare(const QStringList& args);
  int commandCapabilities(const QStringList& args);
} // namespace pscli
