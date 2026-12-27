// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "world/FishStock.h"
#include "EventManager.h"
#include "GlobalGameSettings.h"
#include "addons/AddonFishReproduction.h"
#include "addons/const_addons.h"
#include "helpers/containerUtils.h"
#include "pathfinding/PathConditionHuman.h"
#include "random/Random.h"
#include "world/GameWorld.h"
#include "gameTypes/Resource.h"
#include <algorithm>

namespace {
/// Number of game frames after which each node was handled once
constexpr unsigned REPRODUCTION_INTERVAL = 500;
/// Relative chance for each fish at a node to get offspring. The chance of an empty node is 1
constexpr unsigned CHANCE_PER_FISH = 4;
/// Fishers walk up to 7 nodes and fish at the nodes around them
constexpr unsigned FISHING_RADIUS = 8;

/// With this value a node with a single fish gets another one after REPRODUCTION_INTERVAL * maxChance / CHANCE_PER_FISH
/// game frames on average
unsigned getMaxChance(const FishReproduction speed)
{
    switch(speed)
    {
        case FishReproduction::Slow: return 1080;
        case FishReproduction::Fast: return 270;
        default: return 540;
    }
}
} // namespace

bool isFishReproductionEnabled(const GlobalGameSettings& ggs)
{
    return ggs.isEnabled(AddonId::FISH_REPRODUCTION) && !ggs.isEnabled(AddonId::INEXHAUSTIBLE_FISH);
}

void reproduceFish(GameWorld& world)
{
    const GlobalGameSettings& ggs = world.getGGS();
    if(!isFishReproductionEnabled(ggs))
        return;
    const auto maxChance = getMaxChance(static_cast<FishReproduction>(ggs.getSelection(AddonId::FISH_REPRODUCTION)));

    const unsigned width = world.getWidth();
    const unsigned numNodes = width * world.getHeight();
    for(unsigned idx = world.getEvMgr().getCurrentGF() % REPRODUCTION_INTERVAL; idx < numNodes;
        idx += REPRODUCTION_INTERVAL)
    {
        const MapPoint pt(idx % width, idx / width);
        Resource resource = world.getNode(pt).resources;
        // The type is kept when all fish have been caught
        if(resource.getType() != ResourceType::Fish || resource.getAmount() >= MAX_FISH_PER_NODE)
            continue;
        const unsigned chance = std::max(1u, resource.getAmount() * CHANCE_PER_FISH);
        if(static_cast<unsigned>(RANDOM.rand(RANDOM_CONTEXT2(0), maxChance)) < chance)
        {
            resource.setAmount(resource.getAmount() + 1u);
            world.setResource(pt, resource);
        }
    }
}

std::optional<unsigned> getFishStockInPercent(const GameWorldBase& world, const MapPoint fisheryPos)
{
    const PathConditionHuman isWalkable(world);
    unsigned amount = 0, maxAmount = 0;
    for(const MapPoint pt : world.getPointsInRadius(fisheryPos, FISHING_RADIUS))
    {
        const Resource resource = world.getNode(pt).resources;
        if(resource.getType() != ResourceType::Fish
           || !helpers::containsIf(world.getNeighbours(pt),
                                   [&isWalkable](const MapPoint nb) { return isWalkable.isNodeOk(nb); }))
        {
            continue;
        }
        amount += std::min<unsigned>(resource.getAmount(), MAX_FISH_PER_NODE);
        maxAmount += MAX_FISH_PER_NODE;
    }
    if(!maxAmount)
        return std::nullopt;
    return amount * 100u / maxAmount;
}
