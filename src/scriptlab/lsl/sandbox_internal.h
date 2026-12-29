/*
 * PinglyMotion Script Lab - LSL interpreter: what the parts of the class Sandbox share
 *
 * Only for sandbox.cpp and the sandbox_*.cpp files: the world one object's scripts see,
 * the owner's avatar as the RLV state sees it, and a few constants.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef PINGLYMOTION_LSL_SANDBOX_INTERNAL_H
#define PINGLYMOTION_LSL_SANDBOX_INTERNAL_H

#include <cmath>

#include "rlvworld.h"
#include "sandbox.h"
#include "scriptlab/rlvstate.h"

namespace lsl
{

namespace
{
  // the owner's avatar stands here; attached objects are where the avatar is
  const float AVATAR_POSITION[3] = {128.0f, 128.0f, 20.0f};
  const double MAX_TIME = 1.0e7;
  // second gap list, step 6, part 3: rounded to 5 decimals for the log, the same as builtins.cpp's rnd5/vecJson
  [[maybe_unused]] double rnd5(float v) { return std::round(double(v) * 100000.0) / 100000.0; }
}

// ---------------------------------------------------------------- the world of one object

class ObjectWorld : public RlvWorld
{
  public:
    ObjectWorld(Sandbox& sandbox, int slot, RlvState& rlv) : RlvWorld(rlv), m_sandbox(sandbox), m_slot(slot) {}

    QString ownerKey() const override
    {
      const ObjectSpec& s = spec();
      return s.ownerKey.isEmpty() ? QString(Sandbox::OWNER_KEY) : s.ownerKey;
    }
    QString creatorKey() const override
    {
      const ObjectSpec& s = spec();
      return s.creatorKey.isEmpty() ? ownerKey() : s.creatorKey;
    }
    QString ownerName() const override
    {
      const ObjectSpec& s = spec();
      if (!s.ownerName.isEmpty()) return s.ownerName;
      return s.ownerKey.isEmpty() || s.ownerKey == Sandbox::OWNER_KEY ? QString(Sandbox::OWNER_NAME) : QString();
    }
    QString objectKey() const override { return spec().key; }
    QString primKey() const override { return m_sandbox.primKey(m_slot); }
    QString objectName() const override { return state().name; }
    void setObjectName(const QString& name) override { state().name = name; }
    QString objectDesc() const override { return state().description; }
    void setObjectDesc(const QString& desc) override { state().description = desc; }
    void scale(float out[3]) const override { for (int i = 0; i < 3; ++i) out[i] = spec().scale[i]; }
    void setScale(const float s[3]) override { for (int i = 0; i < 3; ++i) state().spec.scale[i] = s[i]; }
    int numberOfPrims() const override { return spec().prims; }
    int startParameter() const override
    {
      const Sandbox::Slot& slot = m_sandbox.m_slots[size_t(m_slot)];
      return slot.ownStartParameter ? slot.startParameter : spec().startParameter;
    }
    // several-objects job: the start parameter of llRemoteLoadScriptPin lasts until the script resets (then 0)
    void scriptReset() override
    {
      Sandbox::Slot& slot = m_sandbox.m_slots[size_t(m_slot)];
      if (slot.ownStartParameter) slot.startParameter = 0;
    }
    // WP-09
    QString startString() const override { return state().startString; }
    bool rezObject(double time, const InventoryItem& item, const float pos[3], int param, const QString& startString, QString& key,
                   QString& problem) override
    {
      return m_sandbox.rezObject(m_slot, time, item, pos, param, startString, key, problem);
    }
    bool derezObject(double time, const QString& key, int flag) override { return m_sandbox.derezObject(m_slot, time, key, flag); }
    Perms objectPerms() const override { return spec().perms; }
    int transferOwnership(double time, const QString& agent, int flags) override { return m_sandbox.transferOwnership(m_slot, time, agent, flags); }
    // a script added before this one moves it in the Sandbox's list
    void setSlot(int slot) { m_slot = slot; }
    int slot() const { return m_slot; }
    QString scriptName() const override { return m_sandbox.m_slots[size_t(m_slot)].name; }
    int linkNumber() const override { return m_sandbox.linkNumber(m_slot); }

    void chat(double time, const QString& kind, int channel, const QString& text) override
    {
      World::chat(time, kind, channel, text);
      m_sandbox.chat(m_slot, time, kind, channel, text);
    }
    void chatTo(double time, const QString& target, int channel, const QString& text) override
    {
      World::chatTo(time, target, channel, text);
      m_sandbox.chatTo(m_slot, time, target, channel, text);
    }
    void dialog(double time, const QString& avatar, const QString& message, const QStringList& buttons, int channel) override
    {
      World::dialog(time, avatar, message, buttons, channel);
      m_sandbox.dialog(m_slot, time, avatar, message, buttons, channel);
    }
    void messageLinked(double time, int link, int num, const QString& str, const QString& id) override
    {
      const int reached = m_sandbox.messageLinked(m_slot, time, link, num, str, id);
      if (!logFull()) log(time, QJsonObject{{"type", "message_linked"}, {"link", link}, {"num", num}, {"text", clip(str)}, {"id", clip(id)}, {"scripts", reached}});
    }
    void messageIgnored(quint64 from) override
    {
      for (Sandbox::Slot& s : m_sandbox.m_slots)
        if (s.interp && s.interp->id() == from) { s.interp->countIgnored(); return; }
    }
    LinksetData& linksetData() override { return m_sandbox.m_objects[size_t(object())].data; }
    void linksetDataChanged(double time, int action, const QString& name, const QString& value) override
    {
      m_sandbox.linksetDataChanged(m_slot, time, action, name, value);
    }
    void position(float out[3]) const override { m_sandbox.where(object(), out); }
    void setPosition(const float p[3]) override { for (int i = 0; i < 3; ++i) state().spec.position[i] = p[i]; }
    // a worn object moves with its wearer (the object's owner): llGetVel answers the wearer's "velocity" from the avatars list
    // (zero when the wearer is not listed); the motion model never runs on attachments
    void velocity(float out[3]) const override
    {
      if (spec().attached > 0) { m_sandbox.avatarVelocity(ownerKey(), out); return; }
      for (int i = 0; i < 3; ++i) out[i] = state().velocity[i];
    }
    void setVelocity(const float v[3]) override { for (int i = 0; i < 3; ++i) state().velocity[i] = v[i]; }
    void force(float out[3]) const override { for (int i = 0; i < 3; ++i) out[i] = state().force[i]; }
    void setForce(const float f[3]) override { for (int i = 0; i < 3; ++i) state().force[i] = f[i]; }
    float damage() const override { return state().damage; }
    void setDamage(float d) override { state().damage = d; }
    KeyframedMotion& keyframes() override { return state().keyframes; }
    CharacterState& character() override { return state().character; }
    bool routePathUpdate(int type) override { m_sandbox.pathUpdateToRoot(object(), type); return true; }
    PhysicsState& physics() override { return state().physics; }
    bool breakLink(double time, int link) override { return m_sandbox.breakLink(m_slot, time, link); }
    bool createLink(double time, const QString& target, bool parent) override { return m_sandbox.createLink(m_slot, time, target, parent); }
    int breakAllLinks(double time) override { return m_sandbox.breakAllLinks(m_slot, time); }
    float buoyancy() const override { return state().buoyancy; }
    void setBuoyancy(float b) override { state().buoyancy = b; }
    // a linked object's scripts read and change the prims in the root's list (step 9)
    PrimStore& primStore() override { return m_sandbox.m_objects[size_t(m_sandbox.rootObject(object()))].prims; }
    Inventory& inventory() override { return state().inventory; }
    QString sitterOnTarget(int link) const override
    {
      for (const Sandbox::Sitter& sitter : state().sitters)
        if (sitter.onTarget && sitter.link == link) return sitter.key;
      return QString();
    }
    int sitterCount() const override { return int(state().sitters.size()); }
    bool unSit(double time, const QString& key) override { return m_sandbox.unSit(m_slot, time, key); }
    bool isSitting(const QString& key) const override { return m_sandbox.isSitting(key); }
    bool sitsOnObject(const QString& key) const override
    {
      for (const Sandbox::Sitter& sitter : state().sitters)
        if (sitter.key.compare(key, Qt::CaseInsensitive) == 0) return true;
      return false;
    }
    bool hasAttachments() const override { return m_sandbox.hasAttachments(); }
    QStringList attachedKeys(const QString& avatar) const override { return m_sandbox.attachedKeys(avatar); }
    std::vector<std::pair<QString, int>> attachmentsOf(const QString& avatar) const override { return m_sandbox.attachmentsOf(avatar); }
    bool damageOther(double time, const QString& target, double amount, int type) override { return m_sandbox.damageOther(m_slot, time, target, amount, type); }
    bool healthOf(const QString& key, double& health) override { return m_sandbox.healthOf(m_slot, key, health); }
    bool damageDone(double time, const Detected& d) override { return m_sandbox.damageDone(m_slot, time, d); }
    // WP-08 task 29: one world. What the object shares lives with the object, what the region shares with the Sandbox.
    GapState& gap() override { return state().gap; }
    SharedState& shared() override { return m_sandbox.m_shared; }
    std::vector<Detected> sense(const QString& name, const QString& id, int type, double range, double arc) override
    {
      return m_sandbox.sense(m_slot, name, id, type, range, arc);
    }
    void inventoryChanged(double time) override { m_sandbox.inventoryChanged(m_slot, time); }
    const HttpReply* httpReply(const QString& method, const QString& url) const override { return HttpReply::find(m_sandbox.m_http, method, url); }
    TransferPlan nextTransfer() override
    {
      if (m_sandbox.m_transferNext < m_sandbox.m_transfers.size()) return m_sandbox.m_transfers[m_sandbox.m_transferNext++];
      return TransferPlan();
    }
    AnswerPlan nextAnswer(AnswerKind kind) override { return m_sandbox.m_answers[int(kind)].take(); }
    MoneyBook& money() override { return m_sandbox.m_money; }
    bool avatarOnline(const QString& key) const override { return m_sandbox.avatarOnlineAt(key, m_sandbox.timeFor(m_slot)); }
    bool namesLoading() const override { return m_sandbox.namesLoadingAt(m_sandbox.timeFor(m_slot)); }
    bool offlineAvatar(const QString& key, QString& name) const override
    {
      const double t = m_sandbox.timeFor(m_slot);
      for (const AvatarSpec& a : m_sandbox.m_avatars)
        if (a.key == key && !a.onlineAt(t)) { name = a.name; return true; }
      return false;
    }
    std::deque<double>& httpTimes() override { return state().httpTimes; }
    ChatThrottle& chatThrottle() override { return m_sandbox.m_chatThrottles[ownerKey().toLower()]; }
    bool httpResponse(double time, const QString& id, int status, int truncatedAt, const QString& body, double at) override
    {
      m_sandbox.httpResponse(m_slot, time, id, status, truncatedAt, body, at);
      return true;
    }
    QString giveInventory(double time, const QString& to, const InventoryItem& item) override { return m_sandbox.giveInventory(m_slot, time, to, item); }
    QString giveInventoryList(double time, const QString& to, const std::vector<InventoryItem>& items, QStringList& refused) override
    {
      return m_sandbox.giveInventoryList(m_slot, time, to, items, refused);
    }
    int remoteScriptPin() const override { return state().remotePin; }
    void setRemoteScriptPin(int pin) override { state().remotePin = pin; }
    QString remoteLoadScript(double time, const QString& target, const QString& name, int pin, bool running, int param) override
    {
      return m_sandbox.remoteLoadScript(m_slot, time, target, name, pin, running, param);
    }
    bool allowDrop() const override { return state().allowDrop; }
    void setAllowDrop(bool allow) override { state().allowDrop = allow; }
    int attachPoint() const override { return spec().attached; }
    // worn or rezzed (for the rlv-rezzed warning): a world of one object counts it as worn (a collar, a HUD or a
    // folder tested on its own); in a world of several objects an object without "attached" is rezzed.
    // Several avatars with RLV: the owner's restrictions, or the viewer of the avatar that owns the object (null: none)
    RlvState* rlvTarget() override { return m_sandbox.rlvFor(ownerKey()); }
    bool rlvWorn() const override { return spec().attached > 0 || m_sandbox.m_objects.size() < 2; }
    QString nameOf(const QString& key) const override { return m_sandbox.nameOf(key, m_slot); }
    QString ownerOf(const QString& key) const override { return m_sandbox.ownerOf(key); }
    // gap list 2, step 2
    bool die(double time) override
    {
      if (spec().attached > 0) return false;
      m_sandbox.die(m_slot, time);
      return true;
    }
    QString sitterKey(int index) const override
    {
      const std::vector<Sandbox::Sitter>& s = state().sitters;
      return index >= 0 && index < int(s.size()) ? s[size_t(index)].key : QString();
    }
    QString sitterName(int index) const override
    {
      const std::vector<Sandbox::Sitter>& s = state().sitters;
      return index >= 0 && index < int(s.size()) ? s[size_t(index)].name : QString();
    }
    int scriptState(const QString& name) const override
    {
      const int slot = m_sandbox.scriptInPrim(m_slot, name);
      if (slot < 0) return -1;
      const Interpreter& in = *m_sandbox.m_slots[size_t(slot)].interp;
      return !in.stopped() && in.running() ? 1 : 0;   // a stopped script counts as not running, as in Second Life
    }
    int setScriptState(double time, const QString& name, bool running) override
    {
      const int slot = m_sandbox.scriptInPrim(m_slot, name);
      if (slot < 0) return -1;
      Interpreter& in = *m_sandbox.m_slots[size_t(slot)].interp;
      if (in.stopped() || in.running() == running) return 0;
      in.syncTo(time);
      in.setRunning(running);
      return 1;
    }
    int resetOtherScript(double time, const QString& name) override
    {
      const int slot = m_sandbox.scriptInPrim(m_slot, name);
      if (slot < 0) return -1;
      Interpreter& in = *m_sandbox.m_slots[size_t(slot)].interp;
      if (in.stopped() || !in.running()) return 0;
      in.syncTo(time);
      in.resetFromOtherScript();
      return 1;
    }
    const RegionSettings& region() const override { return m_sandbox.m_region; }
    QStringList agents() const override { return m_sandbox.agents(m_slot); }
    QString avatarKeyByName(const QString& name, bool includeOffline) const override
    {
      const QString found = World::avatarKeyByName(name, includeOffline);
      if (!found.isEmpty() || !includeOffline) return found;
      const QString wanted = normalAvatarName(name);
      for (const AvatarSpec& a : m_sandbox.m_avatars)
        if (!wanted.isEmpty() && normalAvatarName(a.name) == wanted) return a.key;
      return QString();
    }
    QString bornOf(const QString& key) const override
    {
      for (const AvatarSpec& a : m_sandbox.m_avatars)
        if (a.key.compare(key, Qt::CaseInsensitive) == 0) return a.born;
      return QString();
    }
    bool isFriend(const QString& key) const override
    {
      for (const AvatarSpec& a : m_sandbox.m_avatars)
        if (a.key == key) return a.isFriend;
      return false;
    }
    ExperienceState& experience() override { return m_sandbox.m_experience; }
    EstateState& estate() override { return m_sandbox.m_estate; }
    int scriptCount() const override { return int(m_sandbox.m_slots.size()); }
    QStringList objectKeys() const override { return m_sandbox.objectKeys(); }
    bool details(const QString& key, ObjectDetails& out) override { return m_sandbox.details(m_slot, key, out); }
    // gap list 2, step 4: the URLs are counted in the whole world; each belongs to the script that asked for it
    QString grantUrl(bool secure) override
    {
      if (int(m_sandbox.m_urls.size()) >= MAX_URLS) return QString();
      const QString url = makeUrl(secure);
      m_sandbox.m_urls.push_back(Sandbox::UrlEntry{url, m_slot});
      return url;
    }
    bool releaseUrl(const QString& url) override
    {
      std::vector<Sandbox::UrlEntry>& urls = m_sandbox.m_urls;
      for (auto it = urls.begin(); it != urls.end(); ++it)
        if (it->slot == m_slot && it->url == url)
        {
          urls.erase(it);
          return true;
        }
      return false;
    }
    int releaseAllUrls() override
    {
      std::vector<Sandbox::UrlEntry>& urls = m_sandbox.m_urls;
      const size_t before = urls.size();
      urls.erase(std::remove_if(urls.begin(), urls.end(), [this](const Sandbox::UrlEntry& u) { return u.slot == m_slot; }), urls.end());
      return int(before - urls.size());
    }
    int freeUrls() const override { return MAX_URLS - int(m_sandbox.m_urls.size()); }
    bool nextEmail(const QString& address, const QString& subject, Email& out, int& left) override
    {
      std::deque<Email>& mail = state().mail;
      for (auto it = mail.begin(); it != mail.end(); ++it)
        if (emailMatches(*it, address, subject))
        {
          out = *it;
          mail.erase(it);
          left = int(mail.size());
          return true;
        }
      return false;
    }

  private:
    int object() const { return m_sandbox.m_slots[size_t(m_slot)].object; }
    const ObjectSpec& spec() const { return m_sandbox.m_objects[size_t(object())].spec; }
    Sandbox::Object& state() const { return m_sandbox.m_objects[size_t(object())]; }

    Sandbox& m_sandbox;
    int m_slot;
};

// WP-07: the owner's avatar as the RLV state sees it. The owner is the one wearing the RLV viewer: it sits where a
// sit input put the owner's key, and wears the live objects it owns that are attached.
class SandboxAvatar : public RlvState::Avatar
{
  public:
    // key: the avatar that wears the viewer (the owner by default)
    explicit SandboxAvatar(const Sandbox& sandbox, const QString& key = QString(Sandbox::OWNER_KEY)) : m_sandbox(sandbox), m_key(key) {}
    QString sitId() const override
    {
      for (const Sandbox::Object& o : m_sandbox.m_objects)
      {
        if (o.gone()) continue;
        for (const Sandbox::Sitter& sitter : o.sitters)
          if (sitter.key == m_key)
            // the prim sat on: the root has the object's key, a child prim the key llGetLinkKey gives it
            return sitter.link <= 1 ? o.spec.key : Inventory::derivedKey(o.spec.key, "link/" + QString::number(sitter.link));
      }
      return QString();
    }
    QSet<int> attachmentPoints() const override
    {
      QSet<int> points;
      for (const Sandbox::Object& o : m_sandbox.m_objects)
      {
        const QString owner = o.spec.ownerKey.isEmpty() ? QString(Sandbox::OWNER_KEY) : o.spec.ownerKey;
        if (!o.gone() && owner == m_key && o.spec.attached > 0) points.insert(o.spec.attached);
      }
      return points;
    }

  private:
    const Sandbox& m_sandbox;
    QString m_key;
};

} // namespace lsl

#endif
