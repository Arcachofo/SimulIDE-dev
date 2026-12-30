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

        bool m_asyncEdge; // INT0, INT1 edges are detected without I/O clock

        regBits_t m_SM;
        regBits_t m_SM2;
        regBits_t m_SE;
        regBits_t m_AS2;

        std::vector<Interrupt*> m_extInts;
        std::vector<Interrupt*> m_t2Ints;
        std::vector<uint8_t>    m_extModes;
        std::vector<uint8_t>    m_t2Modes;
};
