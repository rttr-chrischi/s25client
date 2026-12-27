// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "addons/const_addons.h"
#include "buildings/nobBaseWarehouse.h"
#include "buildings/nobMilitary.h"
#include "buildings/nobUsual.h"
#include "factories/BuildingFactory.h"
#include "figures/nofPassiveSoldier.h"
#include "worldFixtures/WorldWithGCExecution.h"
#include "worldFixtures/initGameRNG.hpp"
#include "nodeObjs/noFlag.h"
#include "gameTypes/GameTypesOutput.h"
#include "gameTypes/GoodsAndPeopleArray.h"
#include "gameData/MilitaryConsts.h"
#include "gameData/SettingTypeConv.h"
#include <boost/test/data/test_case.hpp>
#include <boost/test/unit_test.hpp>

namespace {
// Time a figure needs for walking from one node to the next on flat terrain
constexpr unsigned GFsPerNode = 20;

struct DemolitionFixture : WorldWithGCExecution<1, 40, 40>
{
    GamePlayer& player;
    nobBaseWarehouse& hq;

    DemolitionFixture() : player(world.getPlayer(0)), hq(*world.getSpecObj<nobBaseWarehouse>(hqPos))
    {
        initGameRNG();
        ggs.setSelection(AddonId::ORDERLY_DEMOLITION, 1);
        // No recruiting to have fixed numbers
        MilitarySettings milSettings = MILITARY_SETTINGS_SCALE;
        milSettings[0] = 0;
        this->ChangeMilitary(milSettings);
        // By default one private stays in reserve and isn't counted
        this->ChangeReserve(hqPos, 0, 0);
    }

    template<class T = noBuilding>
    T& createConnectedBuilding(const BuildingType type, const unsigned distance)
    {
        const MapPoint pos = world.makeMapPoint(hqPos + Position(distance, 0));
        auto* bld = BuildingFactory::createBuilding(world, type, pos, 0, Nation::Romans);
        this->BuildRoad(hq.getFlagPos(), false, std::vector<Direction>(distance, Direction::East));
        auto* typedBld = dynamic_cast<T*>(bld);
        BOOST_TEST_REQUIRE(typedBld);
        BOOST_TEST_REQUIRE(typedBld->isConnected());
        return *typedBld;
    }
    /// Time required to directly return to the HQ with some margin
    static unsigned getReturnTime(const unsigned distance)
    {
        // To flag, along the road, into HQ
        return (1 + distance + 1) * GFsPerNode + 2 * GFsPerNode;
    }
    void addSoldiers(nobMilitary& bld, const unsigned numSoldiers)
    {
        for(unsigned i = 0; i < numSoldiers; i++)
        {
            auto soldier = std::make_unique<nofPassiveSoldier>(bld.getPos(), 0, &bld, &bld, 0);
            player.increaseInventoryJob(soldier->getJobType(), 1);
            auto& soldierRef = world.addFigure(bld.getPos(), std::move(soldier));
            soldierRef.walkToGoal();
        }
        BOOST_TEST_REQUIRE(bld.getNumTroops() == numSoldiers);
    }
};
} // namespace

BOOST_AUTO_TEST_SUITE(OrderlyDemolition)

BOOST_DATA_TEST_CASE_F(DemolitionFixture, WarehouseInhabitantsReturnDirectly,
                       boost::unit_test::data::make({false, true}), isEnabled)
{
    constexpr unsigned distance = 6;
    constexpr unsigned numFarmers = 25;
    constexpr unsigned numSoldiers = 11;
    ggs.setSelection(AddonId::ORDERLY_DEMOLITION, isEnabled);
    auto& wh = createConnectedBuilding<nobBaseWarehouse>(BuildingType::Storehouse, distance);
    GoodsAndPeopleCounts inv;
    inv[Job::Farmer] = numFarmers;
    inv[Job::Private] = numSoldiers;
    wh.addToInventory(inv, true);
    const auto numFarmersBefore = hq.getNumRealFigures(Job::Farmer);
    const auto numSoldiersBefore = hq.getNumRealFigures(Job::Private);

    this->DestroyBuilding(wh.getPos());
    RTTR_SKIP_GFS(getReturnTime(distance) + 20u); // Need to leave in multiple phases

    const auto numReturned =
      hq.getNumRealFigures(Job::Farmer) - numFarmersBefore + hq.getNumRealFigures(Job::Private) - numSoldiersBefore;
    if(isEnabled)
        BOOST_TEST(numReturned == numFarmers + numSoldiers);
    else
        BOOST_TEST(numReturned < numFarmers + numSoldiers);
}

BOOST_FIXTURE_TEST_CASE(OnlyOwnDemolitionIsOrderly, DemolitionFixture)
{
    constexpr unsigned distance = 6;
    auto& bld = createConnectedBuilding<nobMilitary>(BuildingType::Guardhouse, distance);
    addSoldiers(bld, 2);
    const auto numSoldiersBefore = hq.getNumRealFigures(Job::Private);
    // Destroyed by e.g. a catapult
    world.destroyNO(bld.getPos());
    RTTR_SKIP_GFS(getReturnTime(distance));
    BOOST_TEST(hq.getNumRealFigures(Job::Private) == numSoldiersBefore);
}

BOOST_FIXTURE_TEST_CASE(SoldiersReturnDirectly, DemolitionFixture)
{
    constexpr unsigned distance = 6;
    auto& bld = createConnectedBuilding<nobMilitary>(BuildingType::Guardhouse, distance);
    addSoldiers(bld, 2);
    const auto numSoldiersBefore = hq.getNumRealFigures(Job::Private);
    this->DestroyBuilding(bld.getPos());
    RTTR_SKIP_GFS(getReturnTime(distance));
    BOOST_TEST(hq.getNumRealFigures(Job::Private) == numSoldiersBefore + 2u);
}

BOOST_FIXTURE_TEST_CASE(SoldiersReturnDirectlyWhenFlagIsLostWithTerritory, DemolitionFixture)
{
    constexpr unsigned distance = HQ_RADIUS + 2;
    const MapPoint bldPos = world.makeMapPoint(hqPos + Position(distance, 0));
    auto* bld = dynamic_cast<nobMilitary*>(
      BuildingFactory::createBuilding(world, BuildingType::Guardhouse, bldPos, 0, Nation::Romans));
    BOOST_TEST_REQUIRE(bld);
    addSoldiers(*bld, 2);
    this->BuildRoad(hq.getFlagPos(), false, std::vector<Direction>(distance, Direction::East));
    const auto flagPos = bld->getFlagPos();
    const auto numSoldiersBefore = hq.getNumRealFigures(Job::Private);
    this->DestroyBuilding(bldPos);
    BOOST_TEST_REQUIRE(!world.getSpecObj<noFlag>(flagPos));
    RTTR_SKIP_GFS(getReturnTime(distance));
    BOOST_TEST(hq.getNumRealFigures(Job::Private) == numSoldiersBefore + 2u);
}

BOOST_FIXTURE_TEST_CASE(WorkerReturnsDirectly, DemolitionFixture)
{
    constexpr unsigned distance = 4;
    GoodsAndPeopleCounts inv;
    inv[Job::Miller] = 1;
    hq.addToInventory(inv, true);
    const auto numWorkers = hq.getNumRealFigures(Job::Miller);
    auto& mill = createConnectedBuilding<nobUsual>(BuildingType::Mill, distance);
    RTTR_EXEC_TILL(getReturnTime(distance) + 100u, mill.hasWorker());
    BOOST_TEST_REQUIRE(hq.getNumRealFigures(Job::Miller) == numWorkers - 1u);
    this->DestroyBuilding(mill.getPos());
    RTTR_SKIP_GFS(getReturnTime(distance));
    BOOST_TEST(hq.getNumRealFigures(Job::Miller) == numWorkers);
}

BOOST_FIXTURE_TEST_CASE(WithoutWarehouseConnectionInhabitantsUseOtherFlag, DemolitionFixture)
{
    constexpr unsigned distance = 5;
    const MapPoint bldPos = world.makeMapPoint(hqPos + Position(distance, 0));
    auto* bld = dynamic_cast<nobMilitary*>(
      BuildingFactory::createBuilding(world, BuildingType::Guardhouse, bldPos, 0, Nation::Romans));
    BOOST_TEST_REQUIRE(bld);
    addSoldiers(*bld, 1);
    BOOST_TEST_REQUIRE(!bld->isConnected());
    const auto numSoldiersBefore = hq.getNumRealFigures(Job::Private);
    this->DestroyBuilding(bldPos);
    RTTR_SKIP_GFS(getReturnTime(distance));
    BOOST_TEST(hq.getNumRealFigures(Job::Private) == numSoldiersBefore + 1u);
}

BOOST_AUTO_TEST_SUITE_END()
