/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "usartmodule.h"

class MAINMODULE_EXPORT UartTx : public UartTR
{
    public:
        UartTx( UsartModule* usart, eMcu* mcu, QString name );
        ~UartTx();

        virtual void enable( uint8_t en ) override;
        virtual void runEvent() override;

        void processData( uint8_t data );
        void startTransmission();

        uint64_t getFrameTime() { return m_framesize*m_period; }

    protected:
        void sendBit();
};
