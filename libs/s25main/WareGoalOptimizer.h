// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <list>

class GamePlayer;
class Ware;

/// Shorten the ways of wares which are already on the road by changing their goals:
/// - Two wares of the same type swap their goals
/// - A warehouse close to the goal delivers the ware and the one on the road goes to a warehouse
///
/// Must be called every game frame. Uses a heuristic which handles only a few wares per call and hence has a fixed
/// limit of path searches independent of the number of wares.
void optimizeWareGoals(GamePlayer& player, const std::list<Ware*>& wares);
