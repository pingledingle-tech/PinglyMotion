/*
 * PinglyMotion - fuzz target for pinglyscript's test files (audit 5 Dec finding 4)
 *
 * `pinglyscript run --test t.json` and `pinglyscript crawl --test t.json`
 * (docs/SCRIPT_CLI.md, WP-08 and WP-29) read a JSON test file: the inputs, the
 * expectations, the objects with their scripts ("file" names a script next to
 * the test file), "log_types", "rlv", "entry", "textbox" and the crawl limits.
 * People share these files, and an AI client writes them.
 *
 * Every input is written as a test file into a folder that also holds the small
 * scripts of tests/pinglyscript/, then run end to end through the tool's own
 * function (pinglyscriptRun, the same code as the command-line program and the
 * Script Lab web page):
 *
 *   - pinglyscript run --json --test <file> (with one of the scripts on the
 *     command line when the file has no "objects");
 *   - pinglyscript crawl --json --max-runs 4 --test <file>.
 *
 * The exit code is 0, 1 or 2; unless the command line was refused (2) the
 * answer is one JSON object whose "passed" matches the exit code and whose
 * findings all have a severity, a code and a message. Nothing may crash.
 *
 * An input whose "file" names anything but a plain file name is left out: the
 * tool reads the file a test file names, wherever it is (a real test file is the
 * user's own), and the fuzzer must not read the machine's files.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include <cstdlib>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "cli/pinglyscript.h"

#ifndef FUZZ_SCRIPT_DIR
#error FUZZ_SCRIPT_DIR must name tests/pinglyscript
#endif

namespace
{

void check(bool ok)
{
  if (!ok) abort();
}

void quiet(QtMsgType type, const QMessageLogContext&, const QString& message)
{
  if (type == QtFatalMsg)
  {
    fprintf(stderr, "%s\n", qPrintable(message));
    abort();
  }
}

QTemporaryDir* g_folder = nullptr;
QString g_testFile;
QStringList g_scripts;

// false when a "file" anywhere in the value names more than a plain file name in the folder
bool plainFiles(const QJsonValue& value)
{
  if (value.isArray())
  {
    for (const QJsonValue& v : value.toArray()) if (!plainFiles(v)) return false;
  }
  else if (value.isObject())
  {
    const QJsonObject object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it)
    {
      if (it.key() == QLatin1String("file") && it.value().isString())
      {
        const QString name = it.value().toString();
        if (name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\')) || name.contains(QLatin1Char(':')) ||
            name == QLatin1String(".") || name == QLatin1String("..") || name.startsWith(QLatin1Char('-')))
          return false;
      }
      if (!plainFiles(it.value())) return false;
    }
  }
  return true;
}

// one command: exit code and the JSON answer
void runCommand(const QStringList& arguments)
{
  QString output;
  const int code = pinglyscriptRun(arguments, &output);
  check(code == 0 || code == 1 || code == 2);
  check(!output.isEmpty());
  if (code == 2) return;
  QJsonParseError error;
  const QJsonDocument answer = QJsonDocument::fromJson(output.toUtf8(), &error);
  check(error.error == QJsonParseError::NoError && answer.isObject());
  const QJsonObject o = answer.object();
  check(o.value("passed").isBool() && o.value("passed").toBool() == (code == 0));
  check(o.value("command").toString() == arguments.first());
  for (const QJsonValue& f : o.value("findings").toArray())
  {
    const QJsonObject finding = f.toObject();
    check(!finding.value("severity").toString().isEmpty());
    check(!finding.value("code").toString().isEmpty());
    check(!finding.value("message").toString().isEmpty());
  }
}

} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
  qInstallMessageHandler(quiet);
  static QCoreApplication app(*argc, *argv);
  g_folder = new QTemporaryDir();
  check(g_folder->isValid());
  // the scripts the test files of tests/pinglyscript/ name, so "file" finds them
  const QDir source(QStringLiteral(FUZZ_SCRIPT_DIR));
  for (const QString& name : source.entryList({"*.lsl", "*.luau"}, QDir::Files, QDir::Name))
  {
    check(QFile::copy(source.filePath(name), QDir(g_folder->path()).filePath(name)));
    g_scripts << QDir(g_folder->path()).filePath(name);
  }
  check(!g_scripts.isEmpty());
  g_testFile = QDir(g_folder->path()).filePath(QStringLiteral("fuzz_test.json"));
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  const QByteArray bytes(reinterpret_cast<const char*>(data), static_cast<int>(size));
  const QJsonDocument doc = QJsonDocument::fromJson(bytes);
  if (!doc.isNull() && !plainFiles(doc.isObject() ? QJsonValue(doc.object()) : QJsonValue(doc.array()))) return 0;
  QFile file(g_testFile);
  check(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
  check(file.write(bytes) == bytes.size());
  file.close();

  // a test file without "objects" takes its script from the command line: one of the scripts, chosen by the input
  QStringList script;
  if (!doc.isObject() || !doc.object().contains("objects"))
    script << g_scripts.at(int(size % size_t(g_scripts.size())));

  runCommand(QStringList{"run", "--json", "--test", g_testFile} + script);
  runCommand(QStringList{"crawl", "--json", "--max-runs", "4", "--test", g_testFile} + script);
  return 0;
}
