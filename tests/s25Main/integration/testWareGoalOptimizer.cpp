// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "RttrForeachPt.h"
#include "Ware.h"
#include "addons/const_addons.h"
#include "buildings/nobBaseWarehouse.h"
#include "buildings/nobMilitary.h"
#include "buildings/nobUsual.h"
#include "factories/BuildingFactory.h"
#include "figures/nofPassiveSoldier.h"
#include "worldFixtures/TestEventManager.h"
#include "worldFixtures/WorldWithGCExecution.h"
#include "worldFixtures/initGameRNG.hpp"
#include "nodeObjs/noFlag.h"
#include "gameTypes/GameTypesOutput.h"
#include <boost/test/unit_test.hpp>

namespace {
/// A long road from west to east with the HQ in the middle and flags at each 2nd node
struct RoadFixture : WorldWithGCExecution<1, 60, 30>
{
    static constexpr int roadLength = 20; // to each side of the HQ
    GamePlayer& player;
    nobBaseWarehouse& hq;

    RoadFixture(const unsigned numHelpers = 0)
        : player(world.getPlayer(0)), hq(*world.getSpecObj<nobBaseWarehouse>(hqPos))
    {
        initGameRNG();
        GoodsAndPeopleCounts inv;
        inv[Job::Helper] = numHelpers;
        hq.addToInventory(inv, true);
        // Give the whole map to the player
        RTTR_FOREACH_PT(MapPoint, world.getSize())
        {
            MapNode& node = world.getNodeWriteable(pt);
            node.owner = 1;
            node.boundary_stones = {};
        }
        RTTR_FOREACH_PT(MapPoint, world.getSize())
            world.recalcBQAroundPoint(pt);
        this->BuildRoad(hq.getFlagPos(), false, std::vector<Direction>(roadLength, Direction::East));
        this->BuildRoad(hq.getFlagPos(), false, std::vector<Direction>(roadLength, Direction::West));
        for(int x = 2; x < roadLength; x += 2)
        {
            this->SetFlag(getPos(hq.getFlagPos(), x));
            this->SetFlag(getPos(hq.getFlagPos(), -x));
        }
    }
    MapPoint getPos(const MapPoint start, const int offset) const
    {
        return world.makeMapPoint(start + Position(offset, 0));
    }
    noFlag& getFlag(const int offset)
    {
        auto* flag = world.getSpecObj<noFlag>(getPos(hq.getFlagPos(), offset));
        BOOST_TEST_REQUIRE(flag);
        return *flag;
    }
    template<class T = noBuilding>
    T& createBuilding(const BuildingType type, const int offset)
    {
        auto* bld =
          dynamic_cast<T*>(BuildingFactory::createBuilding(world, type, getPos(hqPos, offset), 0, Nation::Romans));
        BOOST_TEST_REQUIRE(bld);
        BOOST_TEST_REQUIRE(bld->isConnected());
        return *bld;
    }
    /// Put a ware at the flag which is on its way to the goal
    Ware& createWare(const GoodType type, noBaseBuilding& goal, const int offset)
    {
        noFlag& flag = getFlag(offset);
        auto ware = std::make_unique<Ware>(type, &goal, &flag);
        Ware& result = *ware;
        player.increaseInventoryWare(type, 1);
        ware->waitAtFlag(flag);
        ware->recalcRoute();
        flag.addWare(std::move(ware));
        return result;
    }
    void addWaresTo(nobBaseWarehouse& wh, const GoodType type, const unsigned count)
    {
        GoodsAndPeopleCounts inv;
        inv[type] = count;
        wh.addToInventory(inv, true);
    }
    /// Make sure all wares were considered
    void optimize()
    {
        for(unsigned i = 0; i < 100; i++)
        {
            em.executeNextGF();
            player.optimizeWareGoals();
        }
    }
};
} // namespace

BOOST_AUTO_TEST_SUITE(WareGoalOptimizer)

BOOST_FIXTURE_TEST_CASE(SwapGoalsOfSameWares, RoadFixture)
{
    auto& millWest = createBuilding<nobUsual>(BuildingType::Mill, -18);
    auto& millEast = createBuilding<nobUsual>(BuildingType::Mill, 18);
    auto& breweryWest = createBuilding<nobUsual>(BuildingType::Brewery, -14);
    Ware& ware1 = createWare(GoodType::Grain, millEast, -10);
    Ware& ware2 = createWare(GoodType::Grain, millWest, 10);
    // Different type -> unchanged although it could be closer
    Ware& water = createWare(GoodType::Water, breweryWest, 12);

    optimize();
    BOOST_TEST(ware1.getGoal() == &millWest);
    BOOST_TEST(ware2.getGoal() == &millEast);
    BOOST_TEST((ware1.getNextDir() == RoadPathDirection::West));
    BOOST_TEST((ware2.getNextDir() == RoadPathDirection::East));
    BOOST_TEST(water.getGoal() == &breweryWest);
    BOOST_TEST(millWest.areThereAnyOrderedWares());
    BOOST_TEST(millEast.areThereAnyOrderedWares());

    // Stays like this
    optimize();
    BOOST_TEST(ware1.getGoal() == &millWest);
    BOOST_TEST(ware2.getGoal() == &millEast);
}

BOOST_FIXTURE_TEST_CASE(NoSwapForSmallImprovement, RoadFixture)
{
    auto& millWest = createBuilding<nobUsual>(BuildingType::Mill, 14);
    auto& millEast = createBuilding<nobUsual>(BuildingType::Mill, 18);
    Ware& ware1 = createWare(GoodType::Grain, millEast, -10);
    Ware& ware2 = createWare(GoodType::Grain, millWest, -6);
    optimize();
    BOOST_TEST(ware1.getGoal() == &millEast);
    BOOST_TEST(ware2.getGoal() == &millWest);
}

BOOST_FIXTURE_TEST_CASE(DeliverFromCloserWarehouse, RoadFixture)
{
    auto& storehouse = createBuilding<nobBaseWarehouse>(BuildingType::Storehouse, 14);
    auto& mill = createBuilding<nobUsual>(BuildingType::Mill, 18);
    Ware& ware = createWare(GoodType::Grain, mill, -4);

    // No grain in the storehouse
    optimize();
    BOOST_TEST(ware.getGoal() == &mill);

    addWaresTo(storehouse, GoodType::Grain, 3);
    optimize();
    BOOST_TEST(ware.getGoal() == &hq);
    BOOST_TEST((ware.getNextDir() == RoadPathDirection::East));
    BOOST_TEST(storehouse.getInventory()[GoodType::Grain] == 2u);
    BOOST_TEST(mill.areThereAnyOrderedWares());
}

BOOST_FIXTURE_TEST_CASE(OptimizeCoins, RoadFixture)
{
    std::array<nobMilitary*, 2> blds = {&createBuilding<nobMilitary>(BuildingType::Watchtower, -18),
                                        &createBuilding<nobMilitary>(BuildingType::Watchtower, 18)};
    Ware& coin1 = createWare(GoodType::Coins, *blds[1], -10);
    Ware& coin2 = createWare(GoodType::Coins, *blds[0], 10);
    optimize();
    BOOST_TEST(coin1.getGoal() == blds[0]);
    BOOST_TEST(coin2.getGoal() == blds[1]);
}

struct RoadWithCarriersFixture : RoadFixture
{
    RoadWithCarriersFixture() : RoadFixture(40) {}
};

BOOST_FIXTURE_TEST_CASE(OptimizedWaresAreDelivered, RoadWithCarriersFixture)
{
    // Wait until carriers are at their roads
    RTTR_SKIP_GFS(1000);
    // Without workers so no wares are consumed
    auto& smelterWest = createBuilding<nobUsual>(BuildingType::Ironsmelter, -18);
    auto& smelterEast = createBuilding<nobUsual>(BuildingType::Ironsmelter, 18);
    // Multiple wares which are also carried while the goal is changed
    for(const int offset : {4, 8, 12})
    {
        createWare(GoodType::IronOre, smelterEast, -offset);
        createWare(GoodType::IronOre, smelterWest, offset);
    }
    for(unsigned i = 0; i < 1500; i++)
    {
        em.executeNextGF();
        player.optimizeWareGoals();
    }
    BOOST_TEST(smelterWest.getNumWares(0) == 3u);
    BOOST_TEST(smelterEast.getNumWares(0) == 3u);
    BOOST_TEST(!smelterWest.areThereAnyOrderedWares());
    BOOST_TEST(!smelterEast.areThereAnyOrderedWares());
}

BOOST_AUTO_TEST_SUITE_END()
