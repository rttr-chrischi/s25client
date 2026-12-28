// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "ingameWindows/iwBuilding.h"
#include "gameTypes/MapCoordinates.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

class GameWorldBase;
class nobCatapult;

/// Window of a catapult which additionally shows the possible targets and allows to select some of them
class iwCatapult : public iwBuilding
{
public:
    iwCatapult(GameWorldView& gwv, GameCommandFactory& gcFactory, nobUsual* building);
    ~iwCatapult() override;

    /// Get the name of the compass direction in which the target is seen from the given point
    static std::string getDirectionName(const GameWorldBase& world, MapPoint from, MapPoint target);
    /// Get the target which is marked on the map
    std::optional<MapPoint> getMarkedTarget() const;

private:
    class TargetMarker;

    struct Target
    {
        MapPoint pos;
        bool isSelected;
        std::string buildingName, playerName;
        unsigned distance;
        std::string direction;
        bool operator==(const Target& rhs) const;
    };

    void msgPaintBefore() override;
    void msgButtonClick(unsigned ctrl_id) override;
    void msgTableChooseItem(unsigned ctrl_id, unsigned selection) override;

    std::vector<Target> collectTargets() const;
    /// Update the table if the targets have changed
    void updateTargets();
    const Target& getTarget(unsigned row) const;
    const Target* getHighlightedTarget() const;
    void toggleTarget(const Target& target);

    const nobCatapult& catapult_;
    std::vector<Target> targets_;
    std::unique_ptr<TargetMarker> marker_;
};
