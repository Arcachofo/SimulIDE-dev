/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "twimodule.h"
#include "component.h"
#include "rtclock.h"

class LibraryItem;

class DS1307 : public Component, public TwiModule
{
    public:
        DS1307( QString type, QString id );
        ~DS1307();

 static Component* construct( QString type, QString id );
 static LibraryItem* libraryItem();

        bool timeUpdtd() { return m_timeUpdtd; }
        void setTimeUpdtd( bool u ) { m_timeUpdtd = u; }

        virtual void initialize() override;
        virtual void stamp() override;

        virtual void writeByte() override;
        virtual void readByte() override;
        virtual void I2Cstop() override;

        char decToBcd(char val);
        char bcdToDec(char val);

        virtual void paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w ) override;

    public slots:
        void slotOpenMon();

    protected:
        void contextMenu( QGraphicsSceneContextMenuEvent* event, QMenu* menu ) override;

    private:
        void updtTime();
        void updtDate();
        void updtCtrl();

        bool m_timeUpdtd;

        bool m_datePend; // Date written is not valid yet
        int  m_day;
        int  m_month;
        int  m_year;

        uint8_t m_addrPtr;
        uint8_t m_data[64];

        int m_phase = 0;

        IoPin* m_pinSda;
        IoPin* m_outpin;

        RtClock m_clock;
};
