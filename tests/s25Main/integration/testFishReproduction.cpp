// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "EventManager.h"
#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "RttrForeachPt.h"
#include "addons/AddonFishReproduction.h"
#include "addons/const_addons.h"
#include "buildings/nobUsual.h"
#include "factories/BuildingFactory.h"
#include "notifications/BuildingNote.h"
#include "postSystem/PostBox.h"
#include "postSystem/PostManager.h"
#include "worldFixtures/CreateEmptyWorld.h"
#include "worldFixtures/TestEventManager.h"
#include "worldFixtures/WorldFixture.h"
#include "worldFixtures/initGameRNG.hpp"
#include "world/FishStock.h"
#include "world/GameWorld.h"
#include "gameTypes/Resource.h"
#include <boost/test/unit_test.hpp>

namespace {
struct FishFixture : WorldFixture<CreateEmptyWorld, 1, 32, 32>
{
    FishFixture()
    {
        initGameRNG();
        setSpeed(FishReproduction::Normal);
        setFish(0);
    }

    void setSpeed(const FishReproduction speed)
    {
        ggs.setSelection(AddonId::FISH_REPRODUCTION, static_cast<unsigned>(speed));
    }
    /// Set the amount of fish on the whole map
    void setFish(const unsigned amount)
    {
        RTTR_FOREACH_PT(MapPoint, world.getSize())
            world.setResource(pt, Resource(ResourceType::Fish, amount));
    }
    unsigned countFish() const
    {
        unsigned result = 0;
        RTTR_FOREACH_PT(MapPoint, world.getSize())
        {
            BOOST_TEST_REQUIRE((world.getNode(pt).resources.getType() == ResourceType::Fish));
            result += world.getNode(pt).resources.getAmount();
        }
        return result;
    }
    /// Return the number of new fish after some time with the given initial amount at each node
    unsigned getGrowth(const unsigned initialAmount, const unsigned numGFs = 5000)
    {
        setFish(initialAmount);
        const unsigned before = countFish();
        for(unsigned i = 0; i < numGFs; i++)
        {
            em.executeNextGF();
            reproduceFish(world);
        }
        return countFish() - before;
    }
};
} // namespace

BOOST_AUTO_TEST_SUITE(FishReproductionSuite)

BOOST_FIXTURE_TEST_CASE(NoReproductionWithoutAddon, FishFixture)
{
    setSpeed(FishReproduction::Off);
    BOOST_TEST(getGrowth(2) == 0u);
    setSpeed(FishReproduction::Fast);
    ggs.setSelection(AddonId::INEXHAUSTIBLE_FISH, 1);
    BOOST_TEST(getGrowth(2) == 0u);
}

BOOST_FIXTURE_TEST_CASE(MoreFishReproduceFaster, FishFixture)
{
    const unsigned growthAt0 = getGrowth(0);
    const unsigned growthAt1 = getGrowth(1);
    const unsigned growthAt2 = getGrowth(2);
    const unsigned growthAt3 = getGrowth(3);
    // Even without any fish some will come back
    BOOST_TEST(growthAt0 > 0u);
    BOOST_TEST(growthAt0 * 2 < growthAt1);
    BOOST_TEST(growthAt1 < growthAt2);
    BOOST_TEST(growthAt2 < growthAt3);
}

BOOST_FIXTURE_TEST_CASE(SpeedDependsOnSetting, FishFixture)
{
    setSpeed(FishReproduction::Slow);
    const unsigned growthSlow = getGrowth(1);
    setSpeed(FishReproduction::Normal);
    const unsigned growthNormal = getGrowth(1);
    setSpeed(FishReproduction::Fast);
    const unsigned growthFast = getGrowth(1);
    BOOST_TEST(growthSlow < growthNormal);
    BOOST_TEST(growthNormal < growthFast);
}

BOOST_FIXTURE_TEST_CASE(StockIsLimited, FishFixture)
{
    BOOST_TEST(getGrowth(MAX_FISH_PER_NODE) == 0u);
    // Maps or scripts might use more than the usual amount
    BOOST_TEST(getGrowth(MAX_FISH_PER_NODE + 2) == 0u);
}

BOOST_FIXTURE_TEST_CASE(OnlyFishReproduce, FishFixture)
{
    RTTR_FOREACH_PT(MapPoint, world.getSize())
        world.setResource(pt, (pt.x % 2) ? Resource(ResourceType::Water, 1) : Resource());
    for(unsigned i = 0; i < 5000; i++)
    {
        em.executeNextGF();
        reproduceFish(world);
    }
    RTTR_FOREACH_PT(MapPoint, world.getSize())
        BOOST_TEST_REQUIRE(
          (world.getNode(pt).resources == ((pt.x % 2) ? Resource(ResourceType::Water, 1) : Resource())));
}

BOOST_FIXTURE_TEST_CASE(StockInPercent, FishFixture)
{
    const MapPoint pos(5, 5);
    BOOST_TEST(getFishStockInPercent(world, pos).value() == 0u);
    setFish(MAX_FISH_PER_NODE);
    BOOST_TEST(getFishStockInPercent(world, pos).value() == 100u);
    setFish(MAX_FISH_PER_NODE / 2);
    BOOST_TEST(getFishStockInPercent(world, pos).value() == 50u);
    // Only nodes in range matter
    RTTR_FOREACH_PT(MapPoint, world.getSize())
    {
        if(world.calcDistance(pt, pos) > 8)
            world.setResource(pt, Resource(ResourceType::Fish, 0));
    }
    BOOST_TEST(getFishStockInPercent(world, pos).value() == 50u);
    RTTR_FOREACH_PT(MapPoint, world.getSize())
        world.setResource(pt, Resource());
    BOOST_TEST(!getFishStockInPercent(world, pos).has_value());
}

BOOST_FIXTURE_TEST_CASE(FisheryIsNotReportedAsUseless, FishFixture)
{
    const MapPoint pos = world.makeMapPoint(world.getPlayer(0).getHQPos() + Position(5, 0));
    PostBox& postBox = world.getPostMgr().addPostBox(0);
    unsigned numNotes = 0;
    const auto subscription =
      world.getNotifications().subscribe<BuildingNote>([&numNotes](const BuildingNote& note) noexcept {
          if(note.type == BuildingNote::NoRessources)
              ++numNotes;
      });

    for(const bool canReproduce : {true, false})
    {
        setSpeed(canReproduce ? FishReproduction::Normal : FishReproduction::Off);
        auto* fishery =
          static_cast<nobUsual*>(BuildingFactory::createBuilding(world, BuildingType::Fishery, pos, 0, Nation::Romans));
        postBox.clear();
        fishery->onOutOfResources();
        // Player is always informed, but the notification used by the AI to demolish it is only sent when it is useless
        BOOST_TEST(postBox.getNumMsgs() == 1u);
        BOOST_TEST(numNotes == (canReproduce ? 0u : 1u));
        world.destroyNO(pos);
        world.destroyNO(pos, false);
    }
}

BOOST_AUTO_TEST_SUITE_END()
