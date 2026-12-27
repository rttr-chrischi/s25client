// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "IngameWindow.h"
#include <optional>

class nobUsual;
class GameWorldView;
class GameCommandFactory;

class iwBuilding : public IngameWindow
{
protected:
    GameWorldView& gwv;
    GameCommandFactory& gcFactory;
    nobUsual* const building; /// Das zugehörige Gebäudeobjekt
    unsigned short productivity;
    /// Stock of fish in range in percent, only for fisheries
    unsigned short fishStock_ = 0;
    /// Game frame at which the stock of fish was calculated
    std::optional<unsigned> lastFishStockUpdate_;

public:
    iwBuilding(GameWorldView& gwv, GameCommandFactory& gcFactory, nobUsual* building, Extent extent = Extent(226, 194));

private:
    /// Update the displayed stock of fish of fisheries
    void updateFishStock();

    void msgPaintBefore() override;
    void msgPaintAfter() override;

protected:
    void msgButtonClick(unsigned ctrl_id) override;
};
