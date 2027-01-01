/***************************************************************************
 *   Copyright (C) 2024 by Coethium                                        *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuintosc.h"

class AvrTimer;
class AvrTimer801;

class AvrIntOsc : public McuIntOsc
{
    public:
        AvrIntOsc(eMcu* mcu, QString name );
        virtual ~AvrIntOsc();

        virtual void setup() override;
        virtual void reset() override;

        virtual void configureA(uint8_t newCLKPR) override;

        virtual bool freqChanged() override;

    private:
        uint8_t m_prIndex;
        uint8_t m_rstIndex; // m_prIndex after reset

        regBits_t m_CLKPS;

        std::vector<AvrTimer*>    m_timers;
        std::vector<AvrTimer801*> m_timers801;
};
