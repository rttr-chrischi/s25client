// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonBool.h"
#include "mygettext/mygettext.h"

/**
 *  Addon lets inhabitants return to a warehouse without wandering around first if their owner demolished the building
 */
class AddonOrderlyDemolition : public AddonBool
{
public:
    AddonOrderlyDemolition()
        : AddonBool(
          AddonId::ORDERLY_DEMOLITION, AddonGroup::GamePlay | AddonGroup::Economy, _("Orderly demolition"),
          _("When a player demolishes one of their buildings its inhabitants go straight to the next warehouse "
            "instead of wandering around first."))
    {}
};
