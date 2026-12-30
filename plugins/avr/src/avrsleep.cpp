/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "avrsleep.h"
#include "mcuinterrupts.h"
#include "e_mcu.h"
#include "datautils.h"

AvrSleep::AvrSleep( eMcu* mcu, QString name )
        : McuSleep( mcu, name )
{
    AvrSleep::initialize();
}
AvrSleep::~AvrSleep(){}

void AvrSleep::setup()
{
    m_SM  = getRegBits("SM0,SM1", m_mcu );
    m_SM2 = getRegBits("SM2", m_mcu ); // Not always next to SM1 (mega16)
    m_SE  = getRegBits("SE", m_mcu );
    m_AS2 = getRegBits("AS2", m_mcu );

    m_asyncEdge = m_mcu->regInfo()->contains("SMCR"); // Not in older MCUs, with sleep bits in MCUCR

    addWakeUp("INT0", &m_extInts, &m_extModes );
    addWakeUp("INT1", &m_extInts, &m_extModes );

    for( QString name : {"T2CO","T2COA","T2COB","T2_OVF"} ) addWakeUp( name, &m_t2Ints, &m_t2Modes );
}

void AvrSleep::addWakeUp( QString name, std::vector<Interrupt*>* ints, std::vector<uint8_t>* modes )
{
    Interrupt* inte = m_mcu->interrupts()->getInterrupt( name );
    if( !inte ) return;
    ints->push_back( inte );
    modes->push_back( inte->wakeUp() );
}

void AvrSleep::initialize()
{
    m_enabled   = false;
    m_sleepMode = sleepIdle;
}

void AvrSleep::reset()
{
    initialize();
}

void AvrSleep::configureA( uint8_t newVal )
{
    m_enabled   = getRegBitsBool( newVal, m_SE );
    m_sleepMode = getRegBitsVal( newVal, m_SM ) | getRegBitsBool( newVal, m_SM2 )<<2;
}

void AvrSleep::sleep( int mode ) // Wake up modes (attribute "wakeup") which depend on configuration
{
    if( mode < 0 )           // Edges without I/O clock are not detected
    {
        for( Interrupt* inte : m_lostInts ) inte->clearFlag();
        m_lostInts.clear();
        return;
    }
    m_lostInts.clear();

    const uint8_t idle  = 1<<sleepIdle;
    const uint8_t adcNR = 1<<sleepAdcNR;

    for( uint i=0; i<m_extInts.size(); ++i ) // INT0, INT1: edges need I/O clock in older MCUs, low level doesn't
    {
        bool allModes = m_asyncEdge || m_extInts[i]->isContinuous();
        m_extInts[i]->setWakeUp( allModes ? m_extModes[i] : m_extModes[i] & idle );

        if( !allModes && mode != sleepIdle && !m_extInts[i]->raised() ) m_lostInts.push_back( m_extInts[i] );
    }

    bool async = getRegBitsBool( m_AS2 );
    for( uint i=0; i<m_t2Ints.size(); ++i )  // Timer2 without asynchronous clock
    {
        uint8_t modes = m_t2Modes[i];
        if( !async )
        {
            if( m_asyncEdge ) modes &= ~adcNR;         // mega48-328: runs in Power-save and Extended Standby
            else              modes &= idle | adcNR;   // mega16, mega32
        }
        m_t2Ints[i]->setWakeUp( modes );
    }
}
