/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcusleep.h"
#include "mcutypes.h"

enum sleepMode_t{
    sleepIdle=0,
    sleepAdcNR,
    sleepPowDo,
    sleepPowSa,
    sleepRes0,
    sleepRes1,
    sleepStand,
    sleepExtSt,
    sleepNone
};

// Modules stopped in each sleep mode (one bit per mode)
const uint8_t stopNoClkIO  = 0xFF & ~(1<<sleepIdle);                 // Modules using clkIO
const uint8_t stopNoClkADC = 0xFF & ~(1<<sleepIdle | 1<<sleepAdcNR); // Modules using clkADC

class AvrSleep : public McuSleep
{
    public:
        AvrSleep( eMcu* mcu, QString name );
        ~AvrSleep();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void configureA( uint8_t newVal ) override;

        virtual void reset() override;
        virtual void sleep( int mode ) override;

    protected:
        void addWakeUp( QString name, std::vector<Interrupt*>* ints, std::vector<uint8_t>* modes );

        bool m_hasSMCR;   // Older MCUs have sleep bits in MCUCR

        regBits_t m_SM0;
        regBits_t m_SM1;
        regBits_t m_SM2;
        regBits_t m_SE;
        regBits_t m_ASx; // Asynchronous Timer: Timer2 (Timer0 in mega64, mega128)

        std::vector<Interrupt*> m_extInts; // External interrupts with edges detected only with I/O clock
        std::vector<Interrupt*> m_asyInts; // Interrupts of asynchronous Timer
        std::vector<uint8_t>    m_extModes;
        std::vector<uint8_t>    m_asyModes;
        std::vector<Interrupt*> m_lostInts; // Interrupts which can't be detected in current sleep mode
};
