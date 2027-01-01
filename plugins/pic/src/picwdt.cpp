/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picwdt.h"
#include "e_mcu.h"
#include "pic18core.h"
#include "simulator.h"
#include "datautils.h"

PicWdt* PicWdt::createWdt( eMcu* mcu, QString name, int type )
{
    switch( type ){
    case 01: return new PicWdt01( mcu, name ); break;
    case 18: return new PicWdt18( mcu, name ); break;
    default: return new PicWdt00( mcu, name ); break;
    }
}

PicWdt::PicWdt( eMcu* mcu, QString name )
      : McuWdt( mcu, name )
{
    m_clkPeriod = 18*1e9; // 18 ms

    m_sleepMode = 0xFF;
}
PicWdt::~PicWdt(){}

void PicWdt::initialize()
{
    m_wdtSoft = false;
    m_ovfInter = false;
    m_ovfReset = false;
    m_prescaler = 0;
    m_ovfPeriod = m_clkPeriod/m_prescList[ m_prescaler ];
    m_ovfReset = true;
}

void PicWdt::runEvent()
{
    if( m_mcu->state() == mcuSleeping )
    {
        m_mcu->cpu()->exitSleep(); // TO bit in the Status register is cleared
        m_mcu->sleep( false );     // Next instruction is executed here
    }
    else
    {
        if( !(m_wdtFuse || m_wdtSoft) ) return;

        if( m_ovfInter ) m_interrupt->raise();
        if( m_ovfReset )
        {
            wdtReset();
            return;            // Next event already sheduled at reset
        }
        if( m_ovfPeriod ) Simulator::self()->addEvent( m_ovfPeriod, this );
    }
}

void PicWdt::wdtReset()
{
    if( m_mcu->state() == mcuStopped ) return; // Reset pin is active
    qDebug() << "PicWdt::wdtReset - Watchdog Reset\n";

    Pic18Core* pic18 = dynamic_cast<Pic18Core*>( m_mcu->cpu() );
    if( pic18 ){ pic18->wdtReset(); return; }

    uint8_t* status = m_mcu->cpu()->getStatus();
    uint8_t* pcon   = m_mcu->regExist("PCON") ? m_mcu->getReg("PCON") : nullptr;

    uint8_t statusVal = *status;
    uint8_t pconVal   = pcon ? *pcon : 0;

    mcuReset( m_mcu );

    *status = (*status & ~0x1F) | (statusVal & 0x0F); // TO = 0, PD and flags don't change
    if( pcon ) *pcon = pconVal;                       // Power-on and Brown-out bits don't change
}

void PicWdt::mcuReset( eMcu* mcu ) // Static
{
    std::vector<uint8_t> eeprom;
    for( uint i=0; i<mcu->romSize(); ++i ) eeprom.emplace_back( mcu->getRomValue( i ) );

    mcu->hardReset( true );
    for( uint i=0; i<eeprom.size(); ++i ) mcu->setRomValue( i, eeprom[i] );
    mcu->hardReset( false );
}

void PicWdt::reset()
{
    Simulator::self()->cancelEvents( this );

    if( !m_ovfPeriod ) return;
    if( m_wdtFuse || m_wdtSoft )
        Simulator::self()->addEvent( m_ovfPeriod, this );
}

void PicWdt::sleep( int mode )
{
    McuModule::sleep( mode );
    reset();
}

//------------------------------------------------------
//-- PIC Wdt Type 00 -----------------------------------

PicWdt00::PicWdt00( eMcu* mcu, QString name )
        : PicWdt( mcu, name )
{
}
PicWdt00::~PicWdt00(){}

void PicWdt00::setup()
{
    m_PS  = getRegBits("PS0, PS1, PS2", m_mcu );
    m_PSA = getRegBits("PSA", m_mcu );
}

void PicWdt00::configureA( uint8_t newOPTION ) // OPTION Written
{
    if( !m_wdtFuse ) return;

    uint8_t prIndex = m_prIndex;

    if( getRegBitsVal( newOPTION, m_PSA ) )
        prIndex = getRegBitsVal( newOPTION, m_PS );  // Prescaler asigned to Watchdog
    else prIndex = 0;                                // Prescaler asigned to TIMER0

    setPrescIndex( prIndex );
    m_ovfPeriod = m_clkPeriod*m_prescaler;
}

//------------------------------------------------------
//-- PIC Wdt Type 01 -----------------------------------

PicWdt01::PicWdt01( eMcu* mcu, QString name )
    : PicWdt( mcu, name )
{
}
PicWdt01::~PicWdt01(){}

void PicWdt01::setup()
{
    m_SWDTEN = getRegBits("SWDTEN", m_mcu );
    m_WDTPS  = getRegBits("WDTPS0,WDTPS1,WDTPS2,WDTPS3", m_mcu );
}

void PicWdt01::configureA( uint8_t newWDTCON ) // WDTCON Written
{
    bool oldSoft = m_wdtSoft;
    m_wdtSoft   = getRegBitsBool( newWDTCON, m_SWDTEN );
    setPrescIndex( getRegBitsVal( newWDTCON, m_WDTPS ) );
    m_ovfPeriod = m_clkPeriod*m_prescaler;
    if( m_wdtSoft != oldSoft && !m_wdtFuse ) reset(); // Enabled or disabled by software
}

//------------------------------------------------------
//-- PIC Wdt Type 18 PIC18F ----------------------------

PicWdt18::PicWdt18( eMcu* mcu, QString name )
        : PicWdt( mcu, name )
{
    m_clkPeriod  = 4*1e9; // 4 ms
    m_postscaler = 15;    // 1:32768 in an erased chip
}
PicWdt18::~PicWdt18(){}

void PicWdt18::setup()
{
    m_SWDTEN = getRegBits("SWDTEN", m_mcu );
}

void PicWdt18::initialize()
{
    m_wdtSoft   = false;
    m_ovfInter  = false;
    m_ovfReset  = true;
    m_ovfPeriod = m_clkPeriod<<m_postscaler;
}

void PicWdt18::configureA( uint8_t newWDTCON ) // WDTCON Written
{
    bool oldSoft = m_wdtSoft;
    m_wdtSoft = getRegBitsBool( newWDTCON, m_SWDTEN );
    if( m_wdtSoft != oldSoft && !m_wdtFuse ) reset(); // Enabled or disabled by software
}
