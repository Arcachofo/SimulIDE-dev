/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuinterrupts.h"
#include "mcutypes.h"

class PicInterrupt : public Interrupt
{
    public:
        PicInterrupt( QString name, uint16_t vector, eMcu* mcu );
        ~PicInterrupt();

        virtual void reset() override;
        virtual void raise( uint8_t v=1 ) override;

        void setPeripheral( bool p ) { m_peripheral = p; } // Interrupts of PIR registers: enabled also by PEIE
        void peieWritten( uint8_t en );
        void enableWritten( uint8_t en );

    private:
        void updatePending();

        bool m_peripheral;
        bool m_peie;
};
