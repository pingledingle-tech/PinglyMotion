/*
 * PinglyMotion Script Lab - the parcels of the sandbox's region (19 Dec 2026)
 *
 * Without the "parcels" option of "region" the whole region is one canned parcel (RegionSettings::parcel*), as before.
 * With it a test lays out several parcels, each made of one or more rectangles on Second Life's 4 by 4 metre blocks,
 * with its own owner, name and flags. The land functions (llGetParcelDetails, llGetParcelMaxPrims, llGetParcelPrimCount,
 * llGetParcelPrimOwners, llGetLandOwnerAt, llGetParcelFlags, llOverMyLand) then answer for the parcel at the position.
 *
 * Facts used (checked 19 Dec 2026):
 *  - a parcel is made of 4x4 m blocks that need not touch, at least 16 m2 and at most 65 536 m2 (wiki "Land")
 *  - a parcel holds region capacity x parcel area / 65 536 land impact, rounded down: 512 m2 of a 20 000 region is 156
 *    (Linden Lab knowledge base, "Managing parcel objects")
 *  - parcels of one owner in one region share one budget: the area of all of them in the formula above, so 1024 + 512 +
 *    512 m2 holds 625, as one 2048 m2 parcel does (same article); llGetParcelMaxPrims(pos, TRUE) gives that total (wiki)
 *  - llGetParcelPrimCount: PARCEL_COUNT_TOTAL leaves out temp-on-rez objects; sim_wide counts every parcel of the same
 *    owner (wiki)
 *  - llGetParcelPrimOwners: owners and their land impact, sorted by key, at most 100, and an empty list without
 *    owner-like rights on the parcel (wiki)
 * The sandbox's choices (not measured): a point inside no parcel of the layout is on no parcel (answers as off the
 * region); land impact is the prim count; nothing is group owned, so PARCEL_COUNT_GROUP and SELECTED give 0.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSL_PARCELS_H
#define LSL_PARCELS_H

#include <vector>

#include <QJsonValue>
#include <QString>

namespace lsl
{

struct RegionSettings;
class World;

// one parcel of the "parcels" option: one or more rectangles of whole 4 m blocks, [x0, y0] up to (not including) [x1, y1]
struct ParcelSpec
{
  struct Rect { int x0 = 0, y0 = 0, x1 = 0, y1 = 0; };
  std::vector<Rect> areas;
  QString name;
  QString description;
  QString owner;                    // empty: the objects' owner
  QString id;                       // PARCEL_DETAILS_ID
  int flags = 0x0800004B;           // fly, scripts, landmark, create objects, all object entry (the canned parcel's flags)
  int area() const;
  bool contains(float x, float y) const;
};

// an object standing on the land: what the parcel counts need (attachments are not on the land)
// the parcel at a point, the canned one or one of the layout
struct ParcelView
{
  bool found = false;
  int index = -1;                   // -1: the canned whole-region parcel
  QString owner, name, description, id;
  int area = 0;
  int flags = 0;
  int capacity = 0;                 // llGetParcelMaxPrims(pos, FALSE), PARCEL_DETAILS_PRIM_CAPACITY
};

namespace Parcels
{
static constexpr int BLOCK = 4;                // metres: parcels are made of 4x4 m blocks
static constexpr int MAX_PARCELS = 4096;       // 65 536 m2 / 16 m2: the most parcels a region can hold
static constexpr int MAX_AREAS = 256;          // rectangles of one parcel: the sandbox's own guard

// the canned whole-region parcel (no "parcels" option); found is true
ParcelView canned(const World& w);
// the parcel at x, y (region coordinates; z does not matter); found is false off the region or outside every parcel
ParcelView at(const World& w, float x, float y);
// land impact a parcel of this area holds in the region: capacity x area / 65 536, rounded down
int capacityFor(const RegionSettings& r, qint64 area);
// llGetParcelMaxPrims(pos, TRUE): the capacity of all land of the parcel's owner in the region
int simWideCapacity(const World& w, const ParcelView& p);
// llGetParcelPrimCount: category PARCEL_COUNT_* (0 total, 1 owner, 2 group, 3 other, 4 selected, 5 temp)
int primCount(World& w, const ParcelView& p, int category, bool simWide);
// llGetParcelPrimOwners without its rights check: owner key and land impact, sorted by key, at most 100 pairs
std::vector<std::pair<QString, int>> primOwners(World& w, const ParcelView& p);
// reads the "parcels" field of "region"; empty when fine
QString read(const QJsonValue& v, std::vector<ParcelSpec>& out);
}

}

#endif
