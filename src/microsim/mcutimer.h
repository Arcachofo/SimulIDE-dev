/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuprescaled.h"
#include "e-element.h"

class eMcu;
class McuPin;
class McuOcUnit;
class McuIcUnit;

class MAINMODULE_EXPORT McuTimer : public McuPrescaled, public eElement
{
        friend class McuCreator;

    public:
        McuTimer( eMcu* mcu, QString name );
        ~McuTimer();

        enum clkSource_t{
            clkMCU=0,
            clkEXT
        };

        void initialize() override;
        void runEvent() override;
        void voltChanged() override;

        void sleep( int mode ) override;

        virtual void resetTimer();

        virtual void enable( uint8_t en );
        virtual void countWriteL( uint8_t val );
        virtual void countWriteH( uint8_t val );

        virtual void updtCount( uint8_t val=0 );

        virtual void addOcUnit( McuOcUnit* ocUnit ) { m_ocUnit.emplace_back( ocUnit ); }
        virtual McuOcUnit* getOcUnit( QString name ) {return nullptr;}

        virtual McuIcUnit* getIcUnit() { return m_ICunit; }

        virtual void topReg0Changed( uint8_t val ){;}

        void setClockPins( QStringList pinList );
        void enableExtClock( bool en );
        bool extClocked() { return m_extClock; }

        bool running() { return m_running; }

        uint32_t getCount();
        QString  name()      { return m_name; }
        uint64_t psPerTick() { return m_psPerTick; }
        uint16_t ovfMatch()  { return m_ovfMatch; }
        uint16_t maxCount()  { return m_maxCount; }
        bool     reverse()   { return m_reverse; }
        uint64_t timeOffset(){ return m_timeOffset; }

    protected:
        virtual void sheduleEvents();
        virtual void updtCycles();
        void clockStep();
        void calcCounter();
        void setPsPerTick( uint64_t psPerTick );

        uint64_t m_psPerTick;  // Picoseconds per timer Tick

        uint64_t m_circTime;   // Last time m_countVal was updated
        uint64_t m_timeOffset; // Offset between "now" and theoric begin of timer tick

        bool m_running;        // is Timer running?
        bool m_bidirec;        // is Timer bidirectional?
        bool m_reverse;        // is Timer counting backwards?
        bool m_extClock;

        uint8_t* m_countL;     // Actual ram for counter Low byte
        uint8_t* m_countH;     // Actual ram for counter High byte

        uint32_t m_countVal;   // Value of counter
        uint32_t m_countStart; // Value of counter after ovf

        uint16_t m_maxCount;   // Maximum value of the counter
        uint16_t m_ovfMatch;   // counter vale to match an overflow
        uint32_t m_ovfPeriod;  // overflow period
        uint64_t m_ovfTime;    // Absolute simulation time of next overflow

        uint8_t m_mode;        // Can be used by each Timer as they want

        uint8_t* m_topReg0L;   // Register used as Top Low byte
        uint8_t* m_topReg0H;   // Register used as Top High byte

        //clkSource_t m_clkSrc;  // Source of Timer clock
        uint8_t m_clkEdge;     // Clock edge in ext pin clock
        bool    m_clkState;    // Lask Clock state
        McuPin* m_clockPin;    // External Clock pin Input
        McuPin* m_outputClk;   // External Clock pin Output

        McuIcUnit* m_ICunit;              // Input Capture unit;
        std::vector<McuOcUnit*> m_ocUnit; // Output Compare Units
};
