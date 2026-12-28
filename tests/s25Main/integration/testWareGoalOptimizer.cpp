// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "RttrForeachPt.h"
#include "Ware.h"
#include "addons/const_addons.h"
#include "buildings/noBuildingSite.h"
#include "buildings/nobBaseWarehouse.h"
#include "buildings/nobHarborBuilding.h"
#include "buildings/nobMilitary.h"
#include "buildings/nobUsual.h"
#include "factories/BuildingFactory.h"
#include "figures/nofPassiveSoldier.h"
#include "worldFixtures/CreateSeaWorld.h"
#include "worldFixtures/TestEventManager.h"
#include "worldFixtures/WorldFixture.h"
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
    noBuildingSite& createBuildingSite(const BuildingType type, const int offset)
    {
        const MapPoint pos = getPos(hqPos, offset);
        auto* site = new noBuildingSite(type, pos, 0);
        world.setNO(pos, site);
        BOOST_TEST_REQUIRE(site->isConnected());
        return *site;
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

BOOST_FIXTURE_TEST_CASE(SwapGoalWithWarehouseSite, RoadFixture)
{
    // Building sites of warehouses can't fetch wares from their flag, so the ware needs to be moved away first
    for(const auto type : {BuildingType::Storehouse, BuildingType::HarborBuilding})
    {
        auto& site = createBuildingSite(type, type == BuildingType::Storehouse ? -18 : -14);
        auto& metalworks =
          createBuilding<nobUsual>(BuildingType::Metalworks, type == BuildingType::Storehouse ? 18 : 14);
        const int siteOffset = site.getPos().x - hqPos.x;
        Ware& wareAtSite = createWare(GoodType::Boards, metalworks, siteOffset);
        Ware& otherWare = createWare(GoodType::Boards, site, 10);
        optimize();
        BOOST_TEST_REQUIRE(wareAtSite.getGoal() == &site);
        BOOST_TEST_REQUIRE(otherWare.getGoal() == &metalworks);
        BOOST_TEST((wareAtSite.getNextDir() != RoadPathDirection::NorthWest));
        BOOST_TEST((wareAtSite.getNextDir() != RoadPathDirection::None));
    }
}

BOOST_FIXTURE_TEST_CASE(DeliverToWarehouseSiteFromCloserWarehouse, RoadFixture)
{
    auto& storehouse = createBuilding<nobBaseWarehouse>(BuildingType::Storehouse, 14);
    auto& site = createBuildingSite(BuildingType::Storehouse, 18);
    addWaresTo(hq, GoodType::Boards, 100);
    addWaresTo(hq, GoodType::Stones, 100);
    addWaresTo(storehouse, GoodType::Stones, 20);
    Ware& ware = createWare(GoodType::Stones, site, -4);
    const unsigned numStones = storehouse.getInventory()[GoodType::Stones];
    BOOST_TEST_REQUIRE(!player.hasEmergency());
    optimize();
    BOOST_TEST(ware.getGoal() != &site);
    BOOST_TEST(storehouse.getInventory()[GoodType::Stones] < numStones);
}

BOOST_FIXTURE_TEST_CASE(LimitGoalChanges, RoadFixture)
{
    auto& millWest = createBuilding<nobUsual>(BuildingType::Mill, -18);
    auto& millEast = createBuilding<nobUsual>(BuildingType::Mill, 18);
    Ware& ware1 = createWare(GoodType::Grain, millWest, -10);
    Ware& ware2 = createWare(GoodType::Grain, millEast, 10);
    // A new ware for each swap so only the 1st one reaches the limit
    for(unsigned i = 0; i < Ware::MAX_GOAL_CHANGES; i++)
    {
        BOOST_TEST_REQUIRE(ware1.canChangeGoal());
        Ware& other = createWare(GoodType::Grain, ware1.getGoal() == &millWest ? millEast : millWest, 0);
        Ware::swapGoals(ware1, other);
        BOOST_TEST(other.canChangeGoal());
    }
    BOOST_TEST(!ware1.canChangeGoal());
    BOOST_TEST(ware2.canChangeGoal());
    // Neither considered itself nor as a partner although this would be shorter
    BOOST_TEST_REQUIRE(ware1.getGoal() == &millEast);
    createWare(GoodType::Grain, millWest, 12);
    optimize();
    BOOST_TEST(ware1.getGoal() == &millEast);
}

/// 2 harbors which are only connected by ship with a long road at the first one
struct HarborFixture : WorldFixture<CreateWaterWorld, 1, 40, 42>, GCExecutor
{
    GamePlayer& player;
    nobHarborBuilding &harbor1, &harbor2;
    nobUsual *mill1, *mill2;

    GameWorld& getWorld() override { return world; }

    template<class T>
    T& create(const BuildingType type, const MapPoint pos)
    {
        auto* bld = dynamic_cast<T*>(BuildingFactory::createBuilding(world, type, pos, 0, Nation::Romans));
        BOOST_TEST_REQUIRE(bld);
        return *bld;
    }

    HarborFixture()
        : player(world.getPlayer(0)),
          harbor1(create<nobHarborBuilding>(BuildingType::HarborBuilding, world.getHarborPoint(HarborId(1)))),
          harbor2(create<nobHarborBuilding>(BuildingType::HarborBuilding, world.getHarborPoint(HarborId(2))))
    {
        initGameRNG();
        const MapPoint hqPos = player.getHQPos();
        mill1 = &create<nobUsual>(BuildingType::Mill, world.makeMapPoint(hqPos + Position(6, 0)));
        mill2 = &create<nobUsual>(BuildingType::Mill, world.makeMapPoint(harbor2.getPos() - Position(2, 0)));
        const MapPoint hqFlagPos = world.getNeighbour(hqPos, Direction::SouthEast);
        const int distanceToHq = hqFlagPos.x - harbor1.getFlagPos().x;
        this->BuildRoad(harbor1.getFlagPos(), false, std::vector<Direction>(distanceToHq, Direction::East));
        this->BuildRoad(hqFlagPos, false, std::vector<Direction>(6, Direction::East));
        this->BuildRoad(harbor2.getFlagPos(), false, std::vector<Direction>(2, Direction::West));
        for(const int x : {-4, -2, 2, 4})
            this->SetFlag(world.makeMapPoint(hqFlagPos + Position(x, 0)));
        BOOST_TEST_REQUIRE(mill1->isConnected());
        BOOST_TEST_REQUIRE(mill2->isConnected());
    }

    Ware& createWare(noBaseBuilding& goal, const MapPoint pos)
    {
        auto* flag = world.getSpecObj<noFlag>(pos);
        BOOST_TEST_REQUIRE(flag);
        auto ware = std::make_unique<Ware>(GoodType::Grain, &goal, flag);
        Ware& result = *ware;
        player.increaseInventoryWare(GoodType::Grain, 1);
        ware->waitAtFlag(*flag);
        ware->recalcRoute();
        BOOST_TEST_REQUIRE(ware->getGoal() == &goal);
        flag->addWare(std::move(ware));
        return result;
    }

    void optimize()
    {
        for(unsigned i = 0; i < 100; i++)
        {
            em.executeNextGF();
            player.optimizeWareGoals();
        }
    }
};

BOOST_FIXTURE_TEST_CASE(NoAdditionalShipPassages, HarborFixture)
{
    // The ware arrived by ship. Swapping the goals is shorter in total but requires to ship it back
    Ware& arrivedWare = createWare(*mill1, harbor1.getFlagPos());
    Ware& otherWare = createWare(*mill2, world.makeMapPoint(mill1->getFlagPos() - Position(2, 0)));
    optimize();
    BOOST_TEST(arrivedWare.getGoal() == mill1);
    BOOST_TEST(otherWare.getGoal() == mill2);
}

BOOST_FIXTURE_TEST_CASE(SaveShipPassages, HarborFixture)
{
    // Both wares would need a ship but none after swapping their goals
    Ware& ware1 = createWare(*mill2, mill1->getFlagPos());
    Ware& ware2 = createWare(*mill1, mill2->getFlagPos());
    optimize();
    BOOST_TEST(ware1.getGoal() == mill1);
    BOOST_TEST(ware2.getGoal() == mill2);
}

BOOST_AUTO_TEST_SUITE_END()
