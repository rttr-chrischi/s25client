// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "WareGoalOptimizer.h"
#include "EventManager.h"
#include "FindWhConditions.h"
#include "GamePlayer.h"
#include "Ware.h"
#include "buildings/nobBaseWarehouse.h"
#include "pathfinding/RoadPathFinder.h"
#include "world/GameWorld.h"
#include "nodeObjs/noRoadNode.h"
#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

namespace {
/// Number of game frames between 2 calls for the same player
constexpr unsigned INTERVAL = 50;
/// Maximum number of wares for which a better goal is searched per call
constexpr unsigned MAX_WARES_PER_CALL = 8;
/// Changing a goal must shorten the way by at least this distance...
constexpr unsigned MIN_SAVED_DISTANCE = 10;
/// ... and at least by this percentage to avoid changing goals back and forth
constexpr unsigned MIN_SAVED_PERCENT = 25;

/// Maximum length which is still a sufficient improvement
unsigned getMaxNewLength(const unsigned oldLength)
{
    if(oldLength < MIN_SAVED_DISTANCE)
        return 0;
    return std::min(oldLength - MIN_SAVED_DISTANCE, oldLength * (100u - MIN_SAVED_PERCENT) / 100u);
}

struct PathInfo
{
    unsigned length;
    unsigned numShipPassages;
};

class Optimizer
{
public:
    Optimizer(GamePlayer& player, std::vector<Ware*> wares)
        : player_(player), world_(player.getGameWorld()), wares_(std::move(wares))
    {}

    void handleWare(Ware& ware)
    {
        // The goal of this ware might have been changed or removed by handling another one
        if(!ware.canChangeGoal() || getDistance(ware, *ware.getGoal()) < MIN_SAVED_DISTANCE)
            return;
        if(!trySwap(ware))
            tryDeliverFromWarehouse(ware);
    }

private:
    unsigned getDistance(const Ware& ware, const noRoadNode& goal) const
    {
        return world_.calcDistance(ware.getLocation()->getPos(), goal.getPos());
    }

    /// Get the path with the length including penalties for traffic or nothing if it is longer than the maximum
    std::optional<PathInfo> getPath(const noRoadNode& from, const noRoadNode& to,
                                    const unsigned maxLength = std::numeric_limits<unsigned>::max()) const
    {
        PathInfo result;
        if(!world_.getRoadPathFinder().findPath(from, to, true, maxLength, nullptr, &result.length, nullptr, nullptr,
                                                &result.numShipPassages))
            return std::nullopt;
        return result;
    }

    /// A carried ware must reach the flag first and would block the carrier if there is no space for it
    static bool canGoTo(const Ware& ware, const noBaseBuilding& goal)
    {
        return !ware.isCarried() || goal.getFlagPos() != ware.getLocation()->getPos();
    }

    bool trySwap(Ware& ware)
    {
        noBaseBuilding& goal = *ware.getGoal();
        const unsigned distance = getDistance(ware, goal);

        // Use the air-line distance to find the most promising partner
        Ware* partner = nullptr;
        unsigned bestSaving = MIN_SAVED_DISTANCE - 1;
        for(Ware* other : wares_)
        {
            if(other->type != ware.type || !other->canChangeGoal() || other->getGoal() == &goal)
                continue;
            const noBaseBuilding& otherGoal = *other->getGoal();
            const unsigned oldDistance = distance + getDistance(*other, otherGoal);
            const unsigned newDistance = getDistance(ware, otherGoal) + getDistance(*other, goal);
            if(oldDistance > newDistance + bestSaving && canGoTo(ware, otherGoal) && canGoTo(*other, goal))
            {
                bestSaving = oldDistance - newDistance;
                partner = other;
            }
        }
        if(!partner)
            return false;

        const auto path = getPath(*ware.getLocation(), goal);
        const auto partnerPath = getPath(*partner->getLocation(), *partner->getGoal());
        if(!path || !partnerPath)
            return false;
        // Neither ware may need more ships than before even if the sum is shorter.
        // Otherwise a ware which arrived by ship could be sent back again and again
        const unsigned maxLength = getMaxNewLength(path->length + partnerPath->length);
        const auto newPath = getPath(*ware.getLocation(), *partner->getGoal(), maxLength);
        if(!newPath || newPath->numShipPassages > path->numShipPassages)
            return false;
        const auto newPartnerPath = getPath(*partner->getLocation(), goal, maxLength - newPath->length);
        if(!newPartnerPath || newPartnerPath->numShipPassages > partnerPath->numShipPassages)
            return false;

        Ware::swapGoals(ware, *partner);
        return true;
    }

    bool tryDeliverFromWarehouse(Ware& ware)
    {
        noBaseBuilding& goal = *ware.getGoal();
        // Building sites of warehouses need their materials like any other
        if(nobBaseWarehouse::isStorehouseGOT(goal.getGOT()))
            return false;
        // Don't take construction materials out of the warehouses in an emergency
        if(player_.hasEmergency() && (ware.type == GoodType::Boards || ware.type == GoodType::Stones))
            return false;

        const unsigned maxDistance = getDistance(ware, goal) - MIN_SAVED_DISTANCE;
        nobBaseWarehouse* supplier = nullptr;
        nobBaseWarehouse* receiver = nullptr;
        unsigned supplierDistance = maxDistance + 1, receiverDistance = maxDistance + 1;
        const FW::HasMinWares hasWare(ware.type, 1);
        const FW::AcceptsWareButNoSend acceptsWare(ware.type);
        for(nobBaseWarehouse* wh : player_.getBuildingRegister().getStorehouses())
        {
            const unsigned distanceToGoal = world_.calcDistance(wh->getPos(), goal.getPos());
            if(distanceToGoal < supplierDistance && hasWare(*wh))
            {
                supplierDistance = distanceToGoal;
                supplier = wh;
            }
            const unsigned distanceToWare = getDistance(ware, *wh);
            if(distanceToWare < receiverDistance && acceptsWare(*wh) && canGoTo(ware, *wh))
            {
                receiverDistance = distanceToWare;
                receiver = wh;
            }
        }
        if(!supplier || !receiver || supplierDistance + receiverDistance > maxDistance)
            return false;

        const auto path = getPath(*ware.getLocation(), goal);
        if(!path)
            return false;
        const unsigned maxLength = getMaxNewLength(path->length);
        const auto supplierPath = getPath(*supplier, goal, maxLength);
        if(!supplierPath)
            return false;
        const auto receiverPath = getPath(*ware.getLocation(), *receiver, maxLength - supplierPath->length);
        if(!receiverPath || supplierPath->numShipPassages + receiverPath->numShipPassages > path->numShipPassages)
            return false;

        // Order first so the goal does not miss a ware
        if(!supplier->orderWare(ware.type, goal))
            return false;
        ware.changeGoal(*receiver);
        return true;
    }

    GamePlayer& player_;
    GameWorld& world_;
    std::vector<Ware*> wares_;
};
} // namespace

void optimizeWareGoals(GamePlayer& player, const std::list<Ware*>& wares)
{
    // Spread the players over the interval
    const unsigned curGF = player.getGameWorld().getEvMgr().getCurrentGF() + player.getPlayerId();
    if(curGF % INTERVAL != 0)
        return;

    std::vector<Ware*> candidates;
    std::copy_if(wares.begin(), wares.end(), std::back_inserter(candidates),
                 [](const Ware* ware) { return ware->canChangeGoal(); });
    if(candidates.empty())
        return;

    // Continue with other wares in each call
    const size_t numWares = std::min<size_t>(candidates.size(), MAX_WARES_PER_CALL);
    const size_t firstWare = static_cast<size_t>(curGF / INTERVAL) * MAX_WARES_PER_CALL;
    Optimizer optimizer(player, candidates);
    for(size_t i = 0; i < numWares; i++)
        optimizer.handleWare(*candidates[(firstWare + i) % candidates.size()]);
}
