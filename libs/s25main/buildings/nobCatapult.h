// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "nobUsual.h"
#include "gameTypes/MapCoordinates.h"
#include <vector>

class GameWorldBase;
class nobMilitary;
class SerializedGameData;

/// Catapult with an optional list of buildings chosen by the player as its targets
class nobCatapult : public nobUsual
{
    friend class SerializedGameData;
    friend class BuildingFactory;
    nobCatapult(MapPoint pos, unsigned char player, Nation nation);
    nobCatapult(SerializedGameData& sgd, unsigned obj_id);

public:
    void serialize(SerializedGameData& sgd) const override;

    GO_Type getGOT() const final { return GO_Type::NobCatapult; }

    /// Return all buildings this catapult can currently shoot at, no matter if they are selected
    std::vector<const nobMilitary*> getPossibleTargets() const;
    /// Return all buildings a catapult of the player at the given position can shoot at
    static std::vector<const nobMilitary*> getPossibleTargets(const GameWorldBase& world, MapPoint pos,
                                                              unsigned char player);

    /// Positions of the buildings chosen by the player. Empty if targets are chosen randomly
    const std::vector<MapPoint>& getSelectedTargets() const { return selectedTargets_; }
    bool isTargetSelected(MapPoint target) const;
    /// Select or deselect a target. Only buildings which can currently be hit can be selected
    void setTargetSelected(MapPoint target, bool selected);
    /// Remove a target which does not exist anymore. Return true if it was selected
    bool removeTarget(MapPoint target);

private:
    std::vector<MapPoint> selectedTargets_;
};
