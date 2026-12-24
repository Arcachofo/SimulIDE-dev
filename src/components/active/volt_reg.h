/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "component.h"
#include "e-element.h"

class LibraryItem;

class VoltReg : public Component, public eElement
{
    public:
        VoltReg( QString type, QString id );
        ~VoltReg();
        
 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

        void initialize() override;
        void stamp() override;
        void updateStep() override;
        void voltChanged() override;

        double outVolt() { return m_vRef; }
        void setOutVolt( double v ) { m_vRef = v; m_changed = true; }

        double dropOut() { return m_dropOut; }
        void setDropOut( double v );

        double maxCurrent() { return m_maxCurrent; }
        void setMaxCurrent( double c );

        double gndCurrent() { return m_gndCurrent; }
        void setGndCurrent( double c );

        void paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w );

    private:
        enum region_t{ reg_off=0, reg_regulate, reg_dropout, reg_limit };
        enum gnd_t{ gnd_off=0, gnd_start, gnd_on };

        region_t getRegion();
        gnd_t getGndRegion();
        void stampRegion();
        void stampGndCurrent();

        double m_vRef;
        double m_dropOut;
        double m_maxCurrent;
        double m_gndCurrent;

        bool m_connected;
        region_t m_region;
        gnd_t    m_gndRegion;
};
