// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonList.h"
#include "mygettext/mygettext.h"

/// Selection of the FISH_REPRODUCTION addon
enum class FishReproduction : unsigned
{
    Off,
    Slow,
    Normal,
    Fast
};

/**
 *  Addon lets fish reproduce up to the initial stock of a map
 */
class AddonFishReproduction : public AddonList
{
public:
    AddonFishReproduction()
        : AddonList(AddonId::FISH_REPRODUCTION, AddonGroup::Economy, _("Fish reproduction"),
                    _("Fish reproduce over time. The more fish are left at a place the faster they reproduce. "
                      "Overfished waters recover only very slowly."),
                    {
                      _("Off"),
                      _("Slow"),
                      _("Normal"),
                      _("Fast"),
                    })
    {}
};
