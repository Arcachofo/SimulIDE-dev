/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "picinterrupt.h"

class Pic18Interrupt : public PicInterrupt
{
    public:
        Pic18Interrupt( QString name, uint16_t vector, eMcu* mcu );
        ~Pic18Interrupt();

        virtual void execute() override;
        virtual void exitInt() override;
        virtual void raise( uint8_t v = 1 ) override;
        // Note: Interrupt::enableFlag is non-virtual and watched directly by
        // McuCreator; per-source enable gating is handled by
        // Pic18Core::updateGlobals (also re-run on PIE1/PIE2 writes).

        void setIpBits( regBits_t bits ) { m_ipBits = bits; }
        bool isHighIp();

        regBits_t m_ipBits;

    private:
        bool m_wasHigh;
};
