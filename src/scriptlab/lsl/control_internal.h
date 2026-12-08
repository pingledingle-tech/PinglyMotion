/*
 * PinglyMotion Script Lab - what the files of the control commands lsl_check, lsl_lint, lsl_run and lsl_event share
 *
 * Only for control.cpp, control_read.cpp and control_read_world.cpp: a few small helpers, one script of an object, and the readers
 * that turn the JSON request of lsl_run into the sandbox's objects, avatars and inputs.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_LSL_CONTROL_INTERNAL_H
#define PINGLYMOTION_LSL_CONTROL_INTERNAL_H

#include <vector>

#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QString>
#include <QStringList>

#include "parser.h"
#include "relay.h"
#include "sandbox.h"
#include "scriptlab/rlvstate.h"
#include "../lua/sluascript.h"

namespace lsl
{
namespace Control
{
namespace detail
{

inline QString clip(const QString& text, int length)
{
  return text.size() > length ? text.left(length) + "..." : text;
}

// WP-20: "language" of a script: "lsl" (the default) or "slua" (Second Life's Lua, run by Linden Lab's engine); empty when fine
inline QString readLanguage(const QJsonObject& o, const QString& where, bool& slua)
{
  slua = false;
  if (!o.contains("language")) return QString();
  const QString language = o.value("language").toString();
  if (language == QLatin1String("lsl")) return QString();
  if (language != QLatin1String("slua")) return where + "\"language\" must be \"lsl\" (the default) or \"slua\" (Second Life's Lua).";
  if (!Slua::available()) return where + "\"language\": \"slua\" needs the SLua engine, and this build was made without it (PINGLYMOTION_LUA).";
  slua = true;
  return QString();
}

// the script compiled as LSL or as SLua (WP-20)
inline Parser::Result parseScript(const QString& source, bool slua)
{
  return slua ? Slua::parse(source) : Parser::parse(source);
}

// one entry of "objects"; empty when fine. Either "source" (one script, named "Script", in the root prim)
// or "scripts" (step 9a: [{name, source, link}], each with its own memory and event queue)
struct ScriptSource
{
  QString name = "Script";
  int link = 1;
  QString source;
  bool running = true;   // false: the script sits in the object without running until another script sets it running
  double startDelay = 0.0;   // simulated seconds before the script starts ("start_delay")
  bool slua = false;         // WP-20: "language": "slua"
  bool hasPerms = false;     // 8 Dec 2026: "copy", "modify", "transfer" or "next_owner" in the script's entry
  Perms perms;
};

// WP-09: the characters of the scripts inside object items of one lsl_run (all inventories together); run() sets it to 0
extern thread_local qint64 t_itemScriptChars;

// small checks the readers share (control_read.cpp)
bool wholeNumber(const QJsonValue& v, double low, double high, int& out);
bool validKey(const QString& key);
bool validName(const QString& name);
bool readNumbers(const QJsonValue& v, int count, double low, double high, float* out);
QString readLinksetPairs(const QJsonValue& value, const QString& at, QList<QPair<QString, QString>>& out);
QString readPerms(const QJsonObject& e, const QString& at, Perms& out);
QString readInventory(const QJsonValue& v, const QString& where, std::vector<InventoryItem>& out);

// the readers of the request (control_read.cpp and control_read_world.cpp); each QString is empty when fine, else the problem
QString readInput(const QJsonObject& o, const QStringList& known, const QString& where, SandboxInput& in);
bool rezzable(const std::vector<ObjectSpec>& specs, const QString& name);
bool readBalance(const QJsonValue& v, qint64& out, QString& problem);
QString readAvatars(const QJsonValue& v, std::vector<AvatarSpec>& out);
QString readSharedFolder(const QJsonObject& o, RlvState::SharedFolder& out, int depth, bool root);
void resolveItemObjects(RlvState::SharedFolder& f, const QMap<QString, QString>& keyByName);
QString readRelay(const QJsonValue& v, bool& on, RlvRelay::Settings& out);
QString readRegion(const QJsonValue& v, RegionSettings& out);
QString readExperience(const QJsonValue& v, ExperienceState& out);
QString readEstate(const QJsonValue& v, EstateState& out);
QString readHttp(const QJsonValue& v, std::vector<HttpReply>& out);
QString readTransfers(const QJsonValue& v, std::vector<TransferPlan>& out);
QString readPermissions(const QJsonValue& v, AnswerPlans& out);
QString readReplies(const QJsonValue& v, AnswerPlans& rlv, AnswerPlans& dataserver);
QString readObjectState(const QJsonObject& o, const QString& where, ObjectSpec& spec);
QString readStartDelay(const QJsonObject& o, const QString& where, double& out);
QString readObject(const QJsonObject& o, const QString& where, ObjectSpec& spec, std::vector<ScriptSource>& scripts);

} // namespace detail
} // namespace Control
} // namespace lsl

#endif
