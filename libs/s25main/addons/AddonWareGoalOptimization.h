// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonBool.h"
#include "mygettext/mygettext.h"

/**
 *  Addon regularly checks if wares on the road can get a better destination
 */
class AddonWareGoalOptimization : public AddonBool
{
public:
    AddonWareGoalOptimization()
        : AddonBool(
          AddonId::WARE_GOAL_OPTIMIZATION, AddonGroup::Economy, _("Optimize destinations of wares"),
          _("Wares of the same type swap their destinations if this shortens their ways. If a warehouse closer "
            "to the destination has the same ware in stock it delivers instead."))
    {}
};
