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
    m_SM0 = getRegBits("SM0", m_mcu ); // Not always in consecutive bits (mega16, tiny2313)
    m_SM1 = getRegBits("SM1", m_mcu );
    m_SM2 = getRegBits("SM2", m_mcu );
    m_SE  = getRegBits("SE", m_mcu );

    m_hasSMCR = m_mcu->regInfo()->contains("SMCR");

    // INT0-INT3 edges are asynchronous in MCUs with EICRA, except mega328PB (the only one with 2 SPI)
    bool asyncEdge = m_mcu->regInfo()->contains("EICRA") && !m_mcu->regInfo()->contains("SPCR1");
    if( !asyncEdge ) for( QString name : {"INT0","INT1"} ) addWakeUp( name, &m_extInts, &m_extModes );

    for( QString name : {"INT4","INT5","INT6","INT7"} ) addWakeUp( name, &m_extInts, &m_extModes );

    QString n = m_mcu->bitMasks()->contains("AS0") ? "0" : "2"; // Asynchronous Timer
    m_ASx = getRegBits("AS"+n, m_mcu );
    for( QString name : {"CO","COA","COB","_OVF"} ) addWakeUp( "T"+n+name, &m_asyInts, &m_asyModes );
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
    m_sleepMode = getRegBitsBool( newVal, m_SM0 ) | getRegBitsBool( newVal, m_SM1 )<<1 | getRegBitsBool( newVal, m_SM2 )<<2;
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

    for( uint i=0; i<m_extInts.size(); ++i ) // Edges need I/O clock, low level doesn't
    {
        bool level = m_extInts[i]->isContinuous();
        m_extInts[i]->setWakeUp( level ? m_extModes[i] : m_extModes[i] & idle );

        if( !level && mode != sleepIdle && !m_extInts[i]->raised() ) m_lostInts.push_back( m_extInts[i] );
    }

    bool async = getRegBitsBool( m_ASx );
    for( uint i=0; i<m_asyInts.size(); ++i ) // Timer without asynchronous clock
    {
        uint8_t modes = m_asyModes[i];
        if( !async )
        {
            if( m_hasSMCR ) modes &= ~adcNR;         // Runs in Power-save and Extended Standby
            else            modes &= idle | adcNR;   // mega8, mega16, mega32, mega64, mega128
        }
        m_asyInts[i]->setWakeUp( modes );
    }
}
