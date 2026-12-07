/*
 * PinglyMotion Script Lab - the RLV behaviours the sandbox knows
 *
 * Licence note: names and meanings follow RLVa's behaviour dictionary
 * (Firestorm viewer, LGPL 2.1, copyright Kitty Barnett) and the public RLV
 * API; modified port, see rlvbehaviours.h and CREDITS.md.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#include "rlvbehaviours.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <string>
#include <vector>

namespace Rlv
{
  const char* const KOKUA_VIEWER_VERSION = "26.4.0";

  QString versionText(bool legacy, Mode mode)
  {
    const QString name = legacy ? QStringLiteral("RestrainedLife") : QStringLiteral("RestrainedLove");
    if (mode == Mode::Rlv)
      // Kokua writes each part with two digits after the first: v2.09.35.00
      return QString("%1 viewer v%2.%3.%4.%5 (%6)")
          .arg(name)
          .arg(KOKUA_RLV_MAJOR)
          .arg(KOKUA_RLV_MINOR, 2, 10, QLatin1Char('0'))
          .arg(KOKUA_RLV_PATCH, 2, 10, QLatin1Char('0'))
          .arg(KOKUA_RLV_BUILD, 2, 10, QLatin1Char('0'))
          .arg(QLatin1String(KOKUA_VIEWER_VERSION));
    // 7 Dec 2026 (owner's script checker gap 2): word for word as Firestorm answered on 4 Dec 2026
    // (reference/rlv/firestorm_2026-12-04.rlvref), so radar and collar scripts that look for "RLVa" in the answer find it
    return QString("%1 viewer v%2.%3.%4 (RLVa %5)").arg(name).arg(VERSION_MAJOR).arg(VERSION_MINOR).arg(VERSION_PATCH).arg(QLatin1String(RLVA_VERSION));
  }

  QString versionNumber(Mode mode)
  {
    if (mode == Mode::Rlv)
      return QString::number(KOKUA_RLV_MAJOR * 1000000 + KOKUA_RLV_MINOR * 10000 + KOKUA_RLV_PATCH * 100 + KOKUA_RLV_BUILD);
    return QString::number(VERSION_MAJOR * 1000000 + VERSION_MINOR * 10000 + VERSION_PATCH * 100);
  }

  QString versionDotted(Mode mode)
  {
    if (mode == Mode::Rlv)
      return QString("%1.%2.%3.%4").arg(KOKUA_RLV_MAJOR).arg(KOKUA_RLV_MINOR).arg(KOKUA_RLV_PATCH).arg(KOKUA_RLV_BUILD);
    return QString("%1.%2.%3").arg(VERSION_MAJOR).arg(VERSION_MINOR).arg(VERSION_PATCH);
  }

  const QVector<Action>& actions()
  {
    static const QVector<Action> list =
    {
      {"detach", "Take off locked attachments"},
      {"sendim", "Send instant messages"},
      {"recvim", "Receive instant messages"},
      {"sendchat", "Chat in public (channel 0)"},
      {"recvchat", "Hear public chat"},
      {"sendchannel", "Chat on other channels"},
      {"tplm", "Teleport to a landmark"},
      {"tploc", "Teleport to a location on the map"},
      {"tplure", "Accept teleport offers"},
      {"fly", "Fly"},
      {"sit", "Sit on objects"},
      {"unsit", "Stand up"},
      {"sittp", "Sit on objects far away"},
      {"edit", "Edit objects"},
      {"rez", "Rez objects"},
      {"touch", "Touch objects"},
      {"touchfar", "Touch objects farther away"},
      {"chatshout", "Shout (shouts become normal chat)"},
      {"chatnormal", "Say in the normal voice (it becomes a whisper)"},
      {"chatwhisper", "Whisper (whispers become normal chat)"},
      {"recvemote", "See emotes"},
      {"startim", "Start a new instant message conversation"},
      {"shownames", "See the names of other avatars"},
      {"showinv", "Open the inventory"},
      {"showloc", "See the location"},
      {"showminimap", "Open the minimap"},
      {"showworldmap", "Open the world map"},
      {"share", "Give inventory to others"},
      // newer behaviours (some plain RLV, some RLVa only)
      {"setgroup", "Change the active group"},
      {"temprun", "Run temporarily"},
      {"alwaysrun", "Switch always run on"},
      {"jump", "Jump"},
      {"addattach", "Wear attachments"},
      {"remattach", "Take off attachments"},
      {"addoutfit", "Wear clothing"},
      {"remoutfit", "Take off clothing"},
      {"unsharedwear", "Wear items from outside the shared folder"},
      {"unsharedunwear", "Take off items from outside the shared folder"},
      {"attachthis", "Wear the items of a folder"},
      {"detachthis", "Take off the items of a folder"},
      {"attachallthis", "Wear a folder and its sub-folders"},
      {"detachallthis", "Take off a folder and its sub-folders"},
      {"touchworld", "Touch objects in the world"},
      {"touchattach", "Touch attachments of other avatars"},
      {"touchattachself", "Touch your own attachments"},
      {"touchattachother", "Touch attachments of one other avatar"},
      {"showhovertextall", "See hover text"},
      {"showhovertexthud", "See hover text on HUDs"},
      {"showhovertextworld", "See hover text in the world"},
      {"shownametags", "See name tags"},
      {"viewnote", "Open notecards"},
      {"viewscript", "Open scripts"},
      {"viewtexture", "Open textures"},
      {"editworld", "Edit objects in the world"},
      {"editattach", "Edit attachments"},
      {"buy", "Buy objects"},
      {"pay", "Pay"},
      {"accepttprequest", "Decline teleport requests"},
      {"tprequest", "Send teleport requests"},
      {"tplocal", "Teleport within the region"},
      {"interact", "Interact with the world"},
      {"touchhud", "Touch HUD objects"},
      {"sendgesture", "Play gestures that chat"},
      {"showself", "See your own avatar"},
      {"showselfhead", "See your own head attachments"},
      {"shownearby", "See the list of people nearby"},
      {"viewtransparent", "Highlight transparent objects"},
      {"viewwireframe", "View the world as wireframe"},
      {"sharedwear", "Wear items from the shared folder"},
      {"sharedunwear", "Take off items from the shared folder"},
      {"allowidle", "Go idle (away) after the normal time"},
      // effects outside the sandbox
      {"setenv", "Change the sky and water"},
      {"setdebug", "Change debug settings"},
      {"setcam", "Control the camera"},
      {"setcam_mouselook", "Go into mouselook"},
    };
    return list;
  }

  const QVector<Behaviour>& behaviours()
  {
    using V = ValueType;
    static const QVector<Behaviour> table =
    {
      {"detach", AllowAddRemove | AllowForce, OptionUse::Optional, {V::AttachPoint}, {"detach"}, "Locks the object (or an attachment point given as option); =force takes it off", Dialect::Rlv, Group::Inventory},
      {"sendim", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"sendim"}, "No instant messages out; with a UUID as option: an exception for that avatar"},
      {"recvim", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"recvim"}, "No instant messages in; with a UUID as option: an exception"},
      {"sendchat", AllowAddRemove, OptionUse::None, {}, {"sendchat"}, "No public chat"},
      {"recvchat", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"recvchat"}, "Cannot hear public chat; with a UUID as option: an exception"},
      {"sendchannel", AllowAddRemove, OptionUse::Optional, {V::Channel}, {"sendchannel"}, "No chat on channels other than 0; with a channel as option: an exception"},
      {"tplm", AllowAddRemove, OptionUse::None, {}, {"tplm"}, "No teleport by landmark"},
      {"tploc", AllowAddRemove, OptionUse::None, {}, {"tploc"}, "No teleport by map location"},
      {"tplure", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"tplure"}, "Cannot accept teleport offers; with a UUID as option: an exception"},
      {"fly", AllowAddRemove | AllowForce, OptionUse::None, {}, {"fly"}, "Cannot fly; =force starts flying (RLVa only)", Dialect::Rlv, Group::Core, false, QString(), QString(), AllowForce},
      {"sit", AllowAddRemove | AllowForce, OptionUse::Optional, {V::None, V::Uuid}, {"sit"}, "Cannot sit; sit:<uuid>=force sits on that object"},
      {"unsit", AllowAddRemove | AllowForce, OptionUse::None, {}, {"unsit"}, "Cannot stand up; =force stands up"},
      {"sittp", AllowAddRemove, OptionUse::Optional, {V::Number}, {"sittp"}, "Cannot sit on objects farther away than 1.5 m (or the distance given as option)"},
      {"edit", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"edit"}, "Cannot edit objects; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"rez", AllowAddRemove, OptionUse::None, {}, {"rez"}, "Cannot rez objects"},
      {"touchall", AllowAddRemove, OptionUse::None, {}, {"touch"}, "Cannot touch any object", Dialect::Rlv, Group::Interaction},
      {"showinv", AllowAddRemove, OptionUse::None, {}, {"showinv"}, "Inventory cannot be opened"},
      {"showloc", AllowAddRemove, OptionUse::None, {}, {"showloc"}, "The location is hidden"},
      {"showminimap", AllowAddRemove, OptionUse::None, {}, {"showminimap"}, "The minimap cannot be opened"},
      {"showworldmap", AllowAddRemove, OptionUse::None, {}, {"showworldmap"}, "The world map cannot be opened"},
      {"share", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"share"}, "Cannot give inventory; with a UUID as option: an exception"},
      {"version", AllowReply, OptionUse::None, {}, {}, "Answers the RLV version on the channel (old name RestrainedLife)", Dialect::Rlv, Group::Reply},
      {"versionnew", AllowReply, OptionUse::None, {}, {}, "Answers the RLV version on the channel (RestrainedLove)", Dialect::Rlv, Group::Reply},
      {"versionnum", AllowReply, OptionUse::None, {}, {}, "Answers the version number on the channel, e.g. 3040300", Dialect::Rlv, Group::Reply},
      {"getstatus", AllowReply, OptionUse::Optional, {}, {}, "Answers this object's restrictions on the channel; option: <filter>[;<separator>]", Dialect::Rlv, Group::Reply},
      {"getstatusall", AllowReply, OptionUse::Optional, {}, {}, "Answers all objects' restrictions on the channel; option: <filter>[;<separator>]", Dialect::Rlv, Group::Reply},
      // ---- effects outside the sandbox: recorded as state, shown in the log ----
      {"setenv", AllowAddRemove, OptionUse::None, {}, {"setenv"}, "Locks the sky and water settings", Dialect::Rlv, Group::Environment, true, "recorded only: the real sky and water do not change"},
      {"setdebug", AllowAddRemove, OptionUse::None, {}, {"setdebug"}, "Locks the debug settings", Dialect::Rlv, Group::Environment, true, "recorded only: no debug setting changes"},
      {"setcam", AllowAddRemove, OptionUse::None, {}, {"setcam"}, "Gives the object exclusive control of the camera", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_avdist", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Distance at which nearby avatars turn into silhouettes (option: metres)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_eyeoffset", AllowAddRemove | AllowForce, OptionUse::Optional, {V::Vector3, V::Vector3}, {}, "Default camera offset (option: x/y/z)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_eyeoffsetscale", AllowAddRemove | AllowForce, OptionUse::Optional, {V::Number, V::Number}, {}, "Default camera offset scale (option: multiplier)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_focusoffset", AllowAddRemove | AllowForce, OptionUse::Optional, {V::Unchecked, V::Vector3}, {}, "Default camera focus offset (option: x/y/z)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_fovmin", AllowAddRemove, OptionUse::Optional, {V::Number}, {}, "Minimum field of view (option: angle)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_fovmax", AllowAddRemove, OptionUse::Optional, {V::Number}, {}, "Maximum field of view (option: angle)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_mouselook", AllowAddRemove, OptionUse::None, {}, {"setcam_mouselook"}, "Prevents mouselook", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_textures", AllowAddRemove, OptionUse::Optional, {V::TextureUuid}, {}, "Replaces every texture with one texture (option: UUID)", Dialect::Rlv, Group::Camera, true, "recorded only: the real view does not change"},
      {"setcam_unlock", AllowAddRemove, OptionUse::None, {}, {}, "Forces the camera focus back to the avatar", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      // ---- public chat and emotes: restrictions (n/y) and exceptions (add/rem), secure forms (_sec) ignore exceptions of other objects ----
      {"chatshout", AllowAddRemove, OptionUse::None, {}, {"chatshout"}, "Shouting is turned into normal chat", Dialect::Rlv, Group::Core},
      {"chatnormal", AllowAddRemove, OptionUse::None, {}, {"chatnormal"}, "Normal chat is turned into a whisper", Dialect::Rlv, Group::Core},
      {"chatwhisper", AllowAddRemove, OptionUse::None, {}, {"chatwhisper"}, "Whispering is turned into normal chat", Dialect::Rlv, Group::Core},
      {"redirchat", AllowAddRemove, OptionUse::Required, {V::ReplyChannel}, {}, "Public chat is sent to a private channel instead (option: channel, 1 or higher)", Dialect::Rlv, Group::Core},
      {"rediremote", AllowAddRemove, OptionUse::Required, {V::ReplyChannel}, {}, "Emotes are sent to a private channel instead (option: channel, 1 or higher)", Dialect::Rlv, Group::Core},
      {"emote", AllowAddRemove, OptionUse::None, {}, {}, "Exception: emotes (lines that start with /me) are still allowed while public chat is blocked; blocks nothing itself", Dialect::Rlv, Group::Core},
      {"recvchat_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"recvchat"}, "Cannot hear public chat, and exceptions of other objects do not count; with a UUID as option: an exception for that avatar", Dialect::Rlv, Group::Core},
      {"recvchatfrom", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot hear public chat from one avatar (option: that avatar's UUID)", Dialect::Rlv, Group::Core},
      {"recvemote", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"recvemote"}, "Cannot see emotes; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"recvemote_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"recvemote"}, "Cannot see emotes, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"recvemotefrom", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot see emotes from one avatar (option: that avatar's UUID)", Dialect::Rlv, Group::Core},
      {"sendchannel_sec", AllowAddRemove, OptionUse::Optional, {V::Channel}, {"sendchannel"}, "No chat on channels other than 0, and exceptions of other objects do not count; with a channel as option: an exception", Dialect::Rlv, Group::Core},
      // ---- instant messages and other secure forms ----
      {"sendim_sec", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"sendim"}, "No instant messages out, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"sendimto", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot send instant messages to one avatar (option: that avatar's UUID)", Dialect::Rlv, Group::Core},
      {"startim", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"startim"}, "Cannot start a new instant message conversation; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"startimto", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot start a conversation with one avatar (option: that avatar's UUID)", Dialect::Rlv, Group::Core},
      {"recvim_sec", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"recvim"}, "No instant messages in, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"recvimfrom", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot receive instant messages from one avatar (option: that avatar's UUID)", Dialect::Rlv, Group::Core},
      {"share_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"share"}, "Cannot give inventory, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"tplure_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"tplure"}, "Cannot accept teleport offers, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"tprequest_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"tprequest"}, "No teleport requests, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"shownames_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"shownames"}, "Names of other avatars are hidden, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      // ---- notifications and permissive ----
      {"notify", AllowAddRemove, OptionUse::Required, {V::Notify}, {}, "Tells the object on a channel whenever it adds or lifts a restriction: \"/<rule>=n\" or \"/<rule>=y\" (option: <channel>[;filter], channel 1 or higher, the filter must be part of the rule name)", Dialect::Rlv, Group::Core, false, "the sandbox sends these messages only for changes made by the object that holds the notification"},
      {"permissive", AllowAddRemove, OptionUse::None, {}, {}, "Marks the object as permissive; the sandbox keeps it as state and does not model how _sec restrictions and exceptions of different objects combine", Dialect::Rlv, Group::Core},
      // ---- outfits and attachments (the sandbox has no avatar or inventory: force commands are retained, not carried out) ----
      {"addattach", AllowAddRemove, OptionUse::Optional, {V::AttachPoint}, {"addattach"}, "Nothing can be worn (on an attachment point given as option)", Dialect::Rlv, Group::Inventory},
      {"remattach", AllowAddRemove | AllowForce, OptionUse::Optional, {V::AttachPoint}, {"remattach"}, "Nothing can be taken off (from an attachment point given as option); =force takes off what is worn there", Dialect::Rlv, Group::Inventory},
      {"addoutfit", AllowAddRemove | AllowForce, OptionUse::Optional, {V::Layer}, {"addoutfit"}, "No clothing can be worn (on a layer given as option); =force is another name of attach (RLVa only)", Dialect::Rlv, Group::Inventory, false, QString(), QString(), AllowForce},
      {"remoutfit", AllowAddRemove | AllowForce, OptionUse::Optional, {V::Layer}, {"remoutfit"}, "No clothing can be taken off (from a layer given as option); =force takes off what is worn there", Dialect::Rlv, Group::Inventory},
      {"detachme", AllowForce, OptionUse::None, {}, {}, "=force takes off the object that sent the command", Dialect::Rlv, Group::Inventory},
      {"defaultwear", AllowAddRemove, OptionUse::None, {}, {}, "Held as state only: the sandbox has no inventory, so it blocks nothing (in the RLV wiki, not in RLVa)", Dialect::RlvOnly, Group::Inventory},
      {"unsharedwear", AllowAddRemove, OptionUse::None, {}, {"unsharedwear"}, "Items from outside the shared folder cannot be worn", Dialect::Rlv, Group::Inventory},
      {"unsharedunwear", AllowAddRemove, OptionUse::None, {}, {"unsharedunwear"}, "Items from outside the shared folder cannot be taken off", Dialect::Rlv, Group::Inventory},
      {"attach", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder, replacing what is worn on the same points (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachover", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder without replacing anything (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachoverorreplace", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder, adding or replacing as the folder name says (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachall", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder and its sub-folders, replacing (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachallover", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder and its sub-folders without replacing (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachalloverorreplace", AllowForce, OptionUse::Required, {}, {}, "=force wears a shared folder and its sub-folders, adding or replacing as the names say (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"detachall", AllowForce, OptionUse::Required, {}, {}, "=force takes off a shared folder and its sub-folders (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachthis", AllowAddRemove | AllowForce, OptionUse::Optional, {}, {"attachthis"}, "Items of the folder cannot be worn (option: folder path or a point or layer name); =force wears the folder of this object, or the one given as option", Dialect::Rlv, Group::Inventory},
      {"attachthisover", AllowForce, OptionUse::Optional, {}, {}, "=force wears the folder of this object, or the one given as option, without replacing anything", Dialect::Rlv, Group::Inventory},
      {"attachthisoverorreplace", AllowForce, OptionUse::Optional, {}, {}, "=force wears the folder of this object, or the one given as option, adding or replacing as the names say", Dialect::Rlv, Group::Inventory},
      {"attachallthis", AllowAddRemove | AllowForce, OptionUse::Optional, {}, {"attachallthis"}, "The folder and its sub-folders cannot be worn (option as for attachthis); =force wears them", Dialect::Rlv, Group::Inventory},
      {"attachallthisover", AllowForce, OptionUse::Optional, {}, {}, "=force wears the folder and its sub-folders of this object (or the option) without replacing", Dialect::Rlv, Group::Inventory},
      {"attachallthisoverorreplace", AllowForce, OptionUse::Optional, {}, {}, "=force wears the folder and its sub-folders of this object (or the option), adding or replacing as the names say", Dialect::Rlv, Group::Inventory},
      {"detachthis", AllowAddRemove | AllowForce, OptionUse::Optional, {}, {"detachthis"}, "Items of the folder cannot be taken off (option as for attachthis); =force takes the folder off", Dialect::Rlv, Group::Inventory},
      {"detachallthis", AllowAddRemove | AllowForce, OptionUse::Optional, {}, {"detachallthis"}, "The folder and its sub-folders cannot be taken off (option as for attachthis); =force takes them off", Dialect::Rlv, Group::Inventory},
      {"attachthis_except", AllowAddRemove, OptionUse::Required, {}, {}, "Exception to attachthis: this folder stays allowed (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"attachallthis_except", AllowAddRemove, OptionUse::Required, {}, {}, "Exception to attachallthis: this folder stays allowed (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"detachthis_except", AllowAddRemove, OptionUse::Required, {}, {}, "Exception to detachthis: this folder stays allowed (option: folder path)", Dialect::Rlv, Group::Inventory},
      {"detachallthis_except", AllowAddRemove, OptionUse::Required, {}, {}, "Exception to detachallthis: this folder stays allowed (option: folder path)", Dialect::Rlv, Group::Inventory},
      // ---- touching, hover text, names, viewing, editing, money ----
      {"touchworld", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"touchworld"}, "Cannot touch objects in the world; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"touchthis", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot touch one object (option: that object's UUID)", Dialect::Rlv, Group::Interaction},
      {"touchme", AllowAddRemove, OptionUse::None, {}, {}, "Exception: the object that sent it can be touched even when touching is blocked", Dialect::Rlv, Group::Interaction},
      {"touchattach", AllowAddRemove, OptionUse::None, {}, {"touchattach"}, "Cannot touch attachments of other avatars", Dialect::Rlv, Group::Interaction},
      {"touchattachself", AllowAddRemove, OptionUse::None, {}, {"touchattachself"}, "Cannot touch your own attachments", Dialect::Rlv, Group::Interaction},
      {"touchattachother", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"touchattachother"}, "Cannot touch attachments of other avatars (option: only that avatar's UUID)", Dialect::Rlv, Group::Interaction},
      {"showhovertextall", AllowAddRemove, OptionUse::None, {}, {"showhovertextall"}, "No hover text is shown", Dialect::Rlv, Group::Interaction},
      {"showhovertext", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "The hover text of one object is hidden (option: that object's UUID)", Dialect::Rlv, Group::Interaction},
      {"showhovertexthud", AllowAddRemove, OptionUse::None, {}, {"showhovertexthud"}, "No hover text is shown on HUDs", Dialect::Rlv, Group::Interaction},
      {"showhovertextworld", AllowAddRemove, OptionUse::None, {}, {"showhovertextworld"}, "No hover text is shown in the world", Dialect::Rlv, Group::Interaction},
      {"shownames", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"shownames"}, "Names of other avatars are hidden; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"shownametags", AllowAddRemove, OptionUse::Optional, {V::UuidOrNumber}, {"shownametags"}, "Name tags above avatars are hidden; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"viewnote", AllowAddRemove, OptionUse::Optional, {V::None}, {"viewnote"}, "Notecards cannot be opened; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"viewscript", AllowAddRemove, OptionUse::Optional, {V::None}, {"viewscript"}, "Scripts cannot be opened; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"viewtexture", AllowAddRemove, OptionUse::Optional, {V::None}, {"viewtexture"}, "Textures cannot be opened; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"editobj", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot edit one object (option: that object's UUID)", Dialect::Rlv, Group::Interaction},
      {"editworld", AllowAddRemove, OptionUse::None, {}, {"editworld"}, "Cannot edit objects in the world", Dialect::Rlv, Group::Interaction},
      {"editattach", AllowAddRemove, OptionUse::None, {}, {"editattach"}, "Cannot edit attachments", Dialect::Rlv, Group::Interaction},
      {"buy", AllowAddRemove, OptionUse::None, {}, {"buy"}, "Cannot buy objects", Dialect::RlvaOnly, Group::Interaction},
      {"pay", AllowAddRemove, OptionUse::Optional, {V::None}, {"pay"}, "Cannot pay; with a UUID as option: an exception", Dialect::RlvaOnly, Group::Interaction},
      {"acceptpermission", AllowAddRemove, OptionUse::None, {}, {}, "Permission requests of attached objects are accepted without asking; held as state, the sandbox grants permissions to scripts anyway", Dialect::Rlv, Group::Core},
      {"denypermission", AllowAddRemove, OptionUse::None, {}, {}, "Permission requests of objects are refused without asking (in the RLV wiki, not in RLVa; the wiki lists it as deprecated)", Dialect::RlvOnly, Group::Core},
      // ---- group, movement and teleport (force commands are retained, not carried out) ----
      {"setgroup", AllowAddRemove | AllowForce, OptionUse::Optional, {V::None}, {"setgroup"}, "The active group cannot be changed; =force sets it (option: group name or UUID, or none)", Dialect::Rlv, Group::Core},
      {"temprun", AllowAddRemove, OptionUse::None, {}, {"temprun"}, "Cannot run for a moment (double-tap or run key)", Dialect::Rlv, Group::Interaction},
      {"alwaysrun", AllowAddRemove, OptionUse::None, {}, {"alwaysrun"}, "Cannot switch always run on", Dialect::Rlv, Group::Interaction},
      {"jump", AllowAddRemove, OptionUse::None, {}, {"jump"}, "Cannot jump", Dialect::RlvaOnly, Group::Interaction},
      {"setrot", AllowForce, OptionUse::Required, {V::Unchecked, V::Number}, {}, "=force turns the avatar to an angle (option: radians); held nowhere, the sandbox has no avatar. RLVa has it in rlvextensions.cpp, not in its behaviour table", Dialect::Rlv, Group::Interaction},
      {"adjustheight", AllowForce, OptionUse::Required, {}, {}, "=force changes the avatar height offset (option: offset[;factor[;delta]])", Dialect::Rlv, Group::Interaction},
      {"tpto", AllowForce, OptionUse::Required, {}, {}, "=force teleports to a place (option: x/y/z or region/x/y/z, then an optional look-at)", Dialect::Rlv, Group::Core},
      {"standtp", AllowAddRemove, OptionUse::None, {}, {}, "Changes where the avatar ends up after it stands up; held as state, the sandbox has no avatar position", Dialect::Rlv, Group::Core},
      {"accepttp", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {}, "Teleport offers are accepted automatically (option: only from this avatar's UUID); held as state, the sandbox has no teleports", Dialect::Rlv, Group::Core},
      {"sitground", AllowForce, OptionUse::None, {}, {}, "=force sits the avatar on the ground", Dialect::Rlv, Group::Interaction},
      // ---- questions with fixed sandbox answers (no avatar, group or inventory model yet) ----
      {"getsitid", AllowReply, OptionUse::None, {}, {}, "Answers the UUID of the object sat on; the sandbox answers the null key (nobody sits)", Dialect::Rlv, Group::Reply},
      {"getgroup", AllowReply, OptionUse::None, {}, {}, "Answers the name of the active group; the sandbox answers none", Dialect::Rlv, Group::Reply},
      {"getoutfit", AllowReply, OptionUse::Optional, {}, {}, "Answers 0 or 1 for each clothing layer worn (option: one layer name for a single digit); the sandbox wears nothing and answers zeros", Dialect::Rlv, Group::Reply},
      {"getattach", AllowReply, OptionUse::Optional, {}, {}, "Answers 0 or 1 for each attachment point (option: one point name for a single digit); the sandbox wears nothing and answers zeros", Dialect::Rlv, Group::Reply},
      {"getinv", AllowReply, OptionUse::Optional, {}, {}, "Answers the sub-folders of a shared folder, separated by commas (option: folder path); the sandbox answers from the #RLV folder of the run (rlv_folders), empty without one", Dialect::Rlv, Group::Reply},
      {"getinvworn", AllowReply, OptionUse::Optional, {}, {}, "Answers what is worn from a shared folder and each sub-folder as |<two digits> (option: folder path); the sandbox answers from the #RLV folder of the run (rlv_folders)", Dialect::Rlv, Group::Reply},
      {"findfolder", AllowReply, OptionUse::Optional, {}, {}, "Answers the path (without #RLV/) of the first shared folder whose name contains the option; the sandbox answers from the #RLV folder of the run (rlv_folders)", Dialect::Rlv, Group::Reply},
      {"getpath", AllowReply, OptionUse::Optional, {}, {}, "Answers the folder path of the object or of an attachment point (option: point or layer); the sandbox answers from the #RLV folder of the run, empty when the object is not in it", Dialect::Rlv, Group::Reply},
      {"getpathnew", AllowReply, OptionUse::Optional, {}, {}, "Answers the folder paths of the object, an attachment point or a layer (option); the sandbox answers from the #RLV folder of the run, empty when the object is not in it", Dialect::Rlv, Group::Reply},
      // ---- more camera, sphere and overlay effects: recorded as state, nothing real changes ----
      {"camdrawmin", AllowAddRemove, OptionUse::Required, {}, {}, "Distance in front of the camera where the draw distance fade starts (option: metres)", Dialect::RlvOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"camdrawmax", AllowAddRemove, OptionUse::Required, {}, {}, "Distance where everything is hidden (option: metres)", Dialect::RlvOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"camdrawalphamin", AllowAddRemove, OptionUse::Required, {}, {}, "Fade alpha at the near distance (option: 0 to 1)", Dialect::RlvOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"camdrawalphamax", AllowAddRemove, OptionUse::Required, {}, {}, "Fade alpha at the far distance (option: 0 to 1)", Dialect::RlvOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"camdrawcolor", AllowAddRemove, OptionUse::Required, {}, {}, "Colour of the fade (option: red/green/blue, each 0 to 1)", Dialect::RlvOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere", AllowAddRemove, OptionUse::None, {}, {}, "Turns on the vision sphere effect that hides or blurs what is far from the camera or an origin", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_mode", AllowForce, OptionUse::Optional, {V::Unchecked, V::Integer}, {}, "How the sphere acts (option: mode number)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_origin", AllowForce, OptionUse::Optional, {V::Unchecked, V::Integer}, {}, "Where the sphere is centred (option: origin number)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_color", AllowForce, OptionUse::Optional, {V::Unchecked, V::Vector3}, {}, "Colour of the sphere (option: red/green/blue)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_distmin", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Distance where the effect starts (option: metres)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_distmax", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Distance where the effect is at full strength (option: metres)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_distextend", AllowForce, OptionUse::Optional, {V::Unchecked, V::Integer}, {}, "How far the distances are stretched (option: factor)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_param", AllowForce, OptionUse::Optional, {}, {}, "Strength of the effect (option: value)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_tween", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Seconds the effect takes to change (option: seconds)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_valuemin", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Strength at the near distance (option: value)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setsphere_valuemax", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Strength at the far distance (option: value)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay", AllowAddRemove, OptionUse::None, {}, {}, "Turns on a full screen overlay picture", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay_alpha", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "How see-through the overlay is (option: 0 to 1)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay_texture", AllowForce, OptionUse::Optional, {V::Unchecked, V::TextureUuid}, {}, "Picture of the overlay (option: texture UUID)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay_tint", AllowForce, OptionUse::Optional, {V::Unchecked, V::Vector3}, {}, "Colour of the overlay (option: red/green/blue)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay_tween", AllowForce, OptionUse::Optional, {}, {}, "Seconds the overlay takes to change (option: seconds)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      {"setoverlay_touch", AllowAddRemove, OptionUse::None, {}, {}, "Touches go through the overlay to the world", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real view does not change"},
      // ---- questions: the sandbox answers fixed values ----
      {"versionnumbl", AllowReply, OptionUse::None, {}, {}, "Answers the version number, then a comma and the blacklisted behaviours when there are any; the sandbox blacklists nothing, so it answers the number alone, as Kokua (in the RLV wiki, not in RLVa)", Dialect::RlvOnly, Group::Reply},
      {"getblacklist", AllowReply, OptionUse::Optional, {}, {}, "Answers the blacklisted behaviours (option: part of a name); the sandbox blacklists nothing and answers empty (in the RLV wiki, not in RLVa)", Dialect::RlvOnly, Group::Reply},
      {"getcam_zoommin", AllowReply, OptionUse::None, {}, {}, "Answers the smallest zoom multiplier now allowed: the largest camzoommin held, or -1000000.000000 without one, as Kokua (in the RLV wiki, not in RLVa)", Dialect::RlvOnly, Group::Reply},
      // not on the RLV wiki page, but Kokua 26.4.0 answers them (measured 3 Dec 2026; tests/tst_rlvsources.cpp lists them)
      {"getcam_zoommax", AllowReply, OptionUse::None, {}, {}, "Answers the largest zoom multiplier now allowed: the smallest camzoommax held, or 1000000.000000 without one, as Kokua (measured in Kokua, not in RLVa)", Dialect::RlvOnly, Group::Reply},
      {"getcam_zoom", AllowReply, OptionUse::None, {}, {}, "Answers the camera's zoom multiplier now; the sandbox has no camera and answers 1.000000 kept inside the zoom limits (measured in Kokua, not in RLVa)", Dialect::RlvOnly, Group::Reply},
      // ---- old camera names: the same state as the new name; getstatus shows the name that was used ----
      {"camdistmax", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Old name of setcam_avdistmax: maximum camera distance from the avatar (option: metres)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change", "setcam_avdistmax"},
      {"camdistmin", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Old name of setcam_avdistmin: minimum camera distance from the avatar (option: metres)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change", "setcam_avdistmin"},
      {"camavdist", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Old name of setcam_avdist: distance at which nearby avatars turn into silhouettes (option: metres)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change", "setcam_avdist"},
      {"camtextures", AllowAddRemove, OptionUse::Optional, {V::TextureUuid}, {}, "Old name of setcam_textures: replaces every texture with one texture (option: UUID)", Dialect::Rlv, Group::Camera, true, "recorded only: the real view does not change", "setcam_textures"},
      {"camunlock", AllowAddRemove, OptionUse::None, {}, {}, "Old name of setcam_unlock: forces the camera focus back to the avatar", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change", "setcam_unlock"},
      // the old zoom limits are a multiplier, not an angle, so they are their own entries and no alias of the field of view limits
      {"camzoommax", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Old limit on how far the camera may zoom in (option: zoom multiplier)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"camzoommin", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Old limit on how far the camera may zoom out (option: zoom multiplier)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      // ---- touching far away ----
      {"touchfar", AllowAddRemove, OptionUse::Optional, {V::Number}, {"touchfar"}, "Cannot touch objects farther away than 1.5 m (or the distance given as option, in metres)", Dialect::Rlv, Group::Interaction},
      {"fartouch", AllowAddRemove, OptionUse::Optional, {V::Number}, {}, "Old name of touchfar", Dialect::Rlv, Group::Interaction, false, QString(), "touchfar"},
      // ---- newer behaviours: marked RLV where the RLV wiki lists them (RLVa flags some of them extended), RLVa only otherwise; tests/tst_rlvsources.cpp checks every mark ----
      // interaction and teleport
      {"accepttprequest", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"accepttprequest"}, "Teleport requests are accepted automatically; with a UUID as option: only from that avatar", Dialect::Rlv, Group::Core},
      {"tprequest", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"tprequest"}, "No teleport requests; with a UUID as option: an exception", Dialect::Rlv, Group::Core},
      {"tplocal", AllowAddRemove, OptionUse::Optional, {V::Number}, {"tplocal"}, "No teleport within the region farther than the limit (or the distance given as option)", Dialect::Rlv, Group::Core},
      {"interact", AllowAddRemove, OptionUse::None, {}, {"interact"}, "No interaction with the world (touch, edit and similar)", Dialect::Rlv, Group::Interaction},
      {"touchhud", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {"touchhud"}, "Cannot touch HUD objects; with a UUID as option: an exception", Dialect::Rlv, Group::Interaction},
      {"sendgesture", AllowAddRemove, OptionUse::None, {}, {"sendgesture"}, "Gestures cannot send chat", Dialect::Rlv, Group::Interaction},
      {"showself", AllowAddRemove, OptionUse::None, {}, {"showself"}, "Your own avatar is hidden from you", Dialect::RlvaOnly, Group::Interaction},
      {"showselfhead", AllowAddRemove, OptionUse::None, {}, {"showselfhead"}, "Your own head attachments are hidden from you", Dialect::RlvaOnly, Group::Interaction},
      {"shownearby", AllowAddRemove, OptionUse::None, {}, {"shownearby"}, "The list of people nearby is hidden", Dialect::Rlv, Group::Interaction},
      {"viewtransparent", AllowAddRemove, OptionUse::None, {}, {"viewtransparent"}, "Transparent objects cannot be highlighted", Dialect::RlvaOnly, Group::Interaction, true, "recorded only: the real view does not change"},
      {"viewwireframe", AllowAddRemove, OptionUse::None, {}, {"viewwireframe"}, "The wireframe view is locked", Dialect::RlvaOnly, Group::Interaction, true, "recorded only: the real view does not change"},
      {"allowidle", AllowAddRemove, OptionUse::None, {}, {"allowidle"}, "The idle (away) timeout is lengthened to 30 minutes", Dialect::RlvaOnly, Group::Interaction},
      {"sendchannel_except", AllowAddRemove, OptionUse::Optional, {V::Channel}, {}, "Chat only on the listed channel (option: channel); blocks every other channel", Dialect::Rlv, Group::Core},
      // shared folder
      {"sharedwear", AllowAddRemove, OptionUse::None, {}, {"sharedwear"}, "Items from the shared folder cannot be worn", Dialect::Rlv, Group::Inventory},
      {"sharedunwear", AllowAddRemove, OptionUse::None, {}, {"sharedunwear"}, "Items from the shared folder cannot be taken off", Dialect::Rlv, Group::Inventory},
      // camera
      {"setcam_avdistmin", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Minimum camera distance from the avatar (option: metres)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_avdistmax", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Maximum camera distance from the avatar (option: metres)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_origindistmin", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Minimum camera distance from the camera origin (option: metres)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_origindistmax", AllowAddRemove, OptionUse::Required, {V::Number}, {}, "Maximum camera distance from the camera origin (option: metres)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_focus", AllowForce, OptionUse::Optional, {}, {}, "Forces the camera focus or position to an object, avatar or position (option: target)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not move"},
      {"setcam_fov", AllowForce, OptionUse::Optional, {V::Unchecked, V::Number}, {}, "Forces the vertical field of view (option: angle)", Dialect::Rlv, Group::Camera, true, "recorded only: the real camera does not change"},
      {"setcam_mode", AllowForce, OptionUse::Optional, {V::Unchecked, V::CameraMode}, {}, "Switches the camera mode, e.g. mouselook or thirdview (option: mode)", Dialect::RlvaOnly, Group::Camera, true, "recorded only: the real camera does not change"},
      // questions answered on a channel
      {"findfolders", AllowReply, OptionUse::Optional, {}, {}, "Lists every shared folder whose name contains the option", Dialect::Rlv, Group::Reply, false, "answers from the #RLV folder of the run (rlv_folders)"},
      {"getcommand", AllowReply, OptionUse::Optional, {}, {}, "Lists the behaviours this viewer knows whose name contains the option", Dialect::RlvaOnly, Group::Reply},
      {"getheightoffset", AllowReply, OptionUse::None, {}, {}, "Answers the avatar height offset", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers 0"},
      {"getaddattachnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the attachment points where something can be added", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getaddoutfitnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the clothing layers where something can be added", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getattachnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the attachment points that are worn", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getoutfitnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the clothing layers that are worn", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getremattachnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the attachment points where something can be removed", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getremoutfitnames", AllowReply, OptionUse::Optional, {}, {}, "Lists the clothing layers where something can be removed", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no avatar: answers empty"},
      {"getcam_avdist", AllowReply, OptionUse::None, {}, {}, "Answers the current camera distance from the avatar", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_avdistmin", AllowReply, OptionUse::None, {}, {}, "Answers the active minimum camera distance from the avatar", Dialect::Rlv, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_avdistmax", AllowReply, OptionUse::None, {}, {}, "Answers the active maximum camera distance from the avatar", Dialect::Rlv, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_fov", AllowReply, OptionUse::None, {}, {}, "Answers the current field of view (radians)", Dialect::Rlv, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_fovmin", AllowReply, OptionUse::None, {}, {}, "Answers the active minimum field of view (radians)", Dialect::Rlv, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_fovmax", AllowReply, OptionUse::None, {}, {}, "Answers the active maximum field of view (radians)", Dialect::Rlv, Group::Reply, false, "the sandbox has no camera: answers empty"},
      {"getcam_textures", AllowReply, OptionUse::None, {}, {}, "Answers the UUID of the forced texture, if any", Dialect::RlvaOnly, Group::Reply, false, "the sandbox has no camera: answers empty"},
      // ---- RLVa only: more secure forms (RLVa makes a _sec form of every behaviour it flags strict) ----
      {"accepttp_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {}, "Teleport offers are accepted automatically, and exceptions of other objects do not count; held as state", Dialect::RlvaOnly, Group::Core},
      {"accepttprequest_sec", AllowAddRemove, OptionUse::Optional, {V::Uuid}, {}, "Teleport requests are accepted automatically, and exceptions of other objects do not count; held as state", Dialect::RlvaOnly, Group::Core},
      {"recvchatfrom_sec", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot hear public chat from one avatar, and exceptions of other objects do not count (option: that avatar's UUID)", Dialect::RlvaOnly, Group::Core},
      {"recvemotefrom_sec", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot see emotes from one avatar, and exceptions of other objects do not count (option: that avatar's UUID)", Dialect::RlvaOnly, Group::Core},
      {"recvimfrom_sec", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot receive instant messages from one avatar, and exceptions of other objects do not count (option: that avatar's UUID)", Dialect::RlvaOnly, Group::Core},
      {"sendimto_sec", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot send instant messages to one avatar, and exceptions of other objects do not count (option: that avatar's UUID)", Dialect::RlvaOnly, Group::Core},
      {"startim_sec", AllowAddRemove, OptionUse::Optional, {V::UuidOrDistance}, {"startim"}, "Cannot start a new instant message conversation, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::RlvaOnly, Group::Core},
      {"startimto_sec", AllowAddRemove, OptionUse::Required, {V::Uuid}, {}, "Cannot start a conversation with one avatar, and exceptions of other objects do not count (option: that avatar's UUID)", Dialect::RlvaOnly, Group::Core},
      {"sendchannel_except_sec", AllowAddRemove, OptionUse::Optional, {V::Channel}, {}, "Chat only on the listed channel, and exceptions of other objects do not count (option: channel)", Dialect::RlvaOnly, Group::Core},
      {"shownametags_sec", AllowAddRemove, OptionUse::Optional, {V::UuidOrNumber}, {"shownametags"}, "Name tags above avatars are hidden, and exceptions of other objects do not count; with a UUID as option: an exception", Dialect::RlvaOnly, Group::Interaction},
      // ---- RLVa only: other names of the shared folder force commands (addoutfit... = attach...) ----
      {"addoutfitall", AllowForce, OptionUse::Required, {}, {}, "Another name of attachall", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitover", AllowForce, OptionUse::Required, {}, {}, "Another name of attachover", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitallover", AllowForce, OptionUse::Required, {}, {}, "Another name of attachallover", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitthis", AllowForce, OptionUse::Optional, {}, {}, "Another name of attachthis (=force)", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitallthis", AllowForce, OptionUse::Optional, {}, {}, "Another name of attachallthis (=force)", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitthisover", AllowForce, OptionUse::Optional, {}, {}, "Another name of attachthisover", Dialect::RlvaOnly, Group::Inventory},
      {"addoutfitallthisover", AllowForce, OptionUse::Optional, {}, {}, "Another name of attachallthisover", Dialect::RlvaOnly, Group::Inventory},
    };
    return table;
  }

  const QStringList& clothingLayers()
  {
    static const QStringList list = {"gloves", "jacket", "pants", "shirt", "shoes", "skirt", "socks", "underpants",
                                     "undershirt", "skin", "eyes", "hair", "shape", "alpha", "tattoo", "physics",
                                     "universal"};
    return list;
  }

  const QStringList& attachmentPoints()
  {
    static const QStringList list = {"none", "chest", "skull", "left shoulder", "right shoulder", "left hand", "right hand",
                                     "left foot", "right foot", "spine", "pelvis", "mouth", "chin", "left ear", "right ear",
                                     "left eyeball", "right eyeball", "nose", "r upper arm", "r forearm", "l upper arm",
                                     "l forearm", "right hip", "r upper leg", "r lower leg", "left hip", "l upper leg",
                                     "l lower leg", "stomach", "left pec", "right pec", "center 2", "top right", "top",
                                     "top left", "center", "bottom left", "bottom", "bottom right", "neck", "root",
                                     "left ring finger", "right ring finger", "tail base", "tail tip", "left wing",
                                     "right wing", "jaw", "alt left ear", "alt right ear", "alt left eye", "alt right eye",
                                     "tongue", "groin", "left hind foot", "right hind foot"};
    return list;
  }

  // Both dialects answer the same lists: Kokua (plain RLV, 3 Dec 2026) and Firestorm (RLVa 2.4.2, 4 Dec 2026)
  // both gave 17 layers and 56 points.
  const QStringList& clothingLayers(Mode) { return clothingLayers(); }
  const QStringList& attachmentPoints(Mode) { return attachmentPoints(); }

  QString wornString(const QStringList& names, const QString& option)
  {
    if (option.isEmpty()) return QString(names.size(), QLatin1Char('0'));
    return names.contains(option) ? QStringLiteral("0") : QString();
  }

  // setdebug_<name>, setenv_<name>, getdebug_<name>, getenv_<name>: any name after the prefix
  static const QVector<Behaviour>& families()
  {
    static const QVector<Behaviour> list =
    {
      {"setdebug_", AllowForce, OptionUse::Required, {}, {}, "Sets one debug setting (setdebug_<name>:<value>=force)", Dialect::Rlv, Group::Environment, true, "recorded only: no debug setting changes"},
      {"setenv_", AllowForce, OptionUse::Required, {}, {}, "Sets one sky or water setting (setenv_<name>:<value>=force)", Dialect::Rlv, Group::Environment, true, "recorded only: the real sky and water do not change"},
      {"getdebug_", AllowReply, OptionUse::None, {}, {}, "Answers one debug setting (getdebug_<name>=<channel>); the sandbox answers the value last set with setdebug_<name>, or empty", Dialect::Rlv, Group::Reply},
      {"getenv_", AllowReply, OptionUse::None, {}, {}, "Answers one sky or water setting (getenv_<name>=<channel>); the sandbox answers the value last set with setenv_<name>, or empty", Dialect::Rlv, Group::Reply},
    };
    return list;
  }

  QString canonicalName(const QString& name)
  {
    const Behaviour* behaviour = findBehaviour(name);
    return (behaviour && !behaviour->alias.isEmpty()) ? behaviour->alias : name;
  }

  const Behaviour* findBehaviour(const QString& name)
  {
    for (const Behaviour& behaviour : behaviours())
      if (behaviour.name == name) return &behaviour;
    for (const Behaviour& family : families())
      if (name.length() > family.name.length() && name.startsWith(family.name)) return &family;
    return nullptr;
  }

  const Behaviour* findBehaviour(const QString& name, Mode mode)
  {
    const Behaviour* behaviour = findBehaviour(name);
    if (behaviour && behaviour->dialect == Dialect::RlvaOnly && mode == Mode::Rlv) return nullptr;
    if (behaviour && behaviour->dialect == Dialect::RlvOnly && mode == Mode::Rlva) return nullptr;
    return behaviour;
  }

  QStringList behaviourNames(Mode mode)
  {
    QStringList names;
    for (const Behaviour& behaviour : behaviours())
      if (findBehaviour(behaviour.name, mode)) names << behaviour.name;
    return names;
  }

  QString modeName(Mode mode)
  {
    return mode == Mode::Rlva ? QStringLiteral("rlva") : QStringLiteral("rlv");
  }

  bool parseMode(const QString& text, Mode& mode)
  {
    const QString lower = text.trimmed().toLower();
    if (lower == QLatin1String("rlv")) { mode = Mode::Rlv; return true; }
    if (lower == QLatin1String("rlva")) { mode = Mode::Rlva; return true; }
    return false;
  }

  QString groupName(Group group)
  {
    switch (group)
    {
      case Group::Core: return QStringLiteral("core");
      case Group::Inventory: return QStringLiteral("inventory");
      case Group::Camera: return QStringLiteral("camera");
      case Group::Environment: return QStringLiteral("environment");
      case Group::Interaction: return QStringLiteral("interaction");
      case Group::Reply: return QStringLiteral("reply");
    }
    return QStringLiteral("core");
  }

  // ---- option value types (docs/RLV_OPTION_TYPES.md) ----
  // Each reader below follows the RLVa (or C library) function named in its comment, on
  // the plain ASCII text of the option. They only say whether the text fits; the
  // sandbox keeps the option as text.

  namespace
  {
    bool isSpace(char c)
    {
      return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
    }

    // the option as 8-bit text; false when it holds anything but ASCII (no RLVa
    // reader below accepts such a character where it matters, and the names are ASCII)
    bool ascii(const QString& text, std::string& out)
    {
      out.clear();
      out.reserve(text.size());
      for (const QChar c : text)
      {
        if (c.unicode() > 0x7f) return false;
        out.push_back(static_cast<char>(c.unicode()));
      }
      return true;
    }

    // A decimal number at text[pos] as strtof reads it: leading white space, a sign,
    // digits with a point and an exponent, inf, nan or a 0x hexadecimal number. Moves
    // pos past it and gives its value. false when there is no number or it is out of
    // range (std::stof throws then, and RLVa treats that as a bad option).
    bool readFloat(const std::string& text, size_t& pos, float& value)
    {
      size_t i = pos;
      while (i < text.size() && isSpace(text[i])) i++;
      bool negative = false;
      if (i < text.size() && (text[i] == '+' || text[i] == '-')) { negative = text[i] == '-'; i++; }
      const char* first = text.data() + i;
      const char* last = text.data() + text.size();
      value = 0;
      if (last - first >= 2 && first[0] == '0' && (first[1] == 'x' || first[1] == 'X'))
      {
        const std::from_chars_result hex = std::from_chars(first + 2, last, value, std::chars_format::hex);
        if (hex.ec == std::errc::result_out_of_range) return false;
        if (hex.ec == std::errc()) pos = static_cast<size_t>(hex.ptr - text.data());
        else { value = 0; pos = i + 1; }   // strtof reads the "0" and stops at the "x"
      }
      else
      {
        if (first < last && (*first == '+' || *first == '-')) return false;   // a second sign
        const std::from_chars_result r = std::from_chars(first, last, value, std::chars_format::general);
        if (r.ec != std::errc()) return false;
        pos = static_cast<size_t>(r.ptr - text.data());
      }
      if (negative) value = -value;
      return true;
    }

    // std::stof: a number at the start; text after it is ignored
    bool stofFits(const std::string& text, float* out = nullptr)
    {
      size_t pos = 0;
      float value = 0;
      if (!readFloat(text, pos, value)) return false;
      if (out) *out = value;
      return true;
    }

    // std::stoi (strtol in base 10, then the int range): white space, a sign, digits;
    // text after the digits is ignored
    bool stoiFits(const std::string& text, long long& value)
    {
      size_t i = 0;
      while (i < text.size() && isSpace(text[i])) i++;
      bool negative = false;
      if (i < text.size() && (text[i] == '+' || text[i] == '-')) { negative = text[i] == '-'; i++; }
      if (i >= text.size() || text[i] < '0' || text[i] > '9') return false;
      long long v = 0;
      for (; i < text.size() && text[i] >= '0' && text[i] <= '9'; i++)
      {
        v = v * 10 + (text[i] - '0');
        if (v > 2147483648LL) return false;   // out of range for int either way
      }
      v = negative ? -v : v;
      if (v > std::numeric_limits<int>::max() || v < std::numeric_limits<int>::min()) return false;
      value = v;
      return true;
    }

    // LLStringUtil::convertToS32: trims white space, then reads an int as a stream does
    // (a sign, digits; text after them is ignored; out of range fails)
    bool convertToS32Fits(const std::string& text, long long& value)
    {
      size_t a = 0, b = text.size();
      while (a < b && isSpace(text[a])) a++;
      while (b > a && isSpace(text[b - 1])) b--;
      if (a == b) return false;
      return stoiFits(text.substr(a, b - a), value);
    }

    // LLUUID::set(text, false): 36 characters, hex digits except at places 9, 14, 19 and
    // 24, where any character is skipped; also the old 35 character form, which has no
    // character at place 24. An empty text is the null key (only reached for an empty option).
    bool uuidFits(const std::string& text)
    {
      if (text.empty()) return true;
      const bool broken = text.size() == 35;
      if (text.size() != 36 && !broken) return false;
      for (size_t i = 0; i < text.size(); i++)
      {
        const bool skipped = i == 8 || i == 13 || i == 18 || (!broken && i == 23);
        if (skipped) continue;
        const char c = text[i];
        const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
        if (!hex) return false;
      }
      return true;
    }

    // LLUUID::parseUUID: not empty, white space at both ends trimmed, then LLUUID::validate
    // (the same rules as above)
    bool textureUuidFits(const std::string& text)
    {
      size_t a = 0, b = text.size();
      while (a < b && isSpace(text[a])) a++;
      while (b > a && isSpace(text[b - 1])) b--;
      if (a == b) return false;
      return uuidFits(text.substr(a, b - a));
    }

    // sscanf(text, "%f/%f/%f"): n numbers, each after optional white space, with a "/"
    // right after each but the last; text after the last number is ignored
    bool vectorFits(const std::string& text, int n)
    {
      if (text.empty()) return false;
      size_t pos = 0;
      for (int k = 0; k < n; k++)
      {
        float value = 0;
        if (!readFloat(text, pos, value)) return false;
        if (k < n - 1)
        {
          if (pos >= text.size() || text[pos] != '/') return false;
          pos++;
        }
      }
      return true;
    }

    // RlvBehaviourRecvSendStartIMHandler: <dist_min>[;<dist_max>], split at every ";"
    // (empty parts count), at most two parts, each read by std::stof; neither may be below 0
    bool distanceFits(const std::string& text)
    {
      std::vector<std::string> parts;
      size_t start = 0;
      for (;;)
      {
        const size_t semicolon = text.find(';', start);
        parts.push_back(text.substr(start, semicolon == std::string::npos ? std::string::npos : semicolon - start));
        if (semicolon == std::string::npos) break;
        start = semicolon + 1;
      }
      if (parts.size() > 2) return false;
      for (const std::string& part : parts)
      {
        float value = 0;
        if (!stofFits(part, &value) || value < 0) return false;
      }
      return true;
    }

    QString example(ValueType type)
    {
      switch (type)
      {
        case ValueType::None: return QString();
        case ValueType::Uuid:
        case ValueType::TextureUuid: return QStringLiteral("Use a key of 36 characters, like 0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f0.");
        case ValueType::UuidOrDistance: return QStringLiteral("Use a key, or metres such as 20 or 5;20.");
        case ValueType::UuidOrNumber: return QStringLiteral("Use a key, or metres such as 20.");
        case ValueType::Number: return QStringLiteral("Use a number such as 1.5.");
        case ValueType::Integer: return QStringLiteral("Use a whole number such as 2.");
        case ValueType::Channel: return QStringLiteral("Use a whole number from 1.");
        case ValueType::ReplyChannel: return QStringLiteral("Use a channel from 1 to 2147483646.");
        case ValueType::Vector3: return QStringLiteral("Use three numbers such as 0/0/1.");
        case ValueType::Vector4: return QStringLiteral("Use four numbers such as 0/0/0/1.");
        case ValueType::AttachPoint: return QStringLiteral("Use a name such as spine or left hand.");
        case ValueType::Layer: return QStringLiteral("Use a name such as shirt or pants.");
        case ValueType::CameraMode: return QStringLiteral("Use mouselook, thirdperson or reset.");
        case ValueType::Unchecked:
        case ValueType::Notify: break;
      }
      return QString();
    }

    QString what(ValueType type)
    {
      switch (type)
      {
        case ValueType::Uuid:
        case ValueType::TextureUuid: return QStringLiteral("a valid key (UUID)");
        case ValueType::UuidOrDistance: return QStringLiteral("a key or a distance");
        case ValueType::UuidOrNumber: return QStringLiteral("a key or a number");
        case ValueType::Number: return QStringLiteral("a number");
        case ValueType::Integer: return QStringLiteral("a whole number");
        case ValueType::Channel:
        case ValueType::ReplyChannel: return QStringLiteral("a valid channel");
        case ValueType::Vector3: return QStringLiteral("three numbers x/y/z");
        case ValueType::Vector4: return QStringLiteral("four numbers a/b/c/d");
        case ValueType::AttachPoint: return QStringLiteral("an attachment point");
        case ValueType::Layer: return QStringLiteral("a clothing layer");
        case ValueType::CameraMode: return QStringLiteral("a camera mode");
        case ValueType::None:
        case ValueType::Unchecked:
        case ValueType::Notify: break;
      }
      return QString();
    }
  }

  QString valueTypeName(ValueType type)
  {
    switch (type)
    {
      case ValueType::Unchecked: return QStringLiteral("text");
      case ValueType::None: return QStringLiteral("none");
      case ValueType::Uuid: return QStringLiteral("uuid");
      case ValueType::TextureUuid: return QStringLiteral("texture uuid");
      case ValueType::UuidOrDistance: return QStringLiteral("uuid or distance");
      case ValueType::UuidOrNumber: return QStringLiteral("uuid or number");
      case ValueType::Number: return QStringLiteral("number");
      case ValueType::Integer: return QStringLiteral("integer");
      case ValueType::Channel: return QStringLiteral("channel");
      case ValueType::ReplyChannel: return QStringLiteral("reply channel");
      case ValueType::Vector3: return QStringLiteral("x/y/z");
      case ValueType::Vector4: return QStringLiteral("a/b/c/d");
      case ValueType::AttachPoint: return QStringLiteral("attachment point");
      case ValueType::Layer: return QStringLiteral("clothing layer");
      case ValueType::CameraMode: return QStringLiteral("camera mode");
      case ValueType::Notify: return QStringLiteral("notify channel");
    }
    return QStringLiteral("text");
  }

  const QStringList& rlvaAttachPointNames()
  {
    // the attachment points of the viewer's avatar definition (avatar_lad.xml), lower case
    // as RlvAttachPtLookup keeps them, plus "root"
    static const QStringList list = {
      "chest", "skull", "left shoulder", "right shoulder", "left hand", "right hand", "left foot", "right foot",
      "spine", "pelvis", "mouth", "chin", "left ear", "right ear", "left eyeball", "right eyeball", "nose",
      "r upper arm", "r forearm", "l upper arm", "l forearm", "right hip", "r upper leg", "r lower leg",
      "left hip", "l upper leg", "l lower leg", "stomach", "left pec", "right pec", "center 2", "top right",
      "top", "top left", "center", "bottom left", "bottom", "bottom right", "neck", "avatar center",
      "left ring finger", "right ring finger", "tail base", "tail tip", "left wing", "right wing", "jaw",
      "alt left ear", "alt right ear", "alt left eye", "alt right eye", "tongue", "groin", "left hind foot",
      "right hind foot", "root"};
    return list;
  }

  const QStringList& rlvaLayerNames()
  {
    // LLWearableType's names (llwearabletype.cpp), without "invalid" and "none"
    static const QStringList list = {"shape", "skin", "hair", "eyes", "shirt", "pants", "shoes", "socks", "jacket",
                                     "gloves", "undershirt", "underpants", "skirt", "alpha", "tattoo", "universal",
                                     "physics"};
    return list;
  }

  ValueType valueType(const Behaviour& behaviour, ParamType type)
  {
    switch (type)
    {
      case ParamType::Add:
      case ParamType::Remove: return behaviour.value.restriction;
      case ParamType::Force: return behaviour.value.force;
      default: return ValueType::Unchecked;
    }
  }

  bool optionFits(ValueType type, const QString& option)
  {
    if (option.isEmpty()) return true;
    std::string text;
    const bool plain = ascii(option, text);
    long long number = 0;
    switch (type)
    {
      case ValueType::Unchecked:
      case ValueType::Notify: return true;
      case ValueType::None: return false;
      case ValueType::Uuid: return plain && uuidFits(text);
      case ValueType::TextureUuid: return plain && textureUuidFits(text);
      case ValueType::UuidOrDistance: return plain && (uuidFits(text) || distanceFits(text));
      case ValueType::UuidOrNumber: return plain && (uuidFits(text) || stofFits(text));
      case ValueType::Number: return plain && stofFits(text);
      case ValueType::Integer: return plain && stoiFits(text, number);
      case ValueType::Channel: return plain && stoiFits(text, number) && number > 0;
      case ValueType::ReplyChannel: return plain && convertToS32Fits(text, number) && number > 0 && number < 2147483647LL;
      case ValueType::Vector3: return plain && vectorFits(text, 3);
      case ValueType::Vector4: return plain && vectorFits(text, 4);
      case ValueType::AttachPoint: return rlvaAttachPointNames().contains(option.toLower());
      case ValueType::Layer: return rlvaLayerNames().contains(option);
      case ValueType::CameraMode:
        return option == QLatin1String("mouselook") || option == QLatin1String("thirdperson") || option == QLatin1String("reset");
    }
    return true;
  }

  QString optionProblem(const Command& command, Mode mode)
  {
    if (mode != Mode::Rlva || !command.valid || command.option.isEmpty()) return QString();
    const Behaviour* behaviour = findBehaviour(command.behaviour, mode);
    if (!behaviour) return QString();
    const ValueType type = valueType(*behaviour, command.type);
    if (optionFits(type, command.option)) return QString();
    const QString head = QStringLiteral("@") + command.text + QStringLiteral(": ");
    if (type == ValueType::None)
      return head + QString("RLVa takes no option here. Remove \":%1\".").arg(command.option);
    return head + QString("\"%1\" is not %2. %3").arg(command.option, what(type), example(type));
  }

  QString checkCommand(const Command& command, Mode mode)
  {
    if (!command.valid) return command.error.isEmpty() ? QStringLiteral("bad syntax") : command.error;
    if (command.type == ParamType::Clear) return QString();

    const Behaviour* behaviour = findBehaviour(command.behaviour, mode);
    if (!behaviour) return QString("unknown behaviour \"%1\"").arg(command.behaviour);

    int needed = 0;
    switch (command.type)
    {
      case ParamType::Add:
      case ParamType::Remove: needed = AllowAddRemove; break;
      case ParamType::Force: needed = AllowForce; break;
      case ParamType::Reply: needed = AllowReply; break;
      default: return QStringLiteral("bad syntax");
    }
    // in plain RLV mode a parameter type only RLVa has (the "does not work in Kokua" mark) is missing too
    const int params = mode == Mode::Rlv ? (behaviour->params & ~behaviour->rlvaOnlyParams) : behaviour->params;
    if (!(params & needed))
      return QString("@%1 does not take =%2").arg(command.behaviour, command.param);
    if (behaviour->option == OptionUse::None && !command.option.isEmpty())
      return QString("@%1 takes no option").arg(command.behaviour);
    if (behaviour->option == OptionUse::Required && command.option.isEmpty() && command.type != ParamType::Reply && !emptyIsNullKey(*behaviour, command))
      return QString("@%1 needs an option").arg(command.behaviour);
    return QString();
  }

  const char* const NULL_KEY_TEXT = "00000000-0000-0000-0000-000000000000";

  bool emptyIsNullKey(const Behaviour& behaviour, const Command& command)
  {
    return command.valid && command.option.isEmpty() && (command.type == ParamType::Add || command.type == ParamType::Remove) &&
           behaviour.option == OptionUse::Required && behaviour.value.restriction == ValueType::Uuid;
  }

  QString nullKeyNote(const Command& command, Mode mode)
  {
    // OpenCollar test round 2, gap 6: @sit:=force without a key. RLVa (Firestorm, RlvForceHandler<RLV_BHVR_SIT>)
    // turns the empty or null key into a ground sit; Marine's RLV (Kokua, force_sit) finds no object and does nothing
    if (command.valid && command.type == ParamType::Force && command.behaviour == QLatin1String("sit") &&
        (command.option.isEmpty() || command.option == QLatin1String(NULL_KEY_TEXT)))
      return QStringLiteral("@") + command.text + QStringLiteral(": ") +
             (mode == Mode::Rlva
                ? QStringLiteral("sit without a key (or with the null key) makes the avatar sit on the ground in RLVa (Firestorm), not on an object.")
                : QStringLiteral("sit without a key (or with the null key) does nothing in RLV (Kokua), and makes the avatar sit on the ground in RLVa (Firestorm).")) +
             QStringLiteral(" Put the key of the object after \":\", or use @sitground=force for a ground sit.");
    const Behaviour* behaviour = findBehaviour(command.behaviour, mode);
    if (!behaviour || !emptyIsNullKey(*behaviour, command)) return QString();
    const Help* help = findHelp(command.behaviour);
    return QStringLiteral("@") + command.text + QStringLiteral(": ") +
           QString("%1 without a key is accepted (the viewer reads it as the null key) but blocks nothing. Put the key of an avatar or object after \":\".")
             .arg(command.behaviour) +
           (help ? QString(" Example: %1").arg(help->example) : QString());
  }

  // ---- help for the script editor (lane 1, job R3) ----

  const QVector<Help>& helpRows()
  {
    static const QVector<Help> rows =
    {
#define RLV_HELP(n, e, s) {QStringLiteral(n), QStringLiteral(e), QStringLiteral(s)},
#include "rlvhelp_plain.inc"
#undef RLV_HELP
    };
    return rows;
  }

  const QVector<Behaviour>& familyBehaviours()
  {
    return families();
  }

  const Help* findHelp(const QString& name)
  {
    for (const Help& row : helpRows())
      if (row.name == name) return &row;
    const Behaviour* behaviour = findBehaviour(name);
    if (!behaviour || behaviour->name == name) return nullptr;
    for (const Help& row : helpRows())
      if (row.name == behaviour->name) return &row;
    return nullptr;
  }

  QStringList formsOf(const Behaviour& behaviour)
  {
    QStringList forms;
    if (behaviour.params & AllowAddRemove) forms << QStringLiteral("n") << QStringLiteral("y") << QStringLiteral("add") << QStringLiteral("rem");
    if (behaviour.params & AllowForce) forms << QStringLiteral("force");
    if (behaviour.params & AllowReply) forms << QStringLiteral("<channel>");
    return forms;
  }

  bool formIsRlvaOnly(const Behaviour& behaviour, const QString& form)
  {
    int flag = 0;
    if (form == QLatin1String("force")) flag = AllowForce;
    else if (form == QLatin1String("<channel>")) flag = AllowReply;
    else flag = AllowAddRemove;
    return (behaviour.rlvaOnlyParams & flag) != 0;
  }

  QString formsText(const Behaviour& behaviour, Mode mode, bool withEquals)
  {
    const int params = mode == Mode::Rlv ? (behaviour.params & ~behaviour.rlvaOnlyParams) : behaviour.params;
    const QString eq = withEquals ? QStringLiteral("=") : QString();
    QStringList parts;
    if (params & AllowAddRemove) parts << eq + QStringLiteral("n") << eq + QStringLiteral("y");
    if (params & AllowForce) parts << eq + QStringLiteral("force");
    if (params & AllowReply) parts << (withEquals ? QStringLiteral("=2222 (a channel number)") : QStringLiteral("a channel number such as 2222"));
    if (parts.isEmpty()) return QString();
    if (parts.size() == 1) return parts.first();
    const QString last = parts.takeLast();
    return parts.join(QStringLiteral(", ")) + QStringLiteral(" or ") + last;
  }

  namespace
  {
    // letters to change, add or remove to make one name the other (Levenshtein distance),
    // stopping early once it is past limit
    int distance(const QString& a, const QString& b, int limit)
    {
      if (qAbs(a.size() - b.size()) > limit) return limit + 1;
      std::vector<int> row(size_t(b.size()) + 1);
      for (int j = 0; j <= b.size(); ++j) row[size_t(j)] = j;
      for (int i = 1; i <= a.size(); ++i)
      {
        int diagonal = row[0];
        row[0] = i;
        int best = row[0];
        for (int j = 1; j <= b.size(); ++j)
        {
          const int up = row[size_t(j)];
          const int cost = a.at(i - 1) == b.at(j - 1) ? 0 : 1;
          row[size_t(j)] = std::min({up + 1, row[size_t(j) - 1] + 1, diagonal + cost});
          diagonal = up;
          best = std::min(best, row[size_t(j)]);
        }
        if (best > limit) return limit + 1;
      }
      return row[size_t(b.size())];
    }
  }

  QString nearestName(const QString& name)
  {
    if (name.isEmpty() || name.size() > MAX_BEHAVIOUR_LENGTH) return QString();
    QString best;
    int bestDistance = 3;
    for (const Behaviour& behaviour : behaviours())
    {
      const int d = distance(name, behaviour.name, 2);
      if (d < bestDistance) { bestDistance = d; best = behaviour.name; }
    }
    return best;
  }

  QString plainProblem(const Command& command, Mode mode)
  {
    const QString head = QStringLiteral("@") + command.text + QStringLiteral(": ");
    const Behaviour* known = findBehaviour(command.behaviour);
    if (!command.valid)
    {
      const bool formError = command.error.startsWith(QLatin1String("missing")) || command.error.startsWith(QLatin1String("parameter must"));
      if (known && formError && !command.text.contains(QLatin1Char('=')))
        return head + QString("the = part is missing. End it with %1.").arg(formsText(*known, mode, true));
      if (known && formError && command.param.isEmpty())
        return head + QString("nothing comes after =. Use %1.").arg(formsText(*known, mode));
      if (known && formError)
        return head + QString("%1 is not valid. Use %2.").arg(command.param, formsText(*known, mode));
      return head + (command.error.isEmpty() ? QStringLiteral("this is not an RLV command") : command.error) + QLatin1Char('.');
    }
    if (command.type == ParamType::Clear) return QString();
    if (!known)
    {
      const QString near = nearestName(command.behaviour);
      return head + QString("%1 is not an RLV command. ").arg(command.behaviour)
             + (near.isEmpty() ? QStringLiteral("Check the spelling.") : QString("Did you mean %1?").arg(near));
    }
    if (!findBehaviour(command.behaviour, mode))
      return head + (known->dialect == Dialect::RlvaOnly
                       ? QString("%1 is RLVa only. RLV viewers do not know it.").arg(command.behaviour)
                       : QString("%1 is RLV only. RLVa viewers do not know it.").arg(command.behaviour));
    int needed = 0;
    switch (command.type)
    {
      case ParamType::Add:
      case ParamType::Remove: needed = AllowAddRemove; break;
      case ParamType::Force: needed = AllowForce; break;
      case ParamType::Reply: needed = AllowReply; break;
      default: break;
    }
    const int params = mode == Mode::Rlv ? (known->params & ~known->rlvaOnlyParams) : known->params;
    if (!(params & needed))
    {
      const QString what = command.type == ParamType::Reply ? QStringLiteral("a channel") : QStringLiteral("=") + command.param;
      if (known->params & needed)   // only RLVa has this form
        return head + QString("%1 with %2 is RLVa only. Use %3.").arg(command.behaviour, what, formsText(*known, mode));
      return head + QString("%1 does not take %2. Use %3.").arg(command.behaviour, what, formsText(*known, mode));
    }
    if (known->option == OptionUse::None && !command.option.isEmpty())
      return head + QString("%1 takes no option. Remove \":%2\".").arg(command.behaviour, command.option);
    if (known->option == OptionUse::Required && command.option.isEmpty() && command.type != ParamType::Reply && !emptyIsNullKey(*known, command))
    {
      const Help* help = findHelp(command.behaviour);
      return head + QString("%1 needs an option after \":\".").arg(command.behaviour)
             + (help ? QString(" Example: %1").arg(help->example) : QString());
    }
    return optionProblem(command, mode);
  }
}
