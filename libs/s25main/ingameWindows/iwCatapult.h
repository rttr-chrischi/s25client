// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "ingameWindows/iwBuilding.h"
#include "gameTypes/MapCoordinates.h"
#include <optional>
#include <string>
#include <vector>

class nobCatapult;

/// Window of a catapult which additionally shows the possible targets and allows to select some of them
class iwCatapult : public iwBuilding
{
public:
    iwCatapult(GameWorldView& gwv, GameCommandFactory& gcFactory, nobUsual* building);

private:
    struct Target
    {
        MapPoint pos;
        bool isSelected;
        std::string buildingName, playerName;
        unsigned distance;
        bool operator==(const Target& rhs) const;
    };

    void msgPaintBefore() override;
    void msgButtonClick(unsigned ctrl_id) override;
    void msgTableChooseItem(unsigned ctrl_id, unsigned selection) override;

    std::vector<Target> collectTargets() const;
    /// Update the table if the targets have changed
    void updateTargets();
    void toggleTarget(unsigned row);

    const nobCatapult& catapult_;
    std::vector<Target> targets_;
};
