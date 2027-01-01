/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuinterrupts.h"

class Pic18Interrupt : public Interrupt
{
    public:
        Pic18Interrupt( QString name, uint16_t vector, eMcu* mcu );
        ~Pic18Interrupt();

        virtual void raise( uint8_t v=1 ) override;
        void flagWritten( uint8_t f ); // Flag written by software

        // Executed by Pic18Core::checkInterrupts()

        void setIpBits( regBits_t bits ) { m_ipBits = bits; }
        bool isHighIp();

        void setPeripheral( bool p ) { m_peripheral = p; }
        bool isPeripheral() { return m_peripheral; }

    private:
        regBits_t m_ipBits;   // Priority bit
        bool m_peripheral;    // Enabled also by PEIE
};
