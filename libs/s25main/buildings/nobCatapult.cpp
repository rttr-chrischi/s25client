// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "nobCatapult.h"
#include "GamePlayer.h"
#include "SerializedGameData.h"
#include "helpers/containerUtils.h"
#include "nobMilitary.h"
#include "world/GameWorld.h"
#include "gameData/JobConsts.h"

nobCatapult::nobCatapult(const MapPoint pos, const unsigned char player, const Nation nation)
    : nobUsual(BuildingType::Catapult, pos, player, nation)
{}

nobCatapult::nobCatapult(SerializedGameData& sgd, const unsigned obj_id) : nobUsual(sgd, obj_id)
{
    const unsigned numTargets = sgd.popUnsignedInt();
    selectedTargets_.reserve(numTargets);
    for(unsigned i = 0; i < numTargets; i++)
        selectedTargets_.push_back(sgd.popMapPoint());
}

void nobCatapult::serialize(SerializedGameData& sgd) const
{
    nobUsual::serialize(sgd);
    sgd.pushUnsignedInt(selectedTargets_.size());
    for(const MapPoint target : selectedTargets_)
        helpers::pushPoint(sgd, target);
}

std::vector<const nobMilitary*> nobCatapult::getPossibleTargets() const
{
    return getPossibleTargets(*world, pos, player);
}

std::vector<const nobMilitary*> nobCatapult::getPossibleTargets(const GameWorldBase& world, const MapPoint pos,
                                                                const unsigned char player)
{
    std::vector<const nobMilitary*> result;
    for(const nobBaseMilitary* building : world.lookForMilitaryBuildings(pos, 3))
    {
        // Only real military buildings (no HQ etc.) of enemies which are visible, occupied and in range
        if(building->getGOT() == GO_Type::NobMilitary && world.getPlayer(player).isAttackable(building->getPlayer())
           && world.getNode(building->getPos()).fow[player].visibility == Visibility::Visible
           && !static_cast<const nobMilitary*>(building)->isNewBuilt()
           && world.calcDistance(pos, building->getPos()) <= CATAPULT_MAX_TARGET_RANGE)
        {
            result.push_back(static_cast<const nobMilitary*>(building));
        }
    }
    return result;
}

bool nobCatapult::isTargetSelected(const MapPoint target) const
{
    return helpers::contains(selectedTargets_, target);
}

void nobCatapult::setTargetSelected(const MapPoint target, const bool selected)
{
    if(!selected)
        removeTarget(target);
    else if(!isTargetSelected(target) && helpers::containsIf(getPossibleTargets(), [target](const nobMilitary* bld) {
                return bld->getPos() == target;
            }))
    {
        selectedTargets_.push_back(target);
    }
}

bool nobCatapult::removeTarget(const MapPoint target)
{
    const auto it = helpers::find(selectedTargets_, target);
    if(it == selectedTargets_.end())
        return false;
    selectedTargets_.erase(it);
    return true;
}
