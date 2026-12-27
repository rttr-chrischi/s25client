// Copyright (C) 2005 - 2021 Settlers Freaks (sf-team at siedler25.org)
//
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "noBaseBuilding.h"
#include <vector>
class FOWObject;
class noFigure;
class SerializedGameData;

class noBuilding : public noBaseBuilding
{
    /// How many people opened the door. positive: open, 0: closed, negative: error
    signed char opendoor;
    /// Figures that left during an orderly demolition and need to be sent home
    std::vector<noFigure*> evacuatedFigures_;

protected:
    noBuilding(BuildingType type, MapPoint pos, unsigned char player, Nation nation);
    noBuilding(SerializedGameData& sgd, unsigned obj_id);

    /// Called to destroy derived classes after building was replaced by fire and removed from players inventory
    virtual void DestroyBuilding() = 0;
    /// Let an already wandering figure walk out of the building that is being destroyed.
    void letFigureWalkOut(noFigure& figure);
    /// Register a figure that is already walking out of the building that is being destroyed.
    /// In an orderly demolition it will be sent home once the destruction is complete, i.e. all flags and territories
    /// are updated
    void evacuateFigure(noFigure& figure);

public:
    void destroy() override;
    void serialize(SerializedGameData& sgd) const override;

    /// Draws the basic building (no fires etc.) with the door
    void drawBaseBuilding(DrawPoint drawPt) const;
    /// Draws the door only (if building is drawn at x, y)
    void drawDoor(DrawPoint drawPt) const;

    void openDoor();
    void closeDoor();
    bool isDoorOpen() const { return opendoor > 0; }

    /// Wird aufgerufen, wenn von der Fahne vor dem Gebäude ein Rohstoff aufgenommen wurde
    virtual bool freePlaceAtFlag() = 0;

    /// Erzeugt von ihnen selbst ein FOW Objekt als visuelle "Erinnerung" für den Fog of War
    std::unique_ptr<FOWObject> createFOWObject() const override;
};
