// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "addons/const_addons.h"
#include "buildings/nobMilitary.h"
#include "factories/BuildingFactory.h"
#include "ingameWindows/iwMilitaryBuilding.h"
#include "mockupDrivers/MockupVideoDriver.h"
#include "uiHelper/uiHelpers.hpp"
#include "worldFixtures/WorldWithGCExecution.h"
#include "world/GameWorldView.h"
#include "world/GameWorldViewer.h"
#include "gameTypes/BuildingType.h"
#include "gameData/MilitaryConsts.h"
#include <boost/test/unit_test.hpp>
#include <array>

namespace {
constexpr unsigned fullMilitaryControl = 2;
// Control IDs used by the window
constexpr unsigned getFewerButtonId(unsigned rank)
{
    return 11 + 4 * rank;
}
constexpr unsigned getMoreButtonId(unsigned rank)
{
    return 14 + 4 * rank;
}
constexpr unsigned onlyMaxRankButtonId = 10 + NUM_SOLDIER_RANKS * 4 + 2;

struct MilitaryWindowFixture : WorldWithGCExecution1P, uiHelper::Fixture
{
    GameWorldViewer gwv;
    GameWorldView view;
    nobMilitary& bld;

    MilitaryWindowFixture()
        : gwv(0, world), view(gwv, Position(0, 0), Extent(100, 100)),
          bld(static_cast<nobMilitary&>(*BuildingFactory::createBuilding(
            world, BuildingType::Watchtower, world.makeMapPoint(hqPos + Position(4, 0)), 0, Nation::Romans)))
    {
        LOADER.loadDummyMapFiles();
        ggs.setSelection(AddonId::MILITARY_CONTROL, fullMilitaryControl);
    }
    ~MilitaryWindowFixture() { setShift(false); }

    static void setShift(bool pressed) { uiHelper::getVideoDriver()->modKeyState_.shift = pressed; }

    std::array<unsigned, NUM_SOLDIER_RANKS> getLimits() const
    {
        std::array<unsigned, NUM_SOLDIER_RANKS> result{};
        for(unsigned rank = 0; rank < NUM_SOLDIER_RANKS; ++rank)
            result[rank] = bld.getTroopLimit(rank);
        return result;
    }
};
} // namespace

BOOST_AUTO_TEST_SUITE(MilitaryBuildingWindow)

BOOST_FIXTURE_TEST_CASE(ShiftClickSetsTroopLimitToMinOrMax, MilitaryWindowFixture)
{
    const unsigned maxTroops = bld.getMaxTroopsCt();
    BOOST_TEST_REQUIRE(maxTroops > 2u);
    iwMilitaryBuilding wnd(view, *this, &bld);
    Window& wndBase = wnd;
    auto expectedLimits = getLimits();

    for(unsigned rank = 0; rank < NUM_SOLDIER_RANKS; ++rank)
    {
        // Without shift changes by one
        setShift(false);
        wndBase.msgButtonClick(getFewerButtonId(rank));
        expectedLimits[rank] = maxTroops - 1;
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());

        setShift(true);
        wndBase.msgButtonClick(getFewerButtonId(rank));
        expectedLimits[rank] = 0;
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());
        // Already at limit -> no change
        wndBase.msgButtonClick(getFewerButtonId(rank));
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());

        setShift(false);
        wndBase.msgButtonClick(getMoreButtonId(rank));
        expectedLimits[rank] = 1;
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());

        setShift(true);
        wndBase.msgButtonClick(getMoreButtonId(rank));
        expectedLimits[rank] = maxTroops;
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());
        wndBase.msgButtonClick(getMoreButtonId(rank));
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());
    }
}

BOOST_FIXTURE_TEST_CASE(OnlyMaxRankButtonDisallowsAllOtherRanks, MilitaryWindowFixture)
{
    const unsigned maxTroops = bld.getMaxTroopsCt();
    for(const unsigned maxRankReduction : {0u, 2u})
    {
        ggs.setSelection(AddonId::MAX_RANK, maxRankReduction);
        // Start from any state including the one where the wanted rank is not allowed
        for(unsigned rank = 0; rank < NUM_SOLDIER_RANKS; ++rank)
            SetTroopLimit(bld.getPos(), rank, rank % 2);

        iwMilitaryBuilding wnd(view, *this, &bld);
        static_cast<Window&>(wnd).msgButtonClick(onlyMaxRankButtonId);

        std::array<unsigned, NUM_SOLDIER_RANKS> expectedLimits{};
        expectedLimits[ggs.getMaxMilitaryRank()] = maxTroops;
        BOOST_TEST(getLimits() == expectedLimits, boost::test_tools::per_element());
    }
}

BOOST_AUTO_TEST_SUITE_END()
