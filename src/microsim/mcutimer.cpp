/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "mcutimer.h"
#include "e_mcu.h"
#include "mcupin.h"
#include "mcuocunit.h"
#include "mcuicunit.h"
#include "mcuinterrupts.h"
#include "simulator.h"

McuTimer::McuTimer( eMcu* mcu, QString name )
        : McuPrescaled( mcu, name )
        , eElement( mcu->getId()+"-"+name )
{
    m_clockPin = nullptr;
    m_outputClk = nullptr;
    m_countL = nullptr;
    m_countH = nullptr;
    m_ICunit = nullptr;
    m_maxCount = 0xFFFF;
    McuTimer::initialize();
}

McuTimer::~McuTimer()
{
    for( McuOcUnit* ocUnit : m_ocUnit ) delete ocUnit;
    if( m_ICunit ) delete m_ICunit;
}

void McuTimer::initialize()
{
    m_running = false;
    m_bidirec = false;
    m_reverse = false;
    m_extClock = false;

    m_countVal   = 0;
    m_countStart = 0;
    m_ovfMatch   = 0;
    m_ovfPeriod  = 0;
    m_ovfTime    = 0;
    m_timeOffset = 0;
    m_circTime   = 0;
    m_mode       = 0;

    m_prescaler = 1;
    m_prIndex = 0;

    //m_clkSrc  = clkMCU;
    m_clkEdge = 1;

    m_psPerTick = m_prescaler*m_mcu->psInst();
}

void McuTimer::voltChanged()  // External Clock Pin changed voltage
{
    bool state = m_clockPin->getInpState();
    if( m_clkState == state ) return;
    if( m_sleeping ) return;

    if( m_running )                   // Don't count if Timer is stopped
    {
        if( m_clkEdge == 1 )          // Rising
        {
            if( state && !m_clkState ) clockStep();
        }
        else if( !state && m_clkState ) clockStep();
    }
    m_clkState = state;
}

void McuTimer::sleep( int mode )
{
    bool sleeping = m_sleeping;
    if( !sleeping && mode >= 0 ) updtCount();     /// Update counter
    McuModule::sleep( mode );

    if( m_extClock ) return;
    if( sleeping == m_sleeping ) return; // Timer keeps running (or stopped) in this sleep mode

    if( m_sleeping ) // Sleep
    {
        pauseEvents();
        for( McuOcUnit* ocUnit : m_ocUnit ) ocUnit->pauseEvents();
    }
    else             // Wakeup
    {
        resumeEvents();                           // Continue from same point
        for( McuOcUnit* ocUnit : m_ocUnit ) ocUnit->resumeEvents();
        if( eventTime ) m_ovfTime = eventTime;
    }
}

void McuTimer::clockStep()  // Timer driven by external clock
{
    m_countVal++;
    if( m_countVal > m_maxCount && m_ovfMatch < m_maxCount ) runEvent(); // Counter was above ovfMatch: restart after maxCount
    for( McuOcUnit* ocUnit : m_ocUnit ) ocUnit->clockStep( m_countVal ); ///
    if( m_countVal == m_ovfMatch+(uint)1 )
    {
        m_countVal = m_ovfMatch; // Overflow, not a restart after maxCount
        runEvent();
    }
}

void McuTimer::runEvent()           // Overflow
{
    if( !m_running ) return;

    if( m_countVal > m_ovfMatch )   // Counter was above ovfMatch: maxCount reached, restart without Overflow
    {
        m_countVal = 0;
        m_timeOffset = 0;
        sheduleEvents();
        return;
    }
    for( McuOcUnit* ocUnit : m_ocUnit ) ocUnit->tov();

    m_countVal = m_countStart;      // Reset counter value
    m_timeOffset = 0;

    if( m_bidirec ) m_reverse = !m_reverse;
    if( !m_reverse && m_interrupt ) m_interrupt->raise();

    sheduleEvents();
}

void McuTimer::resetTimer()
{
    m_countVal = m_countStart;      // Reset counter value
    m_timeOffset = 0;
    sheduleEvents();
}

void McuTimer::sheduleEvents()
{
    if( !m_running || m_extClock ) // No events if Timer is stopped or driven by external clock
    {
        m_ovfTime = 0;
        Simulator::self()->cancelEvents( this );
        for( McuOcUnit* ocUnit : m_ocUnit ) Simulator::self()->cancelEvents( ocUnit );
    }else{
        uint64_t ovfPeriod = m_ovfPeriod;
        if( m_countVal > m_ovfMatch ) ovfPeriod = m_maxCount+1; // OVF before counter: count to maxCount and restart

        uint64_t time2ovf = (ovfPeriod-m_countVal)*m_psPerTick+0.5; // time in ps from now to OVF
        if( m_timeOffset ) time2ovf -= m_psPerTick-m_timeOffset;

        uint64_t ovfTime = Simulator::self()->circTime() + time2ovf;// Absolute simulation time (ps) when OVF will occur

        if( m_ovfTime != ovfTime )
        {
            m_ovfTime = ovfTime;
            Simulator::self()->cancelEvents( this );
            Simulator::self()->addEvent( time2ovf, this );
        }
    }
    for( McuOcUnit* ocUnit : m_ocUnit ) ocUnit->sheduleEvents( m_ovfMatch, m_countVal );
}

void McuTimer::enable( uint8_t en )
{
    bool e = en > 0;
    if( m_running == e ) return;

    updtCount();        // If disabling, write counter values to Ram
    m_running = e;
    updtCycles();       // This will shedule or cancel events
}

void McuTimer::countWriteL( uint8_t val ) // Someone wrote to counter low byte
{
    updtCount();
    *m_countL = val;
    m_countVal &= 0xFFFFFF00;
    m_countVal |= val;
    updtCycles();       // update & Reshedule
}

void McuTimer::countWriteH( uint8_t val ) // Someone wrote to counter high byte
{
    updtCount();
    *m_countH = val;
    m_countVal &= 0x000000FF;
    m_countVal |= uint32_t(val)<<8;
    updtCycles();                   // update & Reshedule
}

void McuTimer::updtCount( uint8_t ) // Someone is reading Counter Registers: Write values to Ram
{
    if( !m_running ) return; // If no running, values were already written at timer stop.

    calcCounter();

    uint32_t countVal = m_reverse ? (m_ovfMatch-m_countVal) : m_countVal;

    if( m_countL ) *m_countL = countVal & 0xFF;
    if( m_countH ) *m_countH = (countVal>>8) & 0xFF;
}

void McuTimer::calcCounter()
{
    if( m_extClock || m_sleeping ) return;

    uint64_t circTime = Simulator::self()->circTime();
    if( m_circTime == circTime ) return;
    m_circTime = circTime;

    uint64_t time2ovf   = m_ovfTime-circTime; // Next overflow time - current time
    uint64_t offset     = time2ovf%m_psPerTick;
    uint64_t ticks2ovf  = time2ovf/m_psPerTick; // Number of Timer ticks to OVF
    if( offset ) ticks2ovf++;                   // Current tick not finished

    bool above = m_countVal > m_ovfMatch;       // Counter above ovfMatch: next event is restart after maxCount

    uint32_t period = above ? m_maxCount+1 : m_ovfPeriod;
    uint32_t last   = above ? m_maxCount   : m_ovfMatch;

    if( ticks2ovf <= period )
    {
        m_countVal   = period-ticks2ovf;
        m_timeOffset = offset;
        if( m_countVal > last ) m_countVal = last; // OVF is happening right now, but event not executed yet
    }
}

void McuTimer::setPsPerTick( uint64_t psPerTick ) // Prescaler changed
{
    if( m_psPerTick == psPerTick ) return;

    updtCount();              // Update counter with old tick period
    m_psPerTick  = psPerTick;
    m_timeOffset = 0;         // Discard fraction of old tick
    sheduleEvents();
}

void McuTimer::updtCycles() // Recalculate ovf, comps, etc
{
    /// m_countVal = *m_countL;
    /// if( m_countH ) m_countVal |= *m_countH << 8;
    sheduleEvents();
}

uint32_t McuTimer::getCount()
{
    updtCount();
    return m_countVal;
}

void McuTimer::enableExtClock( bool en )
{
    if( m_extClock == en ) return;
    updtCount();
    m_extClock = en;
    m_timeOffset = 0;
    updtCycles();      // update & Reshedule

    if( m_clockPin ){
        m_clockPin->changeCallBack( this, en );
        m_clkState = m_clockPin->getInpState();
    }
}

void McuTimer::setClockPins( QStringList pinList )
{
    if( pinList.size() < 1 ) return;
    QString inputClk = pinList.at(0);
    m_clockPin = m_mcu->getMcuPin( inputClk );

    if( pinList.size() < 2 ) return;
    QString outputClk = pinList.at(1);
    m_outputClk = m_mcu->getMcuPin( outputClk );
}

