// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "GamePlayer.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "PointOutput.h"
#include "SerializedGameData.h"
#include "addons/const_addons.h"
#include "buildings/nobBaseWarehouse.h"
#include "buildings/nobCatapult.h"
#include "buildings/nobMilitary.h"
#include "controls/ctrlTable.h"
#include "factories/BuildingFactory.h"
#include "figures/nofPassiveSoldier.h"
#include "ingameWindows/iwCatapult.h"
#include "postSystem/PostBox.h"
#include "postSystem/PostManager.h"
#include "postSystem/PostMsg.h"
#include "uiHelper/uiHelpers.hpp"
#include "worldFixtures/MockLocalGameState.h"
#include "worldFixtures/TestEventManager.h"
#include "worldFixtures/WorldWithGCExecution.h"
#include "worldFixtures/initGameRNG.hpp"
#include "world/GameWorldView.h"
#include "world/GameWorldViewer.h"
#include "nodeObjs/noFlag.h"
#include "gameTypes/GameTypesOutput.h"
#include "gameData/JobConsts.h"
#include <boost/test/unit_test.hpp>

namespace {
struct CatapultFixture : WorldWithGCExecution<2, 80, 80>
{
    nobCatapult* catapult;
    std::vector<nobMilitary*> targets;

    CatapultFixture()
    {
        initGameRNG();
        ggs.setSelection(AddonId::CATAPULT_TARGETS, 1);
        for(unsigned i = 0; i < 2; i++)
            world.getPostMgr().addPostBox(i);

        const MapPoint catapultPos = world.makeMapPoint(hqPos + Position(4, 0));
        catapult = dynamic_cast<nobCatapult*>(
          BuildingFactory::createBuilding(world, BuildingType::Catapult, catapultPos, 0, Nation::Romans));
        BOOST_TEST_REQUIRE(catapult);
        for(const Position offset : {Position(10, -4), Position(12, 0), Position(10, 4)})
            targets.push_back(&createTarget(world.makeMapPoint(catapultPos + offset)));
    }

    nobMilitary& createTarget(const MapPoint pos, const unsigned numSoldiers = 1)
    {
        auto* bld = static_cast<nobMilitary*>(
          BuildingFactory::createBuilding(world, BuildingType::Guardhouse, pos, 1, Nation::Romans));
        for(unsigned i = 0; i < numSoldiers; i++)
        {
            auto soldier = std::make_unique<nofPassiveSoldier>(pos, 1, bld, bld, 0);
            world.getPlayer(1).increaseInventoryJob(soldier->getJobType(), 1);
            world.addFigure(pos, std::move(soldier)).walkToGoal();
        }
        BOOST_TEST_REQUIRE(!bld->isNewBuilt());
        world.makeVisibleAroundPoint(pos, 1, 0);
        return *bld;
    }

    /// Connect the catapult to the HQ and provide everything required for shooting
    void operateCatapult()
    {
        GoodsAndPeopleCounts inv;
        inv[GoodType::Stones] = 100;
        inv[GoodType::Boards] = 100; // Avoid emergency program
        inv[Job::Helper] = 10;
        auto& hq = *world.getSpecObj<nobBaseWarehouse>(hqPos);
        hq.addToInventory(inv, true);
        this->BuildRoad(hq.getFlagPos(), false, std::vector<Direction>(4, Direction::East));
        BOOST_TEST_REQUIRE(catapult->isConnected());
    }
    bool isAlive(const MapPoint pos) const { return world.getSpecObj<nobMilitary>(pos) != nullptr; }
    unsigned getNumMsgs(const unsigned player) { return world.getPostMgr().getPostBox(player)->getNumMsgs(); }
};
} // namespace

BOOST_AUTO_TEST_SUITE(CatapultTargets)

BOOST_FIXTURE_TEST_CASE(SelectTargets, CatapultFixture)
{
    BOOST_TEST(catapult->getPossibleTargets().size() == targets.size());
    BOOST_TEST(catapult->getSelectedTargets().empty());

    const MapPoint pos = catapult->getPos();
    const MapPoint target0 = targets[0]->getPos(), target1 = targets[1]->getPos();
    this->SetCatapultTarget(pos, target0, true);
    BOOST_TEST(catapult->isTargetSelected(target0));
    this->SetCatapultTarget(pos, target1, true);
    // Selecting again has no effect
    this->SetCatapultTarget(pos, target1, true);
    BOOST_TEST(catapult->getSelectedTargets().size() == 2u);
    this->SetCatapultTarget(pos, target0, false);
    BOOST_TEST(!catapult->isTargetSelected(target0));
    BOOST_TEST(catapult->isTargetSelected(target1));

    // HQ, own buildings and empty places are not possible
    for(const MapPoint invalidTarget : {world.getPlayer(1).getHQPos(), hqPos, MapPoint(0, 0)})
        this->SetCatapultTarget(pos, invalidTarget, true);
    BOOST_TEST(catapult->getSelectedTargets().size() == 1u);

    // Other players can't change it
    curPlayer = 1;
    this->SetCatapultTarget(pos, target0, true);
    BOOST_TEST(!catapult->isTargetSelected(target0));
    curPlayer = 0;

    // Only possible with addon
    ggs.setSelection(AddonId::CATAPULT_TARGETS, 0);
    this->SetCatapultTarget(pos, target0, true);
    BOOST_TEST(!catapult->isTargetSelected(target0));
}

BOOST_FIXTURE_TEST_CASE(OnlySelectedTargetIsShot, CatapultFixture)
{
    operateCatapult();
    const MapPoint selectedPos = targets[1]->getPos();
    const std::array<MapPoint, 2> otherPositions = {targets[0]->getPos(), targets[2]->getPos()};
    this->SetCatapultTarget(catapult->getPos(), selectedPos, true);
    world.getPostMgr().getPostBox(0)->clear();

    RTTR_EXEC_TILL(60000, !isAlive(selectedPos));
    for(const MapPoint pos : otherPositions)
        BOOST_TEST(isAlive(pos));
    // Player is informed and the catapult continues with random targets
    BOOST_TEST(getNumMsgs(0) == 1u);
    BOOST_TEST(world.getPostMgr().getPostBox(0)->getMsg(0)->getPos() == selectedPos);
    BOOST_TEST(catapult->getSelectedTargets().empty());
    RTTR_EXEC_TILL(60000, !isAlive(otherPositions[0]) && !isAlive(otherPositions[1]));
    BOOST_TEST(getNumMsgs(0) == 1u);
}

BOOST_FIXTURE_TEST_CASE(PlayerIsInformedOnceAboutLostTarget, CatapultFixture)
{
    auto* catapult2 = dynamic_cast<nobCatapult*>(BuildingFactory::createBuilding(
      world, BuildingType::Catapult, world.makeMapPoint(hqPos + Position(4, 2)), 0, Nation::Romans));
    BOOST_TEST_REQUIRE(catapult2);
    const MapPoint target = targets[1]->getPos();
    this->SetCatapultTarget(catapult->getPos(), target, true);
    this->SetCatapultTarget(catapult2->getPos(), target, true);
    BOOST_TEST_REQUIRE(catapult2->isTargetSelected(target));
    world.getPostMgr().getPostBox(0)->clear();
    world.getPostMgr().getPostBox(1)->clear();

    // Not selected -> No message
    world.destroyNO(targets[0]->getPos());
    BOOST_TEST(getNumMsgs(0) == 0u);
    world.destroyNO(target);
    BOOST_TEST(getNumMsgs(0) == 1u);
    BOOST_TEST(getNumMsgs(1) == 0u);
    BOOST_TEST(catapult->getSelectedTargets().empty());
    BOOST_TEST(catapult2->getSelectedTargets().empty());
}

BOOST_FIXTURE_TEST_CASE(SerializeSelectedTargets, CatapultFixture)
{
    const MapPoint pos = catapult->getPos();
    for(const nobMilitary* target : {targets[2], targets[0]})
        this->SetCatapultTarget(pos, target->getPos(), true);
    const auto selectedTargets = catapult->getSelectedTargets();
    BOOST_TEST_REQUIRE(selectedTargets.size() == 2u);

    SerializedGameData sgd;
    sgd.makeSnapshot(*game);
    MockLocalGameState lgs;
    em.clear();
    world.unload();
    sgd.readSnapshot(*game, lgs);
    const auto* loadedCatapult = world.getSpecObj<nobCatapult>(pos);
    BOOST_TEST_REQUIRE(loadedCatapult);
    BOOST_TEST(loadedCatapult->getSelectedTargets() == selectedTargets, boost::test_tools::per_element());
}

struct CatapultWindowFixture : CatapultFixture, uiHelper::Fixture
{
    GameWorldViewer gwv;
    GameWorldView view;
    CatapultWindowFixture() : gwv(0, world), view(gwv, Position(0, 0), Extent(100, 100)) { LOADER.loadDummyMapFiles(); }
};

BOOST_FIXTURE_TEST_CASE(SelectTargetInWindow, CatapultWindowFixture)
{
    constexpr unsigned btToggle = 21;
    iwCatapult wnd(view, *this, catapult);
    Window& wndBase = wnd;
    auto* table = wnd.getCtrls<ctrlTable>().at(0);
    BOOST_TEST_REQUIRE(table->getNumRows() == targets.size());
    // Sorted by distance
    BOOST_TEST(table->getItemText(0, 3) == "12");

    // Nothing highlighted -> No effect
    wndBase.msgButtonClick(btToggle);
    BOOST_TEST(catapult->getSelectedTargets().empty());

    table->setSelection(0u);
    wndBase.msgButtonClick(btToggle);
    BOOST_TEST(catapult->getSelectedTargets().size() == 1u);
    const MapPoint firstPos = catapult->getSelectedTargets()[0];
    wndBase.msgPaintBefore();
    BOOST_TEST(table->getItemText(0, 0) == "X");
    BOOST_TEST(table->getItemText(1, 0).empty());
    // Row is still highlighted
    BOOST_TEST(table->getSelection().value() == 0u);
    BOOST_TEST(wnd.getMarkedTarget().value() == firstPos);
    wndBase.msgTableChooseItem(20, 0);
    BOOST_TEST(catapult->getSelectedTargets().empty());

    // The correct target is used after sorting
    wndBase.msgTableChooseItem(20, 1);
    BOOST_TEST_REQUIRE(catapult->getSelectedTargets().size() == 1u);
    const MapPoint selectedPos = catapult->getSelectedTargets()[0];
    BOOST_TEST_REQUIRE(selectedPos != firstPos);
    wndBase.msgPaintBefore();
    table->sortRows(0, TableSortDir::Descending);
    BOOST_TEST_REQUIRE(table->getItemText(0, 0) == "X");
    table->setSelection(0u);
    wndBase.msgPaintBefore();
    BOOST_TEST(wnd.getMarkedTarget().value() == selectedPos);
    // Order and highlighting are kept if the targets change
    world.destroyNO(firstPos);
    wndBase.msgPaintBefore();
    BOOST_TEST(table->getNumRows() == targets.size() - 1);
    BOOST_TEST(table->getItemText(0, 0) == "X");
    BOOST_TEST(table->getSelection().value() == 0u);
    BOOST_TEST(wnd.getMarkedTarget().value() == selectedPos);
    wndBase.msgButtonClick(btToggle);
    BOOST_TEST(catapult->getSelectedTargets().empty());

    table->setSelection(std::nullopt);
    wndBase.msgPaintBefore();
    BOOST_TEST(!wnd.getMarkedTarget());
}

BOOST_FIXTURE_TEST_CASE(DirectionOfTarget, CatapultFixture)
{
    const auto getDirection = [this](const MapPoint from, const Position offset) {
        return iwCatapult::getDirectionName(world, from, world.makeMapPoint(Position(from) + offset));
    };
    // Also check over the borders of the map. A node is twice as wide as high
    for(const MapPoint from : {MapPoint(40, 40), MapPoint(0, 0), MapPoint(79, 78)})
    {
        BOOST_TEST(getDirection(from, Position(0, -10)) == "N");
        BOOST_TEST(getDirection(from, Position(5, -10)) == "NE");
        BOOST_TEST(getDirection(from, Position(10, 0)) == "E");
        BOOST_TEST(getDirection(from, Position(5, 10)) == "SE");
        BOOST_TEST(getDirection(from, Position(0, 10)) == "S");
        BOOST_TEST(getDirection(from, Position(-5, 10)) == "SW");
        BOOST_TEST(getDirection(from, Position(-10, 0)) == "W");
        BOOST_TEST(getDirection(from, Position(-5, -10)) == "NW");
    }
}

BOOST_AUTO_TEST_SUITE_END()
