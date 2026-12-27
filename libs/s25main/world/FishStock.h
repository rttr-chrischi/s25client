// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "gameTypes/MapCoordinates.h"
#include <optional>

class GameWorld;
class GameWorldBase;
class GlobalGameSettings;

/// Maximum amount of fish at a node, which is also the initial amount
constexpr unsigned MAX_FISH_PER_NODE = 4;

/// Return true if fish can reproduce according to the addon settings
bool isFishReproductionEnabled(const GlobalGameSettings& ggs);
/// Let the fish reproduce. Must be called every game frame.
/// Each call handles only a small part of the map
void reproduceFish(GameWorld& world);
/// Get the stock of fish which can be caught from the coast by a fishery at the given position
/// in percent of the maximum or nothing if there are no fishing grounds
std::optional<unsigned> getFishStockInPercent(const GameWorldBase& world, MapPoint fisheryPos);
