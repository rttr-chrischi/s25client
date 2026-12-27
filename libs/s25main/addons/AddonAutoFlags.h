// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonList.h"
#include "mygettext/mygettext.h"

/// Selection of the AUTOFLAGS addon
enum class AutoFlagsMode : unsigned
{
    Disabled,
    AllPlayers,  /// Enabled for all human players
    PlayerChoice /// Each player can toggle it at any time
};

/**
 *  Automatically places flags on newly build roads
 *
 */
class AddonAutoFlags : public AddonList
{
public:
    AddonAutoFlags()
        : AddonList(AddonId::AUTOFLAGS, AddonGroup::Economy, _("Automatic flag placement"),
                    _("Automatically places flags on newly build roads.\n"
                      "Player choice: Each player can switch it on and off during the game with the F key."),
                    {
                      _("Off"),
                      _("On for all players"),
                      _("Player choice"),
                    })
    {}
};
