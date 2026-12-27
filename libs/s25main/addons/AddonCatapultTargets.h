// Copyright (C) 2005 - 2026 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "AddonBool.h"
#include "mygettext/mygettext.h"

/**
 *  Addon lets players choose the buildings their catapults shoot at
 */
class AddonCatapultTargets : public AddonBool
{
public:
    AddonCatapultTargets()
        : AddonBool(AddonId::CATAPULT_TARGETS, AddonGroup::Military, _("Choose targets of catapults"),
                    _("Allows to select the buildings a catapult shoots at in the window of the catapult. Without a "
                      "selection the targets are chosen randomly."))
    {}
};
