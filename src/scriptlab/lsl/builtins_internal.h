/*
 * PinglyMotion Script Lab - LSL interpreter: what the built-in function files share
 *
 * The functions that run in the sandbox (the enum Fn) and the helpers their code uses. Every
 * built-in function is run by one of the Interpreter::callBuiltin... members in the files
 * builtins_<family>.cpp; Interpreter::callBuiltin (builtins.cpp) finds the function and hands it on.
 * The helpers are inline: this header is only for the builtins_*.cpp files. The helpers of the
 * function families are in builtins_detail_*.h, which this header includes at its end.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_BUILTINS_INTERNAL_H
#define LSL_BUILTINS_INTERNAL_H

#include <algorithm>
#include <cmath>
#include <limits>

#include <QByteArray>
#include <QCryptographicHash>
#include <QHash>
#include <QRegularExpression>

#include "builtins.h"
#include "interp.h"
#include "scriptlab/utf8cut.h"

namespace lsl
{

namespace builtin_detail
{

// the functions that run in the sandbox
enum class Fn
{
  OwnerSay, Say, Whisper, Shout, RegionSay, RegionSayTo, InstantMessage, Dialog, GetPos, GetAttached, GetOwnerKey,
  Listen, ListenRemove, ListenControl, SetTimerEvent, Sleep,
  GetTime, ResetTime, GetAndResetTime, GetUnixTime,
  GetOwner, GetKey, Key2Name, GetObjectName, GetScriptName, GenerateKey, ResetScript,
  RequestPermissions, GetPermissions, GetPermissionsKey, StartAnimation, StopAnimation,
  DetectedKey, DetectedName, GetFreeMemory, GetUsedMemory,
  GetListLength, List2String, List2Integer, List2Float, List2Key, List2Vector, List2Rot,
  List2List, DeleteSubList, ListInsertList, ListFindList, ListSort, DumpList2String,
  ParseString2List, ParseStringKeepNulls, CSV2List, List2CSV, GetListEntryType,
  StringLength, SubStringIndex, GetSubString, DeleteSubString, InsertString, ToUpper, ToLower, StringTrim,
  Abs, Fabs, Round, Floor, Ceil, Sqrt, Pow, Sin, Cos, Tan, Atan2, Frand, VecMag, VecNorm, VecDist,
  MessageLinked, GetLinkNumber,
  LinksetDataWrite, LinksetDataRead, LinksetDataDelete, LinksetDataReset, LinksetDataListKeys,
  LinksetDataAvailable, LinksetDataCountKeys,
  // queue 1 item 5 (a): what the OpenCollar collar needs
  LinksetDataDeleteFound, LinksetDataFindKeys, ListFindListNext, SetAgentRot,
  // step 9b-1: pure functions and simple object state
  Euler2Rot, Rot2Euler, Rot2Fwd, Rot2Left, Rot2Up, AxisAngle2Rot, RotBetween,
  ListReplaceList, List2ListStrided, ListSortStrided, ReplaceSubString,
  StringToBase64, Base64ToString, IntegerToBase64, Base64ToInteger, MD5String, SHA1String, EscapeURL, UnescapeURL,
  GetStartParameter, GetObjectDesc, SetObjectDesc, SetObjectName, GetScale, GetNumberOfPrims,
  // step 9b-3: prim state without effects, L$ logic, record-only stubs
  SetText, SetAlpha, SetColor, SetTexture, SetLinkColor, SetLinkAlpha, SetLinkTexture, GetColor, GetAlpha, GetTexture,
  SetPrimitiveParams, SetLinkPrimitiveParams, SetLinkPrimitiveParamsFast, GetPrimitiveParams, GetLinkPrimitiveParams,
  SetPos, SetRot, GetRot, GetLocalRot, GetLocalPos, GetRootPosition, GetRootRotation, SetStatus, GetStatus, SetSitText,
  TextBox, TransferLindenDollars,
  ParticleSystem, LinkParticleSystem, TriggerSound, PlaySound, LoopSound, StopSound, PreloadSound, TargetOmega, LoadURL,
  // step 9b-4: simulated inventory, notecards, rezzing
  GetInventoryNumber, GetInventoryName, GetInventoryType, GetInventoryKey, GiveInventory, RemoveInventory,
  GetNotecardLine, GetNumberOfNotecardLines, RezObject, RezAtRoot,
  // several objects (Script Lab gap list): giving a list, remote script load, inventory drop, item creator and description
  GiveInventoryList, RemoteLoadScriptPin, SetRemoteScriptAccessPin, AllowInventoryDrop, GetInventoryCreator, GetInventoryDesc,
  // step 9b-5: sitting and pose balls
  SitTarget, LinkSitTarget, AvatarOnSitTarget, AvatarOnLinkSitTarget, UnSit, GetAnimationList, GetAnimation, GetAgentInfo,
  // step 9b-6: controls
  TakeControls, ReleaseControls,
  // step 9b-7: sensors and the detected data
  Sensor, SensorRepeat, SensorRemove, DetectedPos, DetectedRot, DetectedVel, DetectedType, DetectedGroup, DetectedOwner,
  // step 9b-8: more record-only functions, and the animation override
  // land and parcel: canned answers for the one parcel of the sandbox
  GetLandOwnerAt, OverMyLand, GetParcelFlags, GetParcelPrimCount, GetParcelMaxPrims, GetParcelPrimOwners, GetParcelDetails,
  SetParcelMusicURL, GetParcelMusicURL, ReturnObjects, ParcelMediaCommandList, ParcelMediaQuery, ReleaseCamera,
  RecordOnly, SetAnimationOverride, ResetAnimationOverride, GetAnimationOverride,
  // step 9b-9: HTTP requests with canned replies (never on the network)
  HTTPRequest,
  // gap list 2, step 2: cheap reads and state of the object itself
  Die, GetVel, GetMass, SetScale, SetLocalRot, GetLinkName, GetLinkKey, DetectedLinkNumber, GetObjectPermMask,
  GetInventoryPermMask, GetObjectDetails, SameGroup, SetScriptState, GetScriptState, ResetOtherScript, GetCreator, GetUsername,
  // gap list 2, step 3: region and avatar reads
  GetRegionName, GetRegionCorner, Ground, Water, GetAgentSize, GetAgentList, RequestAgentData, GetSunDirection, GetTimeOfDay,
  GetTimestamp, GetWallclock, GetDate,
  // gap list 2, step 4: money, web server and mail stubs (no L$, no network, no mail)
  GiveMoney, Email, GetNextEmail, RequestURL, RequestSecureURL, ReleaseURL, GetFreeURLs, HTTPResponse, GetHTTPHeader,
  // gap list 2, step 5: prim media (record only: nothing is fetched or played)
  SetPrimMediaParams, GetPrimMediaParams, ClearPrimMedia,
  // second gap list, step 6, part 3: a simple motion model (llMoveToTarget stays record-only, a later job)
  ApplyImpulse, SetBuoyancy,
  // second round of pure functions: JSON, llListRandomize, llLog, llAcos and three rotation helpers
  JsonGetValue, JsonSetValue, JsonValueType, List2Json, Json2List, ListRandomize, Log, Acos, Axes2Rot, AngleBetween, Rot2Axis,
  Asin, Log10,
  // third gap list run, steps 1 to 3: limit reads, llTarget, region reads
  SetRegionPos, ListStatistics, Rot2Angle, XorBase64, XorBase64StringsCorrect, ModPow, SetForce, GetForce, SetVelocity,
  GetMemoryLimit, SetMemoryLimit, GetNumberOfSides, GetLinkNumberOfSides, GetObjectPrimCount, GetObjectMass, GetBoundingBox,
  GetEnergy, Target, TargetRemove, GetRegionTimeDilation, GetRegionFPS, GetRegionAgentCount, GetSimulatorHostname,
  // third gap list run, steps 7 to 9: damage, keyframed motion, linking objects
  SetDamage, SetKeyframedMotion, CreateLink, BreakAllLinks,
  // third gap list run, steps 13 to 15: ray casts, land editing, landmark data, texture reads and transforms, scale factor, object animations
  CastRay, ModifyLand, RequestInventoryData, TextureTransform, GetTextureOffset, GetTextureRot, GetTextureScale,
  GetMinScaleFactor, GetMaxScaleFactor, ScaleByFactor, GetObjectAnimationNames, StartObjectAnimation, StopObjectAnimation,
  // leftover reads and media: display names, simulator data, environment, clock, link media, touch face data
  GetDisplayName, RequestDisplayName, RequestUsername, RequestSimulatorData, GetGMTclock, GetEnv,
  SetLinkMedia, GetLinkMedia, ClearLinkMedia,
  DetectedTouchFace, DetectedTouchUV, DetectedTouchST, DetectedTouchNormal, DetectedTouchBinormal, DetectedTouchPos,
  // avatar and camera: attach and detach (record only), attached list, language, camera reads, teleports (record only)
  AttachToAvatar, DetachFromAvatar, GetAttachedList, GetAgentLanguage, GetCameraPos, GetCameraRot, GetCameraView, Teleport,
  // steps 16 and 17: llCloud, and the deprecated XML-RPC remote data functions
  Cloud, OpenRemoteData, CloseRemoteData, RemoteDataSetRegion, SendRemoteData, RemoteDataReply,
  // step 18: physics reads and settings, rotation targets, llBreakLink, ground and region reads
  GetAccel, GetCenterOfMass, GetGeometricCenter, GetMassMKS, GetOmega, GetPhysicsMaterial, SetPhysicsMaterial, GetTorque, SetTorque,
  SetForceAndTorque, SetAngularVelocity, RotTarget, RotTargetRemove, BreakLink, DetectedGrab, EdgeOfWorld, GroundContour,
  GroundNormal, GroundSlope, GetRegionFlags, Wind, ScriptDanger, GetSPMaxMemory,
  // step 19: the key-value store, the experience functions, simulator statistics, the profiler and estate access
  CreateKeyValue, ReadKeyValue, UpdateKeyValue, DeleteKeyValue, DataSizeKeyValue, KeyCountKeyValue, KeysKeyValue,
  AgentInExperience, GetExperienceDetails, GetExperienceErrorMessage, RequestExperiencePermissions,
  GetSimStats, ScriptProfiler, ManageEstateAccess,
  // job 23: the newer string, list, hash and avatar-name functions of Second Life's lsl-definitions
  Char, Ord, Hash, SHA256String, ComputeHash, HMAC, List2ListSlice, ListFindStrided, Name2Key, RequestUserKey, IsFriend,
  GetStartString,
  // WP-08 gap job, group 1 (builtins_gap.cpp): colour conversion, notecard reads from the cache, protected Linkset Data,
  // per-link sound, render materials
  Linear2sRGB, SRGB2Linear, GetNotecardLineSync, FindNotecardTextSync, FindNotecardTextCount,
  LinksetDataWriteProtected, LinksetDataReadProtected, LinksetDataDeleteProtected, LinksetDataCountFound,
  LinkPlaySound, LinkStopSound, LinkAdjustSoundVolume, LinkSetSoundQueueing, LinkSetSoundRadius,
  SetRenderMaterial, SetLinkRenderMaterial, GetRenderMaterial, IsLinkGLTFMaterial,
  // group 2: sky, sun, moon, day cycle, environment settings, ground textures
  GetEnvironment, SetEnvironment, ReplaceEnvironment, SetAgentEnvironment, ReplaceAgentEnvironment,
  GetDayLength, GetDayOffset, GetRegionDayLength, GetRegionDayOffset, GetSunRotation, GetMoonRotation, GetMoonDirection,
  GetRegionSunRotation, GetRegionMoonRotation, GetRegionSunDirection, GetRegionMoonDirection, GetRegionTimeOfDay, SetGroundTexture,
  // group 3: sitting, viewer and world, experience, inventory and rezzing, RSA
  GetLinkSitFlags, SetLinkSitFlags, SitOnLink, MapBeacon, OpenFloater, WorldPosToHUD, GetVisualParams, TargetedEmail,
  SetParcelForSale, GetAttachedListFiltered, ClearExperience, ClearExperiencePermissions, GetExperienceList, SetExperienceKey,
  GetInventoryAcquireTime, GiveAgentInventory, TransferOwnership, GetObjectLinkKey, RezObjectWithParams, DerezObject,
  DetectedRezzer, SignRSA, VerifyRSA,
  Damage, AdjustDamage, DetectedDamage, GetHealth, GetGameControlMode, GetGameControlModeAxes, GetGameControlModeButtons,
  // WP-08, the last 15: pathfinding (simulated character on flat open ground) and the three god-mode functions
  CreateCharacter, DeleteCharacter, UpdateCharacter, NavigateTo, PatrolPoints, WanderWithin, Pursue, Evade, FleeFrom,
  ExecCharacterCmd, GetClosestNavPoint, GetStaticPath, GodLikeRezObject, SetInventoryPermMask, SetObjectPermMask
};

// indices Start..End of a string or list of this length, as LSL counts them: negative counts
// from the end, and Start > End means everything except the part between them
inline std::vector<bool> selected(qint64 length, qint64 start, qint64 end)
{
  std::vector<bool> keep(size_t(qMax<qint64>(length, 0)), false);
  if (start < 0) start += length;
  if (end < 0) end += length;
  if (start <= end)
  {
    for (qint64 i = qMax<qint64>(start, 0); i <= qMin(end, length - 1); ++i) keep[size_t(i)] = true;
  }
  else
  {
    for (qint64 i = 0; i <= qMin(end, length - 1); ++i) keep[size_t(i)] = true;
    for (qint64 i = qMax<qint64>(start, 0); i < length; ++i) keep[size_t(i)] = true;
  }
  return keep;
}

inline const Value* listAt(const Value& list, qint32 index)
{
  qint64 i = index;
  const qint64 n = qint64(list.list.size());
  if (i < 0) i += n;
  if (i < 0 || i >= n) return nullptr;
  return &list.list[size_t(i)];
}

inline bool sameElement(const Value& a, const Value& b)
{
  if (a.type != b.type) return false;
  switch (a.type)
  {
    case Type::Integer: return a.i == b.i;
    case Type::Float: return a.f[0] == b.f[0];
    case Type::String:
    case Type::Key: return a.s == b.s;
    case Type::Vector: return a.f[0] == b.f[0] && a.f[1] == b.f[1] && a.f[2] == b.f[2];
    case Type::Rotation: return a.f[0] == b.f[0] && a.f[1] == b.f[1] && a.f[2] == b.f[2] && a.f[3] == b.f[3];
    default: return false;
  }
}

// -1, 0 or 1; values of different kinds compare equal (their order is kept)
inline int compareElements(const Value& a, const Value& b)
{
  const bool an = a.type == Type::Integer || a.type == Type::Float;
  const bool bn = b.type == Type::Integer || b.type == Type::Float;
  if (an && bn)
  {
    const float x = a.type == Type::Integer ? float(a.i) : a.f[0];
    const float y = b.type == Type::Integer ? float(b.i) : b.f[0];
    return x < y ? -1 : (x > y ? 1 : 0);
  }
  if ((a.type == Type::String || a.type == Type::Key) && (b.type == Type::String || b.type == Type::Key))
    return a.s < b.s ? -1 : (a.s > b.s ? 1 : 0);
  if (a.type == Type::Vector && b.type == Type::Vector)
  {
    const float x = a.f[0] * a.f[0] + a.f[1] * a.f[1] + a.f[2] * a.f[2];
    const float y = b.f[0] * b.f[0] + b.f[1] * b.f[1] + b.f[2] * b.f[2];
    return x < y ? -1 : (x > y ? 1 : 0);
  }
  return 0;
}

inline QString trim(const QString& s, bool head, bool tail)
{
  auto space = [](QChar c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
  int a = 0, b = s.size();
  if (head) while (a < b && space(s[a])) ++a;
  if (tail) while (b > a && space(s[b - 1])) --b;
  return s.mid(a, b - a);
}

} // namespace builtin_detail

} // namespace lsl

// the helpers of the function families, in this order (each part uses the ones before it)
#include "builtins_detail_values.h"
#include "builtins_detail_prims.h"
#include "builtins_detail_appearance.h"
#include "builtins_detail_physics.h"
#include "builtins_detail_objects.h"

#endif
