/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <queue>

#include "usartmodule.h"

class MAINMODULE_EXPORT UartRx : public UartTR
{
    public:
        UartRx( UsartModule* usart, eMcu* mcu, QString name );
        ~UartRx();

        virtual void enable( uint8_t en ) override;
        virtual void voltChanged() override;
        virtual void runEvent() override;
        virtual uint8_t getData() override;
        virtual void callBack() override;     // Rx interrupt finished

        void ignoreData( bool i ) { m_ignoreData = i; }
        void setFifoSize( uint8_t s ) { m_fifoSize = s; }
        void setHoldFrame( bool h ) { m_holdFrame = h; }

    protected:
        void setRxFlags();
        void readBit();
        void rxEnd();
        void byteReceived( uint16_t frame );

        bool m_startHigh;
        bool m_ignoreData;

        uint16_t m_fifo[2];
        int  m_fifoP;
        int  m_fifoSize;

        bool m_holdFrame;     // If fifo is full, new frame waits in Shift Register until next Start bit
        bool m_frameHeld;     // There is a frame waiting in Shift Register
        bool m_frameLost;     // Frame in Shift Register was lost
        uint16_t m_heldFrame;
};
