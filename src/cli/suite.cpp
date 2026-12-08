/*
 * PinglyMotion - Pingly LSL/RLV Script Checker: "pinglyscript suite", the Test Center core (see suite.h)
 *
 *   pinglyscript suite [<folder>] [--changed] [--repeat N] [--seed N] [--junit <file>] [--store <folder>]
 *                      [--no-store] [--strict] [--mode rlva|rlv] [--json]
 *   pinglyscript suite [<folder>] --install-hook|--remove-hook [--strict] [--mode rlva|rlv]
 *
 * What it finds below the folder (hidden folders such as .git and .pinglytest are skipped):
 *   - every .lsl, .luau and .slua file: "check" (and "rlv" when a .lsl file holds an RLV line, "@ in quotes);
 *   - every <name>.pinglytest.json: "run --test", with <name>.lsl/.luau/.slua next to it or in the folder
 *     above it as its script when there is one;
 *   - every <name>.pinglycrawl.json: "crawl --test", with its script found the same way;
 *   - every .rlvtest: "scenario", against the folder named by "objects" in pinglysuite.json, else the
 *     scripts/ folder beside the scenario's folder (the RLV tools template), else the scenario's own folder.
 * An optional pinglysuite.json in the folder can give: exclude (paths or patterns to skip), expect_fail
 * (cases that must fail, such as teaching examples), objects, strict and mode.
 *
 * The store (<folder>/.pinglytest/, ignored by git through its own .gitignore) holds cache.json (the
 * result of each case under a key made from the tool's version, the command and the SHA-256 of every file
 * the case reads), runs/<time>.json (the whole answer of each run, the newest 20 kept), last.json and
 * last.junit.xml. --changed takes the result of a case whose key is in the cache instead of running it
 * again, so only what changed runs. --repeat N runs every test file N more times with the scripts in a
 * shuffled order (seeds --seed, --seed+1, ...) and fails a test whose answer changes with the order.
 *
 * --install-hook writes the optional git hook .git/hooks/pre-push of the working copy the folder is in (the
 * owner's yes, 8 Dec 2026): before each push from that computer it runs "pinglyscript suite . --changed" in
 * the folder and stops the push when a test fails. Nothing is installed by itself, an existing hook that
 * pinglyscript did not write is never changed, and --remove-hook takes ours away.
 *
 * The sandbox is a simulation with a simulated clock, not Second Life.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "cli/suite.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QCoreApplication>
#include <QSet>

#include <algorithm>

#include "cli/pinglyscript.h"
#include "cli/report_junit.h"

namespace suite
{
  namespace
  {
    const int MAX_CASES = 5000;          // the store and the answer stay small enough to read
    const int MAX_REPEAT = 100;
    const int KEEP_RUNS = 20;            // run files kept in .pinglytest/runs/
    const qint64 MAX_CONFIG_BYTES = 65536;
    const qint64 MAX_HASHED_BYTES = 64 * 1024 * 1024;   // a file larger than this is keyed by size and time
    const char* const CACHE_FORMAT = "pinglyscript-suite-cache-1";
    const char* const SIMULATION_NOTE =
      "Simulation: a sandbox with a simulated clock, not Second Life. Test the final scripts in Second Life too.";

    struct Options
    {
      QString folder;
      bool json = false;
      bool strict = false;
      bool changed = false;
      bool noStore = false;
      bool installHook = false;   // --install-hook: write the optional git pre-push hook, run nothing
      bool removeHook = false;    // --remove-hook: take it away again
      QString store;
      QString junit;
      QString mode;
      int repeat = 0;
      quint32 seed = 1;
      QString error;
    };

    struct Config
    {
      QStringList exclude;
      QStringList expectFail;
      QString objects;
      bool strict = false;
      QString mode;
      QString error;
    };

    struct Case
    {
      QString kind;          // check, rlv, run, crawl, scenario
      QString name;          // the main file, relative to the folder, with "/"
      QStringList args;      // the pinglyscript command line, paths as the user gave the folder
      QStringList keyArgs;   // the same with paths relative to the folder, for the cache key
      QStringList inputs;    // every file the case reads, relative to the folder
      bool expectFail = false;
      bool repeatable = false;   // a test file: --repeat runs it with shuffled orders
      QString shown;             // name as the user sees it (the folder as given, then the path inside it)
    };

    // ---- small helpers ----

    QString rel(const QDir& root, const QString& path) { return QDir::cleanPath(root.relativeFilePath(path)); }

    bool isScript(const QString& name)
    {
      const QString s = QFileInfo(name).suffix().toLower();
      return s == QLatin1String("lsl") || s == QLatin1String("luau") || s == QLatin1String("slua");
    }

    // a path pattern as in docs/work/README.md: * and ? stay inside one folder, ** crosses folders,
    // a pattern ending in / means everything below that folder
    QRegularExpression pattern(const QString& glob)
    {
      QString g = QDir::fromNativeSeparators(glob.trimmed());
      while (g.startsWith(QLatin1String("./"))) g = g.mid(2);
      if (g.endsWith(QLatin1Char('/'))) g += QLatin1String("**");
      QString re = QStringLiteral("^");
      for (int i = 0; i < g.size(); ++i)
      {
        const QChar c = g.at(i);
        if (c == QLatin1Char('*') && i + 1 < g.size() && g.at(i + 1) == QLatin1Char('*'))
        {
          ++i;
          if (i + 1 < g.size() && g.at(i + 1) == QLatin1Char('/')) { ++i; re += QLatin1String("(?:.*/)?"); }
          else re += QLatin1String(".*");
        }
        else if (c == QLatin1Char('*')) re += QLatin1String("[^/]*");
        else if (c == QLatin1Char('?')) re += QLatin1String("[^/]");
        else re += QRegularExpression::escape(QString(c));
      }
      re += QLatin1Char('$');
      return QRegularExpression(re);
    }

    bool matchesAny(const QVector<QRegularExpression>& patterns, const QString& path)
    {
      for (const QRegularExpression& p : patterns)
        if (p.match(path).hasMatch()) return true;
      return false;
    }

    QByteArray fileDigest(const QString& path)
    {
      QFile f(path);
      if (!f.exists()) return QByteArrayLiteral("missing");
      if (f.size() > MAX_HASHED_BYTES)
        return QByteArrayLiteral("large:") + QByteArray::number(f.size()) + ':' + QByteArray::number(QFileInfo(f).lastModified().toMSecsSinceEpoch());
      if (!f.open(QIODevice::ReadOnly)) return QByteArrayLiteral("unreadable");
      QCryptographicHash h(QCryptographicHash::Sha256);
      h.addData(&f);
      return h.result().toHex();
    }

    QString findingLine(const QJsonObject& f)
    {
      QString place = f.value("file").toString();
      if (f.value("line").toInt() > 0) place += QStringLiteral(":%1:%2").arg(f.value("line").toInt()).arg(qMax(1, f.value("column").toInt()));
      return QStringLiteral("%1: %2 %3: %4").arg(place, f.value("severity").toString(), f.value("code").toString(), f.value("message").toString());
    }

    QString plural(int n, const char* word)
    {
      return QStringLiteral("%1 %2%3").arg(n).arg(QLatin1String(word)).arg(n == 1 ? QString() : QStringLiteral("s"));
    }

    bool writeFile(const QString& path, const QByteArray& data)
    {
      QSaveFile f(path);
      if (!f.open(QIODevice::WriteOnly)) return false;
      f.write(data);
      return f.commit();
    }

    // ---- the command line and pinglysuite.json ----

    Options readOptions(const QStringList& args)
    {
      Options o;
      for (int i = 0; i < args.size(); ++i)
      {
        const QString& a = args.at(i);
        auto value = [&](QString& out) {
          if (i + 1 >= args.size()) { o.error = a + QStringLiteral(" needs a value."); return false; }
          out = args.at(++i);
          return true;
        };
        QString v;
        if (a == QLatin1String("--json")) o.json = true;
        else if (a == QLatin1String("--strict")) o.strict = true;
        else if (a == QLatin1String("--changed")) o.changed = true;
        else if (a == QLatin1String("--no-store")) o.noStore = true;
        else if (a == QLatin1String("--install-hook")) o.installHook = true;
        else if (a == QLatin1String("--remove-hook")) o.removeHook = true;
        else if (a == QLatin1String("--store")) { if (!value(o.store)) return o; }
        else if (a == QLatin1String("--junit")) { if (!value(o.junit)) return o; }
        else if (a == QLatin1String("--mode"))
        {
          if (!value(o.mode)) return o;
          if (o.mode != QLatin1String("rlva") && o.mode != QLatin1String("rlv")) { o.error = QStringLiteral("--mode must be rlva or rlv."); return o; }
        }
        else if (a == QLatin1String("--repeat"))
        {
          if (!value(v)) return o;
          bool ok = false;
          o.repeat = v.toInt(&ok);
          if (!ok || o.repeat < 1 || o.repeat > MAX_REPEAT) { o.error = QStringLiteral("--repeat must be a whole number from 1 to %1.").arg(MAX_REPEAT); return o; }
        }
        else if (a == QLatin1String("--seed"))
        {
          if (!value(v)) return o;
          bool ok = false;
          const qulonglong s = v.toULongLong(&ok);
          if (!ok || s > 4294967295ULL) { o.error = QStringLiteral("--seed must be a whole number from 0 to 4294967295."); return o; }
          o.seed = quint32(s);
        }
        else if (a.startsWith(QLatin1String("--")))
        {
          o.error = QStringLiteral("Unknown option %1 for suite. Options: --changed, --repeat, --seed, --junit, --store, --no-store, --strict, --mode, --json, --install-hook, --remove-hook.").arg(a.left(40));
          return o;
        }
        else if (o.folder.isEmpty()) o.folder = a;
        else { o.error = QStringLiteral("suite takes one folder."); return o; }
      }
      if (o.folder.isEmpty()) o.folder = QStringLiteral(".");
      if (o.noStore && (o.changed || !o.store.isEmpty())) o.error = QStringLiteral("--no-store cannot go with --changed or --store.");
      if (o.installHook && o.removeHook) o.error = QStringLiteral("give either --install-hook or --remove-hook, not both.");
      else if ((o.installHook || o.removeHook) && (o.changed || o.noStore || o.repeat > 0 || !o.store.isEmpty() || !o.junit.isEmpty() || o.json))
        o.error = QStringLiteral("--install-hook and --remove-hook take only the folder (and --strict or --mode for the hook's runs).");
      return o;
    }

    Config readConfig(const QDir& root)
    {
      Config c;
      QFile f(root.filePath(QStringLiteral("pinglysuite.json")));
      if (!f.exists()) return c;
      if (f.size() > MAX_CONFIG_BYTES) { c.error = QStringLiteral("pinglysuite.json is larger than 64 KiB."); return c; }
      if (!f.open(QIODevice::ReadOnly)) { c.error = QStringLiteral("pinglysuite.json cannot be read."); return c; }
      QJsonParseError pe;
      const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
      if (pe.error != QJsonParseError::NoError || !doc.isObject())
      {
        c.error = QStringLiteral("pinglysuite.json is not a JSON object (%1).").arg(pe.error != QJsonParseError::NoError ? pe.errorString() : QStringLiteral("not an object"));
        return c;
      }
      const QJsonObject o = doc.object();
      auto list = [&](const char* key, QStringList& out) {
        const QJsonValue v = o.value(QLatin1String(key));
        if (v.isUndefined()) return true;
        if (!v.isArray()) { c.error = QStringLiteral("pinglysuite.json: \"%1\" must be a list of paths or patterns.").arg(QLatin1String(key)); return false; }
        for (const QJsonValue& e : v.toArray())
        {
          if (!e.isString() || e.toString().trimmed().isEmpty()) { c.error = QStringLiteral("pinglysuite.json: \"%1\" must hold only paths or patterns.").arg(QLatin1String(key)); return false; }
          out << e.toString();
        }
        return true;
      };
      for (auto it = o.begin(); it != o.end(); ++it)
      {
        const QString k = it.key();
        if (k == QLatin1String("exclude") || k == QLatin1String("expect_fail") || k == QLatin1String("note")) continue;
        if (k == QLatin1String("objects"))
        {
          if (!it.value().isString()) { c.error = QStringLiteral("pinglysuite.json: \"objects\" must be a folder name."); return c; }
          c.objects = it.value().toString();
          const QString inside = QDir::cleanPath(c.objects);
          if (QDir::isAbsolutePath(inside) || inside.startsWith(QLatin1String("..")))
          {
            c.error = QStringLiteral("pinglysuite.json: \"objects\" must be a folder inside the tested folder.");
            return c;
          }
        }
        else if (k == QLatin1String("strict"))
        {
          if (!it.value().isBool()) { c.error = QStringLiteral("pinglysuite.json: \"strict\" must be true or false."); return c; }
          c.strict = it.value().toBool();
        }
        else if (k == QLatin1String("mode"))
        {
          c.mode = it.value().toString();
          if (c.mode != QLatin1String("rlva") && c.mode != QLatin1String("rlv")) { c.error = QStringLiteral("pinglysuite.json: \"mode\" must be \"rlva\" or \"rlv\"."); return c; }
        }
        else
        {
          c.error = QStringLiteral("pinglysuite.json: unknown key \"%1\". Keys: exclude, expect_fail, objects, strict, mode, note.").arg(k.left(40));
          return c;
        }
      }
      if (!list("exclude", c.exclude)) return c;
      list("expect_fail", c.expectFail);
      return c;
    }

    // ---- finding the cases ----

    void walk(const QDir& root, const QString& dir, QStringList& files, int& count)
    {
      const QFileInfoList entries = QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name);
      for (const QFileInfo& e : entries)
      {
        if (e.fileName().startsWith(QLatin1Char('.'))) continue;   // .git, .pinglytest, editor folders
        if (e.isDir())
        {
          if (e.isSymLink()) continue;   // no loops through links
          walk(root, e.filePath(), files, count);
        }
        else if (++count <= MAX_CASES * 4) files << e.filePath();
      }
    }

    // the script a test file belongs to: <name>.<ext> next to it or in the folder above it
    QString ownScript(const QString& testPath, const char* suffix)
    {
      const QFileInfo t(testPath);
      const QString base = t.fileName().left(t.fileName().size() - int(qstrlen(suffix)));
      const QStringList folders{t.path(), QFileInfo(t.path()).path()};
      for (const QString& folder : folders)
        for (const char* ext : {".lsl", ".luau", ".slua"})
        {
          const QString candidate = QDir(folder).filePath(base + QLatin1String(ext));
          if (QFileInfo(candidate).isFile()) return candidate;
        }
      return QString();
    }

    // every "file" a test file names (at the top, in objects and in scripts), relative to the test file's folder
    void fileRefs(const QJsonValue& v, QStringList& out, int depth = 0)
    {
      if (depth > 8) return;
      if (v.isArray())
        for (const QJsonValue& e : v.toArray()) fileRefs(e, out, depth + 1);
      else if (v.isObject())
      {
        const QJsonObject o = v.toObject();
        for (auto it = o.begin(); it != o.end(); ++it)
        {
          if (it.key() == QLatin1String("file") && it.value().isString()) out << it.value().toString();
          else if (it.key() == QLatin1String("objects") || it.key() == QLatin1String("scripts")) fileRefs(it.value(), out, depth + 1);
        }
      }
    }

    bool hasRlvLine(const QString& path)
    {
      QFile f(path);
      if (f.size() > 4 * 1024 * 1024 || !f.open(QIODevice::ReadOnly)) return false;
      return f.readAll().contains("\"@");
    }

    QVector<Case> findCases(const QDir& root, const QString& shown, const Options& o, const Config& c, QString& error)
    {
      QStringList files;
      int count = 0;
      walk(root, root.path(), files, count);
      QVector<QRegularExpression> exclude, expectFail;
      for (const QString& g : c.exclude) exclude << pattern(g);
      for (const QString& g : c.expectFail) expectFail << pattern(g);
      const bool strict = o.strict || c.strict;
      const QString mode = !o.mode.isEmpty() ? o.mode : c.mode;
      QStringList modeArgs;
      if (!mode.isEmpty()) modeArgs << QStringLiteral("--mode") << mode;

      // a path as the user sees it (the folder as given, then the path inside it)
      auto shownPath = [&](const QString& r) { return shown == QLatin1String(".") ? r : QDir::cleanPath(shown + QLatin1Char('/') + r); };

      QVector<Case> cases;
      for (const QString& path : files)
      {
        const QString r = rel(root, path);
        if (r == QLatin1String("pinglysuite.json") || matchesAny(exclude, r)) continue;
        const QString name = QFileInfo(path).fileName();
        // a case whose command line is "<kind> <the file>"
        auto simple = [&](const QString& kind) {
          Case k;
          k.kind = kind;
          k.name = r;
          k.args = QStringList{kind, shownPath(r)};
          k.keyArgs = QStringList{kind, r};
          k.inputs = QStringList{r};
          return k;
        };
        auto add = [&](Case k) {
          k.shown = shownPath(k.name);
          k.expectFail = matchesAny(expectFail, k.name);
          cases.push_back(k);
        };
        if (isScript(name))
        {
          Case k = simple(QStringLiteral("check"));
          if (strict) { k.args << QStringLiteral("--strict"); k.keyArgs << QStringLiteral("--strict"); }
          add(k);
          if (name.endsWith(QLatin1String(".lsl"), Qt::CaseInsensitive) && hasRlvLine(path))
          {
            Case l = simple(QStringLiteral("rlv"));
            l.args << modeArgs;
            l.keyArgs << modeArgs;
            if (strict) { l.args << QStringLiteral("--strict"); l.keyArgs << QStringLiteral("--strict"); }
            add(l);
          }
        }
        else if (name.endsWith(QLatin1String(".pinglytest.json")) || name.endsWith(QLatin1String(".pinglycrawl.json")))
        {
          const bool crawl = name.endsWith(QLatin1String(".pinglycrawl.json"));
          const char* suffix = crawl ? ".pinglycrawl.json" : ".pinglytest.json";
          Case k;
          k.kind = crawl ? QStringLiteral("crawl") : QStringLiteral("run");
          k.name = r;
          k.repeatable = !crawl;
          k.args << k.kind;
          k.keyArgs << k.kind;
          const QString own = ownScript(path, suffix);
          if (!own.isEmpty())
          {
            k.args << shownPath(rel(root, own));
            k.keyArgs << rel(root, own);
            k.inputs << rel(root, own);
          }
          k.args << QStringLiteral("--test") << shownPath(r) << modeArgs;
          k.keyArgs << QStringLiteral("--test") << r << modeArgs;
          k.inputs << r;
          QFile f(path);
          if (f.size() <= 4 * 1024 * 1024 && f.open(QIODevice::ReadOnly))
          {
            QStringList refs;
            fileRefs(QJsonDocument::fromJson(f.readAll()).object(), refs);
            // only files inside the tested folder go into the key: pinglyscript refuses a test file's "file" outside it anyway
            for (const QString& ref : refs)
            {
              const QString r2 = rel(root, QFileInfo(path).dir().filePath(ref));
              if (!r2.startsWith(QLatin1String("..")) && !QDir::isAbsolutePath(r2)) k.inputs << r2;
            }
          }
          add(k);
        }
        else if (name.endsWith(QLatin1String(".rlvtest")))
        {
          // the objects: pinglysuite.json "objects", the template's scripts/ beside scenarios/, or the scenario's own folder
          QString objects;
          if (!c.objects.isEmpty()) objects = root.filePath(c.objects);
          else
          {
            const QString beside = QDir(QFileInfo(path).path()).filePath(QStringLiteral("../scripts"));
            const bool inside = !rel(root, beside).startsWith(QLatin1String(".."));   // never a folder above the tested one
            objects = inside && QFileInfo(beside).isDir() ? QDir::cleanPath(beside) : QFileInfo(path).path();
          }
          Case k = simple(QStringLiteral("scenario"));
          const QString objRel = rel(root, objects);
          k.args << QStringLiteral("--objects") << shownPath(objRel) << modeArgs;
          k.keyArgs << QStringLiteral("--objects") << objRel << modeArgs;
          // the scenario reads every script of its object folder
          QStringList objFiles;
          int n = 0;
          walk(root, objects, objFiles, n);
          for (const QString& of : objFiles)
            if (isScript(of) || of.endsWith(QLatin1String(".json")) || of.endsWith(QLatin1String(".txt"))) k.inputs << rel(root, of);
          add(k);
        }
        if (cases.size() > MAX_CASES)
        {
          error = QStringLiteral("more than %1 cases below the folder; give a smaller folder or exclude some in pinglysuite.json.").arg(MAX_CASES);
          return {};
        }
      }
      return cases;
    }

    QString caseKey(const Case& k, const QString& version, const QDir& root, const Options& o)
    {
      QCryptographicHash h(QCryptographicHash::Sha256);
      h.addData(QByteArray(CACHE_FORMAT) + '\n' + version.toUtf8() + '\n' + k.kind.toUtf8() + '\n' + k.keyArgs.join(QChar(0x1f)).toUtf8() + '\n');
      if (k.repeatable && o.repeat > 0) h.addData(QByteArrayLiteral("repeat ") + QByteArray::number(o.repeat) + " seed " + QByteArray::number(o.seed) + '\n');
      if (k.expectFail) h.addData(QByteArrayLiteral("expect_fail\n"));
      QStringList inputs = k.inputs;
      inputs.removeDuplicates();
      std::sort(inputs.begin(), inputs.end());
      for (const QString& in : inputs) h.addData(in.toUtf8() + '\n' + fileDigest(root.filePath(in)) + '\n');
      return QString::fromLatin1(h.result().toHex());
    }

    // ---- running one case ----

    struct Answer
    {
      int exit = 2;
      QJsonObject json;
      QString text;   // when the answer was not JSON (a usage error)
    };

    Answer call(const QStringList& args)
    {
      Answer a;
      QString out;
      a.exit = pinglyscriptRun(QStringList(args) << QStringLiteral("--json"), &out);
      QJsonParseError pe;
      const QJsonDocument doc = QJsonDocument::fromJson(out.toUtf8(), &pe);
      if (pe.error == QJsonParseError::NoError && doc.isObject()) a.json = doc.object();
      else a.text = out.trimmed();
      return a;
    }

    QJsonArray findingsOf(const Answer& a, const QString& name)
    {
      QJsonArray out;
      if (!a.text.isEmpty())
      {
        QString message = a.text.section(QLatin1Char('\n'), 0, 0);
        if (message.startsWith(QLatin1String("usage error: "))) message = message.mid(13);
        out.append(QJsonObject{{"file", name}, {"severity", "error"}, {"code", "suite-command"}, {"message", message}});
        return out;
      }
      for (const QJsonValue& f : a.json.value("findings").toArray()) out.append(f);
      for (const QJsonValue& file : a.json.value("files").toArray())
        for (const QJsonValue& f : file.toObject().value("findings").toArray()) out.append(f);
      return out;
    }

    // what must stay the same when only the order of the scripts changes
    QByteArray fingerprint(const Answer& a, const QString& name)
    {
      QStringList parts{QString::number(a.exit)};
      for (const QJsonValue& f : findingsOf(a, name)) parts << f.toObject().value("code").toString() + QLatin1Char(' ') + f.toObject().value("message").toString();
      for (const QJsonValue& e : a.json.value("expects").toArray())
        parts << QString::fromUtf8(QJsonDocument(e.toObject()).toJson(QJsonDocument::Compact));
      std::sort(parts.begin() + 1, parts.end());
      return parts.join(QLatin1Char('\n')).toUtf8();
    }

    QJsonObject runCase(const Case& k, const Options& o)
    {
      QElapsedTimer timer;
      timer.start();
      const Answer a = call(k.args);
      QJsonArray findings = findingsOf(a, k.shown);
      int exit = a.exit;
      QJsonArray seeds;
      if (k.repeatable && o.repeat > 0 && exit != 2)
      {
        // the same test with the scripts in shuffled orders: a different answer means the test depends on the order
        const QByteArray first = fingerprint(a, k.shown);
        QStringList same, other;
        for (int i = 0; i < o.repeat; ++i)
        {
          const quint32 seed = o.seed + quint32(i);
          const Answer r = call(QStringList(k.args) << QStringLiteral("--seed") << QString::number(seed));
          if (r.exit == 2)
          {
            exit = 2;
            findings = findingsOf(r, k.shown);
            break;
          }
          const bool sameAnswer = fingerprint(r, k.shown) == first;
          (sameAnswer ? same : other) << QString::number(seed);
          seeds.append(QJsonObject{{"seed", double(seed)}, {"result", r.exit == 0 ? "passed" : "failed"}, {"same", sameAnswer}});
        }
        if (!other.isEmpty())
        {
          exit = 1;
          findings.append(QJsonObject{
            {"file", k.shown}, {"severity", "error"}, {"code", "suite-order"},
            {"message", QStringLiteral("The answer changes with the order the scripts run in: the test file's own order and seed%1 %2 give one answer, seed%3 %4 another. Run it again with: pinglyscript %5 --seed %6")
                          .arg(same.size() == 1 ? QString() : QStringLiteral("s"), same.isEmpty() ? QStringLiteral("none") : same.join(QStringLiteral(", ")),
                               other.size() == 1 ? QString() : QStringLiteral("s"), other.join(QStringLiteral(", ")), k.args.join(QLatin1Char(' ')), other.first())}});
        }
      }
      QString result;
      if (exit == 2) result = QStringLiteral("error");
      else if (k.expectFail) result = exit == 1 ? QStringLiteral("passed") : QStringLiteral("failed");
      else result = exit == 0 ? QStringLiteral("passed") : QStringLiteral("failed");
      int errors = 0, warnings = 0;
      for (const QJsonValue& f : findings) (f.toObject().value("severity").toString() == QLatin1String("error") ? errors : warnings)++;
      if (k.expectFail && exit == 0)
        findings.append(QJsonObject{{"file", k.shown}, {"severity", "error"}, {"code", "suite-expected-fail"},
                                    {"message", QStringLiteral("This case is listed in expect_fail (pinglysuite.json) but it passed.")}});
      QString summary = plural(errors, "error") + QStringLiteral(", ") + plural(warnings, "warning");
      if (k.expectFail) summary += exit == 1 ? QStringLiteral(", failed as expected") : QStringLiteral(", passed but must fail");
      if (!seeds.isEmpty()) summary += QStringLiteral(", %1 shuffled orders").arg(seeds.size());
      // a crawl says how many of the buttons it found it pressed (Crawler 2.0, WP-29 item 2)
      const QJsonObject buttons = a.json.value("coverage").toObject().value("buttons").toObject();
      if (!buttons.isEmpty())
        summary += QStringLiteral(", %1 of %2 buttons pressed").arg(buttons.value("pressed").toInt()).arg(buttons.value("total").toInt());
      QJsonObject c{{"kind", k.kind}, {"name", k.name}, {"command", QStringLiteral("pinglyscript ") + k.args.join(QLatin1Char(' '))},
                    {"result", result}, {"exit", exit}, {"errors", errors}, {"warnings", warnings}, {"summary", summary},
                    {"findings", findings}, {"seconds", double(timer.nsecsElapsed()) / 1e9}};
      if (a.json.contains("level")) c["level"] = a.json.value("level");
      else if (k.kind == QLatin1String("check")) c["level"] = QStringLiteral("syntax-checked");
      if (a.json.contains("coverage")) c["coverage"] = a.json.value("coverage");
      if (k.expectFail) c["expect_fail"] = true;
      if (!seeds.isEmpty()) c["seeds"] = seeds;
      return c;
    }

    // ---- the store ----

    QJsonObject readCache(const QString& store)
    {
      QFile f(QDir(store).filePath(QStringLiteral("cache.json")));
      if (!f.open(QIODevice::ReadOnly)) return {};
      const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
      if (o.value("format").toString() != QLatin1String(CACHE_FORMAT)) return {};   // another format: start again
      return o.value("cases").toObject();
    }

    // creates the store with its .gitignore; empty when it worked
    QString prepareStore(const QString& store)
    {
      QDir d(store);
      if (!d.mkpath(QStringLiteral("runs"))) return QStringLiteral("cannot create the folder ") + store;
      const QString ignore = d.filePath(QStringLiteral(".gitignore"));
      if (!QFileInfo::exists(ignore))
        writeFile(ignore, QByteArrayLiteral("# pinglyscript suite results: kept on this computer, never in git\n*\n"));
      return QString();
    }

    void pruneRuns(const QString& store)
    {
      QDir runs(QDir(store).filePath(QStringLiteral("runs")));
      const QStringList names = runs.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
      for (int i = 0; i + KEEP_RUNS < names.size(); ++i) runs.remove(names.at(i));
    }

    // ---- the optional git hook ----

    const char* const HOOK_MARK = "pinglyscript-suite-hook";

    // text in single quotes for sh: ' becomes '\''
    QString shQuote(const QString& text) { return QLatin1Char('\'') + QString(text).replace(QLatin1String("'"), QLatin1String("'\\''")) + QLatin1Char('\''); }

    // the hooks folder of the git working copy the folder is in (also a worktree, where .git is a file); empty when none
    QString hooksFolder(const QDir& folder, QString& top)
    {
      QDir d(folder);
      for (int depth = 0; depth < 64; ++depth)
      {
        const QFileInfo git(d.filePath(QStringLiteral(".git")));
        if (git.isDir())
        {
          top = d.absolutePath();
          return QDir(git.absoluteFilePath()).filePath(QStringLiteral("hooks"));
        }
        if (git.isFile())
        {
          QFile f(git.absoluteFilePath());
          if (f.size() < 4096 && f.open(QIODevice::ReadOnly))
          {
            const QString line = QString::fromUtf8(f.readAll()).trimmed();
            if (line.startsWith(QLatin1String("gitdir:")))
            {
              const QString gitdir = QDir::cleanPath(d.absoluteFilePath(line.mid(7).trimmed()));
              top = d.absolutePath();
              // a worktree's hooks are the main repository's: <main>/.git/worktrees/<name> -> <main>/.git/hooks
              QFile common(QDir(gitdir).filePath(QStringLiteral("commondir")));
              if (common.open(QIODevice::ReadOnly))
                return QDir(QDir::cleanPath(QDir(gitdir).absoluteFilePath(QString::fromUtf8(common.readAll()).trimmed()))).filePath(QStringLiteral("hooks"));
              return QDir(gitdir).filePath(QStringLiteral("hooks"));
            }
          }
          return QString();
        }
        if (!d.cdUp()) break;
      }
      return QString();
    }

    QByteArray hookText(const QString& inside, const QString& tool, const QStringList& extra)
    {
      QString t;
      t += QLatin1String("#!/bin/sh\n");
      t += QStringLiteral("# %1: written by \"pinglyscript suite --install-hook\"; \"pinglyscript suite --remove-hook\" takes it away.\n").arg(QLatin1String(HOOK_MARK));
      t += QLatin1String("# Before each git push from this computer it tests the scripts that changed (pinglyscript suite --changed).\n");
      t += QLatin1String("# A failure stops the push; \"git push --no-verify\" pushes anyway. It runs only here, only when you push;\n");
      t += QLatin1String("# nothing runs when the computer is off and nothing is sent anywhere. A pass is the sandbox, not Second Life.\n");
      t += QStringLiteral("tool=%1\n").arg(shQuote(tool));
      t += QLatin1String("[ -n \"$PINGLYSCRIPT\" ] && tool=\"$PINGLYSCRIPT\"\n");
      t += QLatin1String("if ! command -v \"$tool\" >/dev/null 2>&1; then\n");
      t += QLatin1String("  if command -v pinglyscript >/dev/null 2>&1; then tool=pinglyscript\n");
      t += QLatin1String("  else echo \"pinglyscript was not found, so the push goes ahead without the Test Center check (set PINGLYSCRIPT to its path).\" >&2; exit 0; fi\n");
      t += QLatin1String("fi\n");
      t += QStringLiteral("cd \"$(git rev-parse --show-toplevel)\"/%1 || exit 0\n").arg(shQuote(inside.isEmpty() ? QStringLiteral(".") : inside));
      t += QStringLiteral("\"$tool\" suite . --changed%1\n").arg(extra.isEmpty() ? QString() : QLatin1Char(' ') + extra.join(QLatin1Char(' ')));
      t += QLatin1String("status=$?\n");
      t += QLatin1String("if [ \"$status\" -ne 0 ]; then echo \"Test Center: the push was stopped because a test failed (see above). git push --no-verify pushes anyway.\" >&2; fi\n");
      t += QLatin1String("exit $status\n");
      return t.toUtf8();
    }

    int hookCommand(const Options& o, const QDir& root, const Print& print, const std::function<int(const QString&)>& usage)
    {
      QString top;
      const QString hooks = hooksFolder(root, top);
      if (hooks.isEmpty()) return usage(QStringLiteral("%1 is not inside a git working copy, so there is no hook to %2.").arg(o.folder, o.installHook ? QStringLiteral("install") : QStringLiteral("remove")));
      const QString path = QDir(hooks).filePath(QStringLiteral("pre-push"));
      QFile existing(path);
      const bool exists = existing.exists();
      bool ours = false;
      if (exists && existing.open(QIODevice::ReadOnly)) ours = existing.read(4096).contains(HOOK_MARK);
      existing.close();
      const QString shownPath = QDir::cleanPath(QDir::current().relativeFilePath(path));
      if (o.removeHook)
      {
        if (!exists) { print(QStringLiteral("No pre-push hook in %1: nothing to remove.").arg(shownPath)); return 0; }
        if (!ours) return usage(QStringLiteral("%1 was not written by pinglyscript; it is left alone.").arg(shownPath));
        if (!QFile::remove(path)) return usage(QStringLiteral("cannot remove ") + shownPath);
        print(QStringLiteral("Removed the Test Center hook %1: git push no longer runs pinglyscript suite.").arg(shownPath));
        return 0;
      }
      if (exists && !ours) return usage(QStringLiteral("%1 already holds another pre-push hook; it is left alone. Add the line \"pinglyscript suite . --changed\" to it yourself.").arg(shownPath));
      QString inside = QDir(top).relativeFilePath(root.absolutePath());
      if (inside == QLatin1String(".")) inside.clear();
      // the tool that installs the hook is the one it runs (forward slashes, which git's sh understands on Windows too)
      const QString tool = QCoreApplication::instance() ? QDir::fromNativeSeparators(QCoreApplication::applicationFilePath()) : QStringLiteral("pinglyscript");
      QStringList extra;
      if (o.strict) extra << QStringLiteral("--strict");
      if (!o.mode.isEmpty()) extra << QStringLiteral("--mode") << o.mode;
      if (!QDir().mkpath(hooks) || !writeFile(path, hookText(inside, tool, extra))) return usage(QStringLiteral("cannot write ") + shownPath);
      QFile::setPermissions(path, QFile::permissions(path) | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
      print(QStringLiteral("%1 the Test Center hook %2: each git push from this computer first runs \"pinglyscript suite . --changed\" in %3 and stops the push when a test fails.")
              .arg(ours ? QStringLiteral("Updated") : QStringLiteral("Installed"), shownPath, inside.isEmpty() ? QStringLiteral("the top folder") : inside));
      print(QStringLiteral("It runs only on this computer, only when you push. git push --no-verify pushes anyway; pinglyscript suite --remove-hook takes it away."));
      return 0;
    }
  }

  int run(const QStringList& args, const Print& print)
  {
    auto usage = [&](const QString& message) {
      print(QStringLiteral("usage error: ") + message);
      print(QStringLiteral("Run \"pinglyscript help\" for the commands."));
      return 2;
    };
    const Options o = readOptions(args);
    if (!o.error.isEmpty()) return usage(o.error);
    const QFileInfo folderInfo(o.folder);
    if (!folderInfo.isDir()) return usage(QStringLiteral("%1 is not a folder.").arg(o.folder));
    const QDir root(folderInfo.absoluteFilePath());
    if (o.installHook || o.removeHook) return hookCommand(o, root, print, usage);
    const Config config = readConfig(root);
    if (!config.error.isEmpty()) return usage(config.error);
    const QString shown = QDir::cleanPath(QDir::fromNativeSeparators(o.folder));

    QString error;
    const QVector<Case> cases = findCases(root, shown, o, config, error);
    if (!error.isEmpty()) return usage(error);

    const QJsonObject versionAnswer = call({QStringLiteral("version")}).json;
    const QString version = versionAnswer.value("version").toString();
    const QString store = o.noStore ? QString() : (o.store.isEmpty() ? root.filePath(QLatin1String(storeName())) : QFileInfo(o.store).absoluteFilePath());
    if (!store.isEmpty())
    {
      const QString problem = prepareStore(store);
      if (!problem.isEmpty()) return usage(problem);
    }
    const QJsonObject cache = store.isEmpty() ? QJsonObject() : readCache(store);
    const QDateTime started = QDateTime::currentDateTimeUtc();

    QJsonArray results;
    QJsonObject newCache;
    int passed = 0, failed = 0, fromCache = 0;
    QSet<QString> levels;
    for (const Case& k : cases)
    {
      const QString key = caseKey(k, version, root, o);
      QJsonObject c;
      if (o.changed && cache.contains(key))
      {
        c = cache.value(key).toObject();
        c["cached"] = true;
        ++fromCache;
      }
      else c = runCase(k, o);
      QJsonObject stored = c;
      stored.remove("cached");
      newCache.insert(key, stored);
      c["key"] = key.left(16);
      (c.value("result").toString() == QLatin1String("passed") ? passed : failed)++;
      if (c.contains("level")) levels.insert(c.value("level").toString());
      results.append(c);

      // one line per case, then its errors (and its warnings with --strict) as finding lines
      const QString result = c.value("result").toString();
      const QString word = result == QLatin1String("passed") ? QStringLiteral("PASS") : result == QLatin1String("error") ? QStringLiteral("ERROR") : QStringLiteral("FAIL");
      if (!o.json)
      {
        print(QStringLiteral("%1 %2 %3 (%4%5)").arg(word, k.kind, k.name, c.value("summary").toString(),
                                                     c.value("cached").toBool() ? QStringLiteral("; unchanged, from the cache") : QString()));
        for (const QJsonValue& f : c.value("findings").toArray())
        {
          const QJsonObject fo = f.toObject();
          if (result == QLatin1String("passed")) break;   // a case that passed (also one that failed as expected) shows no finding lines
          if (fo.value("severity").toString() == QLatin1String("error") || o.strict || config.strict) print(findingLine(fo));
        }
      }
    }

    QStringList levelList(levels.begin(), levels.end());
    std::sort(levelList.begin(), levelList.end());
    const bool ok = failed == 0 && !cases.isEmpty();
    QJsonObject answer{
      {"command", "suite"},
      {"folder", shown},
      {"started", started.toString(Qt::ISODateWithMs)},
      {"version", version},
      {"result", ok ? "passed" : "failed"},
      {"passed", ok},
      {"cases", results},
      {"counts", QJsonObject{{"cases", int(cases.size())}, {"passed", passed}, {"failed", failed}, {"ran", int(cases.size()) - fromCache}, {"cached", fromCache}}},
      {"level", levelList.join(QStringLiteral(", "))},
      {"simulation", QString::fromLatin1(SIMULATION_NOTE)},
    };
    if (o.repeat > 0) answer["repeat"] = QJsonObject{{"times", o.repeat}, {"first_seed", double(o.seed)}};
    if (cases.isEmpty())
      answer["findings"] = QJsonArray{QJsonObject{{"file", shown}, {"severity", "error"}, {"code", "suite-empty"},
                                                  {"message", QStringLiteral("No scripts, test files or scenarios were found below this folder, so nothing was tested.")}}};

    const QByteArray junit = junitXml(answer);
    QStringList saved;
    if (!store.isEmpty())
    {
      const QDir s(store);
      const QString runFile = s.filePath(QStringLiteral("runs/") + started.toString(QStringLiteral("yyyyMMdd-HHmmss-zzz")) + QStringLiteral(".json"));
      answer["store"] = QDir::cleanPath(QDir::current().relativeFilePath(store));
      answer["run_file"] = QDir::cleanPath(QDir::current().relativeFilePath(runFile));
      const QByteArray whole = QJsonDocument(answer).toJson(QJsonDocument::Indented);
      bool written = writeFile(runFile, whole) && writeFile(s.filePath(QStringLiteral("last.json")), whole) &&
                     writeFile(s.filePath(QStringLiteral("last.junit.xml")), junit) &&
                     writeFile(s.filePath(QStringLiteral("cache.json")),
                               QJsonDocument(QJsonObject{{"format", CACHE_FORMAT}, {"version", version}, {"cases", newCache}}).toJson(QJsonDocument::Compact));
      if (!written) return usage(QStringLiteral("cannot write the results into ") + store);
      pruneRuns(store);
      saved << answer.value("run_file").toString() << QDir::cleanPath(QDir::current().relativeFilePath(s.filePath(QStringLiteral("last.junit.xml"))));
    }
    if (!o.junit.isEmpty())
    {
      if (!writeFile(o.junit, junit)) return usage(QStringLiteral("cannot write ") + o.junit);
      answer["junit"] = o.junit;
      saved << o.junit;
    }

    if (o.json)
      print(QString::fromUtf8(QJsonDocument(answer).toJson(QJsonDocument::Indented)).trimmed());
    else
    {
      if (cases.isEmpty()) print(findingLine(answer.value("findings").toArray().first().toObject()));
      if (!saved.isEmpty()) print(QStringLiteral("Results: ") + saved.join(QStringLiteral(", ")));
      print(QString::fromLatin1(SIMULATION_NOTE));
      print(QStringLiteral("RESULT suite: %1 (%2: %3 passed, %4 failed; %5 ran, %6 from the cache)%7")
              .arg(ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"), plural(int(cases.size()), "case")).arg(passed).arg(failed)
              .arg(int(cases.size()) - fromCache).arg(fromCache)
              .arg(levelList.isEmpty() ? QString() : QStringLiteral(" [") + levelList.join(QStringLiteral(", ")) + QLatin1Char(']')));
    }
    return ok ? 0 : 1;
  }
}
