// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "iwCatapult.h"
#include "GamePlayer.h"
#include "Loader.h"
#include "buildings/nobCatapult.h"
#include "buildings/nobMilitary.h"
#include "controls/ctrlTable.h"
#include "factories/GameCommandFactory.h"
#include "helpers/toString.h"
#include "world/GameWorldBase.h"
#include "world/GameWorldView.h"
#include "world/MapGeometry.h"
#include "gameData/BuildingConsts.h"
#include "gameData/MapConsts.h"
#include "s25util/StringConversion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>

namespace {
// IDs below 20 are used by iwBuilding
enum
{
    ID_tblTargets = 20,
    ID_btToggle,
    ID_btGoToTarget
};
// IDs of the controls of iwBuilding which need to be moved as this window is wider
enum
{
    ID_imgBuilding = 1,
    ID_btGoToBuilding = 7,
    ID_txtUnoccupied = 10,
    ID_btGoToNext = 12
};
/// Hidden column with the index of the target
constexpr unsigned COL_INDEX = 5;
constexpr Extent windowSize(420, 350);
} // namespace

/// Draws a frame around the target which is highlighted in the table
class iwCatapult::TargetMarker : public IDrawNodeCallback
{
public:
    TargetMarker(GameWorldView& gwv) : gwv_(gwv) { gwv_.addDrawNodeCallback(this); }
    ~TargetMarker() override { gwv_.removeDrawNodeCallback(this); }

    void onDraw(const MapPoint& pt, const DrawPoint& displayPt) override
    {
        if(pt != target)
            return;
        const auto* bld = gwv_.getWorld().getSpecObj<noBaseBuilding>(pt);
        if(!bld)
            return;
        constexpr unsigned color = 0xFFFFFF00;
        constexpr int margin = 4, thickness = 3;
        const ITexture& image = bld->getBuildingImage();
        const DrawPoint topLeft = displayPt - image.getOrigin() - DrawPoint::all(margin);
        const Extent size = image.getSize() + Extent::all(2 * margin);
        const DrawPoint bottomRight = topLeft + DrawPoint(size) - DrawPoint::all(thickness);
        const Extent horizontal(size.x, thickness), vertical(thickness, size.y);
        drawRectangle(Rect(topLeft, horizontal), color);
        drawRectangle(Rect(topLeft, vertical), color);
        drawRectangle(Rect(DrawPoint(topLeft.x, bottomRight.y), horizontal), color);
        drawRectangle(Rect(DrawPoint(bottomRight.x, topLeft.y), vertical), color);
    }

    std::optional<MapPoint> target;

private:
    GameWorldView& gwv_;
};

bool iwCatapult::Target::operator==(const Target& rhs) const
{
    return std::tie(pos, isSelected, buildingName, playerName, distance, direction)
           == std::tie(rhs.pos, rhs.isSelected, rhs.buildingName, rhs.playerName, rhs.distance, rhs.direction);
}

iwCatapult::iwCatapult(GameWorldView& gwv, GameCommandFactory& gcFactory, nobUsual* const building)
    : iwBuilding(gwv, gcFactory, building, windowSize), catapult_(static_cast<const nobCatapult&>(*building)),
      marker_(std::make_unique<TargetMarker>(gwv))
{
    for(const unsigned id : {ID_imgBuilding, ID_txtUnoccupied})
    {
        auto* ctrl = getCtrl<Window>(id);
        ctrl->setPos(DrawPoint(windowSize.x / 2, ctrl->getPos().y));
    }
    for(const unsigned id : {ID_btGoToBuilding, ID_btGoToNext})
    {
        auto* ctrl = getCtrl<Window>(id);
        ctrl->setPos(DrawPoint(windowSize.x - 46, ctrl->getPos().y));
    }

    using SRT = ctrlTable::SortType;
    addTable(ID_tblTargets, DrawPoint(16, 150), Extent(windowSize.x - 32, 115), TextureColor::Grey, NormalFont,
             ctrlTable::Columns{{"", 50, SRT::String},
                                {_("Target"), 250, SRT::String},
                                {_("Player"), 260, SRT::String},
                                {_("Distance"), 210, SRT::Number},
                                {_("Direction"), 230, SRT::String},
                                {"", 0, SRT::Default}});
    addTextButton(ID_btToggle, DrawPoint(16, 271), Extent(160, 32), TextureColor::Green2, _("Select/Deselect"),
                  NormalFont,
                  _("Shoot only at the selected targets. Without a selection targets are chosen randomly."));
    addImageButton(ID_btGoToTarget, DrawPoint(180, 271), Extent(30, 32), TextureColor::Grey,
                   LOADER.getImageN("io", 107), _("Go to target"));
    updateTargets();
}

iwCatapult::~iwCatapult() = default;

std::string iwCatapult::getDirectionName(const GameWorldBase& world, const MapPoint from, const MapPoint target)
{
    // Clockwise starting at the top of the screen
    static constexpr std::array<const char*, 8> names = {gettext_noop("N"),  gettext_noop("NE"), gettext_noop("E"),
                                                         gettext_noop("SE"), gettext_noop("S"),  gettext_noop("SW"),
                                                         gettext_noop("W"),  gettext_noop("NW")};
    const Position fromPos = getNodePos(from);
    // Use the shortest way over the borders of the map
    const Position diff =
      GameWorldView::snapToNearestCopy(getNodePos(target), fromPos, world.getSize() * Extent(TR_W, TR_H)) - fromPos;
    constexpr double pi = 3.14159265358979323846;
    const long idx = std::lround(std::atan2(diff.x, -diff.y) / (pi / 4));
    return _(names[(idx + 8) % 8]);
}

std::optional<MapPoint> iwCatapult::getMarkedTarget() const
{
    return marker_->target;
}

std::vector<iwCatapult::Target> iwCatapult::collectTargets() const
{
    std::vector<Target> result;
    const GameWorldBase& world = gwv.getWorld();
    for(const nobMilitary* bld : catapult_.getPossibleTargets())
    {
        result.push_back(Target{bld->getPos(), catapult_.isTargetSelected(bld->getPos()),
                                _(BUILDING_NAMES[bld->getBuildingType()]), world.getPlayer(bld->getPlayer()).name,
                                world.calcDistance(catapult_.getPos(), bld->getPos()),
                                getDirectionName(world, catapult_.getPos(), bld->getPos())});
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Target& lhs, const Target& rhs) { return lhs.distance < rhs.distance; });
    return result;
}

const iwCatapult::Target* iwCatapult::getHighlightedTarget() const
{
    const auto* table = getCtrl<ctrlTable>(ID_tblTargets);
    const auto selection = table->getSelection();
    return (selection && *selection < table->getNumRows()) ? &getTarget(*selection) : nullptr;
}

const iwCatapult::Target& iwCatapult::getTarget(const unsigned row) const
{
    // The rows may be sorted by the player
    return targets_.at(
      s25util::fromStringClassic<unsigned>(getCtrl<ctrlTable>(ID_tblTargets)->getItemText(row, COL_INDEX)));
}

void iwCatapult::updateTargets()
{
    auto newTargets = collectTargets();
    if(newTargets == targets_)
        return;

    auto* table = getCtrl<ctrlTable>(ID_tblTargets);
    const Target* oldTarget = getHighlightedTarget();
    const auto highlighted = oldTarget ? std::make_optional(oldTarget->pos) : std::nullopt;
    const int sortColumn = table->getSortColumn();
    const TableSortDir sortDir = table->getSortDirection();

    table->deleteAllItems();
    targets_ = std::move(newTargets);
    for(unsigned i = 0; i < targets_.size(); i++)
    {
        const Target& target = targets_[i];
        table->addRow({target.isSelected ? "X" : "", target.buildingName, target.playerName,
                       helpers::toString(target.distance), target.direction, helpers::toString(i)});
    }
    if(sortColumn >= 0)
        table->sortRows(sortColumn, sortDir);
    for(unsigned row = 0; row < table->getNumRows(); row++)
    {
        if(getTarget(row).pos == highlighted)
            table->setSelection(row);
    }
}

void iwCatapult::toggleTarget(const Target& target)
{
    gcFactory.SetCatapultTarget(building->getPos(), target.pos, !target.isSelected);
}

void iwCatapult::msgPaintBefore()
{
    iwBuilding::msgPaintBefore();
    updateTargets();
    const Target* target = getHighlightedTarget();
    marker_->target = target ? std::make_optional(target->pos) : std::nullopt;
}

void iwCatapult::msgButtonClick(const unsigned ctrl_id)
{
    if(ctrl_id != ID_btToggle && ctrl_id != ID_btGoToTarget)
    {
        iwBuilding::msgButtonClick(ctrl_id);
        return;
    }
    const Target* target = getHighlightedTarget();
    if(!target)
        return;
    if(ctrl_id == ID_btToggle)
        toggleTarget(*target);
    else
        gwv.moveToMapPt(target->pos);
}

void iwCatapult::msgTableChooseItem(const unsigned /*ctrl_id*/, const unsigned selection)
{
    toggleTarget(getTarget(selection));
}
