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
#include "helpers/containerUtils.h"
#include "helpers/toString.h"
#include "world/GameWorldBase.h"
#include "world/GameWorldView.h"
#include "gameData/BuildingConsts.h"
#include <algorithm>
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
constexpr Extent windowSize(330, 350);
} // namespace

bool iwCatapult::Target::operator==(const Target& rhs) const
{
    return std::tie(pos, isSelected, buildingName, playerName, distance)
           == std::tie(rhs.pos, rhs.isSelected, rhs.buildingName, rhs.playerName, rhs.distance);
}

iwCatapult::iwCatapult(GameWorldView& gwv, GameCommandFactory& gcFactory, nobUsual* const building)
    : iwBuilding(gwv, gcFactory, building, windowSize), catapult_(static_cast<const nobCatapult&>(*building))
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
             ctrlTable::Columns{{"", 60, SRT::String},
                                {_("Target"), 330, SRT::String},
                                {_("Player"), 360, SRT::String},
                                {_("Distance"), 250, SRT::Number}});
    addTextButton(ID_btToggle, DrawPoint(16, 271), Extent(160, 32), TextureColor::Green2, _("Select/Deselect"),
                  NormalFont,
                  _("Shoot only at the selected targets. Without a selection targets are chosen randomly."));
    addImageButton(ID_btGoToTarget, DrawPoint(180, 271), Extent(30, 32), TextureColor::Grey,
                   LOADER.getImageN("io", 107), _("Go to target"));
    updateTargets();
}

std::vector<iwCatapult::Target> iwCatapult::collectTargets() const
{
    std::vector<Target> result;
    const GameWorldBase& world = gwv.getWorld();
    for(const nobMilitary* bld : catapult_.getPossibleTargets())
    {
        result.push_back(Target{bld->getPos(), catapult_.isTargetSelected(bld->getPos()),
                                _(BUILDING_NAMES[bld->getBuildingType()]), world.getPlayer(bld->getPlayer()).name,
                                world.calcDistance(catapult_.getPos(), bld->getPos())});
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Target& lhs, const Target& rhs) { return lhs.distance < rhs.distance; });
    return result;
}

void iwCatapult::updateTargets()
{
    auto newTargets = collectTargets();
    if(newTargets == targets_)
        return;

    auto* table = getCtrl<ctrlTable>(ID_tblTargets);
    std::optional<MapPoint> highlighted;
    if(table->getSelection() && *table->getSelection() < targets_.size())
        highlighted = targets_[*table->getSelection()].pos;

    targets_ = std::move(newTargets);
    table->deleteAllItems();
    std::optional<unsigned> newSelection;
    for(unsigned i = 0; i < targets_.size(); i++)
    {
        const Target& target = targets_[i];
        table->addRow(
          {target.isSelected ? "X" : "", target.buildingName, target.playerName, helpers::toString(target.distance)});
        if(target.pos == highlighted)
            newSelection = i;
    }
    table->setSelection(newSelection);
}

void iwCatapult::toggleTarget(const unsigned row)
{
    if(row < targets_.size())
        gcFactory.SetCatapultTarget(building->getPos(), targets_[row].pos, !targets_[row].isSelected);
}

void iwCatapult::msgPaintBefore()
{
    iwBuilding::msgPaintBefore();
    updateTargets();
}

void iwCatapult::msgButtonClick(const unsigned ctrl_id)
{
    if(ctrl_id != ID_btToggle && ctrl_id != ID_btGoToTarget)
    {
        iwBuilding::msgButtonClick(ctrl_id);
        return;
    }
    const auto selection = getCtrl<ctrlTable>(ID_tblTargets)->getSelection();
    if(!selection || *selection >= targets_.size())
        return;
    if(ctrl_id == ID_btToggle)
        toggleTarget(*selection);
    else
        gwv.moveToMapPt(targets_[*selection].pos);
}

void iwCatapult::msgTableChooseItem(const unsigned /*ctrl_id*/, const unsigned selection)
{
    toggleTarget(selection);
}
