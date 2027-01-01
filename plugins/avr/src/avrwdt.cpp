/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "avrwdt.h"
#include "e_mcu.h"
#include "cpu8bits.h"
#include "mcuinterrupts.h"
#include "simulator.h"
#include "datautils.h"

AvrWdt* AvrWdt::createWdt( eMcu* mcu, QString name, int type )
{
    switch ( type ){
    case 01: return new AvrWdt01( mcu, name ); break;
    case 02: return new AvrWdt02( mcu, name ); break;
    default: return new AvrWdt00( mcu, name ); break;
    }
}

AvrWdt::AvrWdt( eMcu* mcu, QString name )
      : McuWdt( mcu, name )
{
}
AvrWdt::~AvrWdt(){}

void AvrWdt::setup()
{
    m_WDCE = getRegBits("WDCE", m_mcu );
    m_WDE  = getRegBits("WDE", m_mcu );
    m_WDP02 = getRegBits("WDP0,WDP1,WDP2", m_mcu );

    m_WDRF = getRegBits("WDRF", m_mcu );

    m_resetFlags = 0; // Reset flags are in the same register, sometimes with other bits
    for( QString flag : {"PORF","EXTRF","BORF","WDRF","JTRF"} )
        if( m_mcu->bitMasks()->contains( flag ) ) m_resetFlags |= getRegBits( flag, m_mcu ).mask;

    m_sramStart = 0;
    for( QString reg : m_mcu->regInfo()->keys() )
    {
        uint32_t addr = m_mcu->regInfo()->value( reg ).address;
        if( addr >= m_sramStart ) m_sramStart = addr+1;
    }
}

void AvrWdt::initialize()
{
    m_ovfInter = false;
    m_ovfReset = false;
    m_disabled = true;
    m_allowChanges = false;
    m_prescaler = 1;
    setPrescIndex( 0 );
    m_ovfPeriod = m_clkPeriod/m_prescaler;
}

void AvrWdt::runEvent()
{
    if( !m_wdtFuse && m_disabled ) return;

    if( m_allowChanges )
    {
        clearRegBits( m_WDCE );
        m_allowChanges = false;
    }
    else // McuWdt::runEvent();
    {
        bool pending = m_ovfReset && m_interrupt && m_interrupt->raised(); // Interrupt not executed since last overflow

        if( m_ovfInter && !pending ) m_interrupt->raise();
        else if( m_ovfReset || m_wdtFuse ) // No interrupt, just Reset
        {
            mcuReset();
            if( m_mcu->state() != mcuStopped ) return; // Events already sheduled at reset
        }
        Simulator::self()->addEvent( m_ovfPeriod, this );
    }
}

void AvrWdt00::intExecuted() // In interrupt and reset mode WDIE is cleared by hardware: reset at next overflow
{
    if( !m_ovfReset || m_wdtFuse ) return;
    m_ovfInter = false;
    clearRegBits( m_WDIE );
    m_interrupt->enableFlag( 0 );
}

void AvrWdt::mcuReset() // Same as Reset pin, but RAM and EEPROM keep their values
{
    if( m_mcu->state() == mcuStopped ) return; // Reset pin is active
    qDebug() << "AvrWdt::mcuReset - Watchdog Reset\n";

    uint8_t flags = (*m_WDRF.reg & m_resetFlags) | m_WDRF.mask;

    uint8_t* ram = m_mcu->getRam();
    std::vector<uint8_t> sram( ram+m_sramStart, ram+m_mcu->ramSize() );
    std::vector<uint8_t> eeprom;
    for( uint i=0; i<m_mcu->romSize(); ++i ) eeprom.emplace_back( m_mcu->getRomValue( i ) );

    m_mcu->hardReset( true );

    std::copy( sram.begin(), sram.end(), ram+m_sramStart );
    for( uint i=0; i<eeprom.size(); ++i ) m_mcu->setRomValue( i, eeprom[i] );
    *m_WDRF.reg = (*m_WDRF.reg & ~m_resetFlags) | flags;

    m_mcu->hardReset( false );
}

void AvrWdt::configureA( uint8_t newWDTCSR ) // WDTCSR Written
{
    bool WDE  = getRegBitsBool( newWDTCSR, m_WDE );
    bool WDCE = getRegBitsBool( newWDTCSR, m_WDCE );

    if( WDCE && WDE )     // Allow WDP & WDE changes for next 4 cycles
    {
        m_allowChanges = true;
        Simulator::self()->cancelEvents( this );
        Simulator::self()->addEvent( 4*m_mcu->psInst(), this );
    }
    else if( m_allowChanges && !WDCE ) // WDP & WDE changes allowed
    {
        updtPrescaler( newWDTCSR );
        m_ovfPeriod  = m_clkPeriod/m_prescaler;
        m_ovfReset   = WDE;
        wdtEnable();
        runEvent();
        return;
    }
    if( m_ovfInter && !m_allowChanges ) wdtEnable();
}

void AvrWdt::wdtEnable()
{
    m_disabled = !(m_ovfInter || m_ovfReset);
    Simulator::self()->cancelEvents( this );
    if( m_wdtFuse || !m_disabled )
    {
        Simulator::self()->addEvent( m_ovfPeriod, this );
    }
}

void AvrWdt::reset()
{
    if( m_mcu->state() == mcuStopped ) // MCU reset
    {
        AvrWdt::initialize();
        clearRegBits( m_WDCE ); // Can't be cleared by writing 0 to the register
        clearRegBits( m_WDE );
        clearRegBits( m_WDP02 );
    }
    Simulator::self()->cancelEvents( this );
    if( m_wdtFuse || !m_disabled ) Simulator::self()->addEvent( m_ovfPeriod, this );
}

//------------------------------------------------------
//-- AVR WDT Interrupt ---------------------------------

AvrWdtInterrupt::AvrWdtInterrupt( QString name, uint16_t vector, eMcu* mcu )
               : AutoClearInterrupt( name, vector, mcu )
{
    m_wdt = nullptr;
}
AvrWdtInterrupt::~AvrWdtInterrupt(){}

void AvrWdtInterrupt::execute()
{
    AutoClearInterrupt::execute();
    if( m_wdt ) m_wdt->intExecuted();
}

//------------------------------------------------------
//-- AVR WDT Type 00 -----------------------------------

AvrWdt00::AvrWdt00( eMcu* mcu, QString name )
        : AvrWdt( mcu, name )
{
}
AvrWdt00::~AvrWdt00(){}

void AvrWdt00::setup()
{
    AvrWdt::setup();

    m_clkPeriod = 8.192*1e12; // 1048576 cycles * 7812500 ps (128 KHz)

    m_WDIF = getRegBits("WDIF", m_mcu );
    m_WDIE = getRegBits("WDIE", m_mcu );
    m_WDP3 = getRegBits("WDP3", m_mcu );

    AvrWdtInterrupt* wdtInt = dynamic_cast<AvrWdtInterrupt*>( m_interrupt );
    if( wdtInt ) wdtInt->setWdt( this );
}

void AvrWdt00::reset()
{
    AvrWdt::reset();
    if( m_mcu->state() == mcuStopped ) clearRegBits( m_WDP3 );
}

void AvrWdt00::mcuReset()
{
    AvrWdt::mcuReset();
    if( m_mcu->state() == mcuStopped ) return;

    setRegBits( m_WDE ); // WDE is always set while WDRF is set: Watchdog keeps running with the shortest time
    m_ovfReset = true;
    wdtEnable();
}

void AvrWdt00::configureA( uint8_t newWDTCSR ) // WDTCSR Written
{
    bool clearWdif = getRegBitsVal( newWDTCSR, m_WDIF );
    if( clearWdif )  /// Writting 1 to WDIF clears the flag
    {
        newWDTCSR &= ~m_WDIF.mask; // Clear WDIF flag
        if( m_interrupt ) m_interrupt->flagCleared(); // It can be raised again
    }
    else newWDTCSR = overrideBits( newWDTCSR, m_WDIF ); // Keep WDIF flag

    m_ovfInter = getRegBitsVal( newWDTCSR, m_WDIE ) && !m_wdtFuse; // Enabled by fuse: only reset

    bool allowed = m_allowChanges;
    AvrWdt::configureA( newWDTCSR );

    if( !allowed && !m_allowChanges ) // WDP & WDE changes not allowed, keep old values
    {
        newWDTCSR = overrideBits( newWDTCSR, m_WDE );   // Keep old WDE
        newWDTCSR = overrideBits( newWDTCSR, m_WDP02 ); // Keep old WDP
        newWDTCSR = overrideBits( newWDTCSR, m_WDP3 );  // Keep old WDP
    }
    if( m_wdtFuse ) newWDTCSR |= m_WDE.mask;            // WDE always 1
    m_mcu->m_regOverride = newWDTCSR;
}

void AvrWdt00::updtPrescaler( uint8_t newWDTCSR )
{
    uint8_t prIndex = getRegBitsVal( newWDTCSR, m_WDP02 );
    prIndex |= getRegBitsVal( newWDTCSR, m_WDP3 ) << 3;

    setPrescIndex( prIndex );
}

//------------------------------------------------------
//-- AVR WDT Type 01 -----------------------------------

AvrWdt01::AvrWdt01( eMcu* mcu, QString name )
        : AvrWdt( mcu, name )
{
    m_clkPeriod = 2.097152*1e12; // 2097152 cycles * 1000000 ps (1 MHz)
}
AvrWdt01::~AvrWdt01(){}

void AvrWdt01::configureA( uint8_t newWDTCSR ) // WDTCSR Written
{
    bool allowed = m_allowChanges;
    AvrWdt::configureA( newWDTCSR );

    if( !allowed && !m_allowChanges ) // WDP & WDE changes not allowed, keep old values
    {
        newWDTCSR = overrideBits( newWDTCSR, m_WDE );   // Keep old WDE
        newWDTCSR = overrideBits( newWDTCSR, m_WDP02 ); // Keep old WDP
        m_mcu->m_regOverride = newWDTCSR;
    }
    if( m_wdtFuse ) m_mcu->m_regOverride = newWDTCSR | m_WDE.mask; // WDE always 1
}

void AvrWdt01::updtPrescaler( uint8_t newWDTCSR )
{
    setPrescIndex( getRegBitsVal( newWDTCSR, m_WDP02 ) );
}

//------------------------------------------------------
//-- AVR WDT Type 02 -----------------------------------

AvrWdt02::AvrWdt02( eMcu* mcu, QString name )
        : AvrWdt( mcu, name )
{
    m_clkPeriod = 2.097152*1e12; // 2097152 cycles * 1000000 ps (1 MHz)
}
AvrWdt02::~AvrWdt02(){}

void AvrWdt02::setup()
{
    AvrWdt::setup();

    m_WDTOE = getRegBits("WDTOE", m_mcu );
}

void AvrWdt02::initialize()
{
    AvrWdt::initialize();
    m_wdtoe = false;
    m_startTime = 0;
    m_ovfTime   = 0;
    m_wdtoeTime = 0;
}

void AvrWdt02::configureA( uint8_t newWDTCR ) // WDTCR Written
{
    uint64_t now = Simulator::self()->circTime();
    bool wde = getRegBitsBool( newWDTCR, m_WDE );

    if( m_ovfReset && !wde && !m_allowChanges ) // Can't be disabled without WDTOE
    {
        wde = true;
        m_mcu->m_regOverride = newWDTCR | m_WDE.mask;
    }
    if( !m_ovfReset && wde && !m_wdtFuse ) m_startTime = now; // Enabled now

    m_ovfReset = wde;
    m_disabled = !wde;

    m_wdtoe = getRegBitsBool( newWDTCR, m_WDTOE );
    m_allowChanges = m_wdtoe && getRegBitsBool( newWDTCR, m_WDE ); // WDE can be cleared for next 4 cycles
    if( m_wdtoe ) m_wdtoeTime = now + 4*m_mcu->psInst();

    setPrescIndex( getRegBitsVal( newWDTCR, m_WDP02 ) );
    m_ovfPeriod = m_clkPeriod/m_prescaler;

    sheduleEvent();
}

void AvrWdt02::sheduleEvent()
{
    Simulator::self()->cancelEvents( this );

    uint64_t now  = Simulator::self()->circTime();
    uint64_t next = 0;
    m_ovfTime = 0;

    if( m_wdtFuse || !m_disabled )
    {
        uint64_t periods = (now-m_startTime)/m_ovfPeriod + 1; // Changing prescaler doesn't restart the counter
        m_ovfTime = m_startTime + periods*m_ovfPeriod;
        next = m_ovfTime;
    }
    if( m_wdtoe && (!next || m_wdtoeTime < next) ) next = m_wdtoeTime;
    if( next ) Simulator::self()->addEvent( next-now, this );
}

void AvrWdt02::runEvent()
{
    uint64_t now = Simulator::self()->circTime();

    if( m_wdtoe && now >= m_wdtoeTime )
    {
        clearRegBits( m_WDTOE );
        m_wdtoe = false;
        m_allowChanges = false;
    }
    if( m_ovfTime && now >= m_ovfTime )
    {
        mcuReset();              // Restarts the Watchdog with WDTCR = 0
        if( m_mcu->state() != mcuStopped ) return;
    }
    sheduleEvent();
}

void AvrWdt02::reset() // WDR instruction or MCU reset
{
    if( m_mcu->state() == mcuStopped ) initialize();
    m_startTime = Simulator::self()->circTime();
    sheduleEvent();
}
