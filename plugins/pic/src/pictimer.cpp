/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "pictimer.h"
#include "e_mcu.h"
#include "simulator.h"
#include "datautils.h"

McuTimer* PicTimer::createTimer( eMcu* mcu, QString name, int type  ) // Static
{
    if     ( type == 800 ) return new PicTimer0( mcu, name );
    else if( type == 820 ) return new PicTimer2( mcu, name );
    //else if( type == 821 ) return new AvrTimer821( mcu, name );
    else if( type == 160 ) return new PicTimer160( mcu, name );
    else if( type == 161 ) return new PicTimer161( mcu, name );
    else if( type == 830 ) return new PicTimer3( mcu, name );   // PIC18 TMR3
    return nullptr;
}

PicTimer::PicTimer(  eMcu* mcu, QString name )
        : McuTimer( mcu, name )
{
    m_sleepMode = 0xFF;
}
PicTimer::~PicTimer(){}

void PicTimer::initialize()
{
    McuTimer::initialize();

    m_ovfMatch  = m_maxCount;
    m_ovfPeriod = m_ovfMatch + 1;
}

/*void PicTimer::addOcUnit( McuOcUnit* ocUnit )
{
}

McuOcUnit* PicTimer::getOcUnit( QString name )
{
    return nullptr;
}*/

void PicTimer::configureA( uint8_t val )
{
}

void PicTimer::configureB( uint8_t val )
{
}

/*void PicTimer::configureClock()
{
    m_prescaler = m_prescList.at( m_mode );
    m_clkSrc = clkMCU;
}

void PicTimer::configureExtClock()
{
    m_prescaler = 1;
    m_clkSrc = clkEXT;
    /// if     ( m_mode == 6 ) m_clkEdge = Clock_Falling;
    /// else if( m_mode == 7 ) m_clkEdge = Clock_Rising;
}*/

//--------------------------------------------------
// TIMER 8 Bit--------------------------------------

PicTimer8bit::PicTimer8bit( eMcu* mcu, QString name )
            : PicTimer( mcu, name )
{
    m_maxCount = 0xFF;
}
PicTimer8bit::~PicTimer8bit(){}


//--------------------------------------------------
// TIMER 0 -----------------------------------------

PicTimer0::PicTimer0( eMcu* mcu, QString name)
         : PicTimer8bit( mcu, name )
{
}
PicTimer0::~PicTimer0(){}

void PicTimer0::setup()
{
    m_T0CS = getRegBits("T0CS", m_mcu );
    m_T0SE = getRegBits("T0SE", m_mcu );
    m_PSA  = getRegBits("PSA", m_mcu );
    m_PS   = getRegBits("PS0,PS1,PS2", m_mcu );
    m_TMR0ON = getRegBits("TMR0ON", m_mcu );  // PIC18 T0CON only (mask 0 on PIC14)
    m_T08BIT = getRegBits("T08BIT", m_mcu );  // PIC18 T0CON only
}

void PicTimer0::initialize()
{
    PicTimer::initialize();

    if( m_TMR0ON.mask ) m_running = getRegBitsBool( m_TMR0ON );
    else                m_running = true;
    sheduleEvents();
}

void PicTimer0::configureA( uint8_t NewOPTION )
{
    if( m_T08BIT.mask ) // PIC18: switch 8/16-bit count range
    {
        uint16_t newMax = getRegBitsBool( NewOPTION, m_T08BIT ) ? 0x00FF : 0xFFFF;
        if( newMax != m_maxCount ){
            updtCount();
            m_maxCount  = newMax;
            m_ovfMatch  = newMax;
            m_ovfPeriod = newMax + 1;
        }
    }

    uint8_t ps = getRegBitsVal( NewOPTION, m_PS );

    if( getRegBitsBool( NewOPTION, m_PSA ) )
         m_prescaler = 1;                    // Prescaler asigned to Watchdog
    else setPrescIndex( ps );                // Prescaler asigned to TIMER0

    m_psPerTick = m_prescaler*m_mcu->psInst();

    m_clkEdge = !getRegBitsBool( NewOPTION, m_T0SE ); // 1: rising edge (T0SE = 0)

    uint8_t mode = getRegBitsVal( NewOPTION, m_T0CS );
    if( mode != m_mode )
    {
        m_mode = mode;
        //enable( mode==0 );
        enableExtClock( mode );
    }
    else sheduleEvents();

    if( m_TMR0ON.mask ) // PIC18: TMR0ON bit in T0CON
    {
        bool en = getRegBitsBool( NewOPTION, m_TMR0ON );
        if( en != m_running ) enable( en );
    }
}

//--------------------------------------------------
// TIMER 2 -----------------------------------------

PicTimer2::PicTimer2( eMcu* mcu, QString name)
         : PicTimer8bit( mcu, name )
{
}
PicTimer2::~PicTimer2(){}

void PicTimer2::setup()
{
    m_TMR2ON = getRegBits("TMR2ON", m_mcu );
    m_T2CKPS = getRegBits("T2CKPS0,T2CKPS1", m_mcu );
    m_TOUTPS = getRegBits("TOUTPS0,TOUTPS1,TOUTPS2,TOUTPS3", m_mcu );
}

void PicTimer2::initialize()
{
    PicTimer8bit::initialize();
    m_postscaler = 1;
    m_matches = 0;
}

void PicTimer2::runEvent() // TMR2 = PR2: postscaler only divides the interrupt
{
    bool match = m_running && m_countVal <= m_ovfMatch;
    if( match && ++m_matches < m_postscaler )
    {
        Interrupt* interrupt = m_interrupt;
        m_interrupt = nullptr;
        McuTimer::runEvent();
        m_interrupt = interrupt;
        return;
    }
    if( match ) m_matches = 0;
    McuTimer::runEvent();
}

void PicTimer2::configureA( uint8_t NewT2CON )
{
    uint8_t presc = getRegBitsVal( NewT2CON, m_T2CKPS );
    uint8_t postc = getRegBitsVal( NewT2CON, m_TOUTPS );

    setPrescIndex( presc );
    setPsPerTick( m_prescaler*m_mcu->psInst() );
    m_postscaler = postc+1;
    m_matches = 0;

    bool en = getRegBitsBool( NewT2CON, m_TMR2ON );
    if( en != m_running ) enable( en );
}

void PicTimer2::configureB( uint8_t NewPR2 )
{
    if( NewPR2 == m_ovfMatch ) return;
    updtCount();
    m_ovfMatch  = NewPR2;
    m_ovfPeriod = m_ovfMatch + 1;
    sheduleEvents();
}

//--------------------------------------------------
// TIMER 16 Bit-------------------------------------


PicTimer16bit::PicTimer16bit( eMcu* mcu, QString name )
             : PicTimer( mcu, name )
{
    m_maxCount = 0xFFFF;
}
PicTimer16bit::~PicTimer16bit(){}

void PicTimer16bit::setup()
{
    m_T1CKPS = getRegBits("T1CKPS0,T1CKPS1", m_mcu );
    m_T1OSCEN = getRegBits("T1OSCEN", m_mcu );
    m_T1SYNC  = getRegBits("T1SYNC", m_mcu );

    m_TMR1ON = getRegBits("TMR1ON", m_mcu );
}

void PicTimer16bit::configureA( uint8_t NewT1CON )
{
    m_t1sync = getRegBitsVal( NewT1CON, m_T1SYNC ) ? 0 : 1; // Used for sleep mode

    uint8_t ps = getRegBitsVal( NewT1CON, m_T1CKPS );

    setPrescIndex( ps );

    m_mode  = getRegBitsVal(  NewT1CON, m_TMR1CS );
    m_t1Osc = getRegBitsBool( NewT1CON, m_T1OSCEN ) && m_mode; // T1 osc depends on TMR1CS

    configureClock();

    bool en = getRegBitsBool( NewT1CON, m_TMR1ON );
    if( en != m_running ) enable( en );
}

void PicTimer16bit::sheduleEvents()
{
    if( m_running && m_t1Osc ) /// TODO: RC oscillator // 32.768 KHz Oscillator
    {
        uint64_t circTime = Simulator::self()->circTime();
        m_psPerTick = 30517578; // Sim cycs per Timer tick for 32.768 KHz

        uint32_t ovfPeriod = m_ovfPeriod;
        if( m_countVal > m_ovfMatch ) ovfPeriod = m_maxCount+1; // OVF before counter: count to maxCount and restart

        uint64_t time2ovf = (ovfPeriod-m_countVal)*m_psPerTick; // cycles in ps
        if( m_timeOffset ) time2ovf -= m_psPerTick-m_timeOffset;

        uint64_t ovfTime = circTime + time2ovf;// Absolute simulation time (ps) when OVF will occur

        if( m_ovfTime != ovfTime )
        {
            m_ovfTime = ovfTime;
            Simulator::self()->cancelEvents( this );
            Simulator::self()->addEvent( time2ovf, this );
        }
    }
    else McuTimer::sheduleEvents();
}

void PicTimer16bit::sleep( int mode )
{
    m_sleepMode = m_mode ? (m_t1sync & m_mode) : 0xFF;
    McuTimer::sleep( mode );
}

//--------------------------------------------------
// TIMER 1 -----------------------------------------

PicTimer160::PicTimer160( eMcu* mcu, QString name)
           : PicTimer16bit( mcu, name )
{
}
PicTimer160::~PicTimer160(){}

void PicTimer160::setup()
{
    PicTimer16bit::setup();

    m_TMR1CS = getRegBits("TMR1CS", m_mcu );
}

void PicTimer160::configureClock()
{
    m_psPerTick = m_prescaler*m_mcu->psInst();
    enableExtClock( m_mode == 1 );
}

//--------------------------------------------------
// TIMER 1 16f1826 ---------------------------------

PicTimer161::PicTimer161( eMcu* mcu, QString name)
           : PicTimer16bit( mcu, name )
{
}
PicTimer161::~PicTimer161(){}

void PicTimer161::setup()
{
    PicTimer16bit::setup();

    m_TMR1CS = getRegBits("TMR1CS0,TMR1CS1", m_mcu );
}

void PicTimer161::configureClock()
{
    switch( m_mode ) {
    case 0:
        m_psPerTick = m_prescaler*m_mcu->psInst();
        enableExtClock( false );
        break;
    case 1:
        m_psPerTick = m_prescaler*m_mcu->psInst()/4;
        enableExtClock( false );
        break;
    case 2:
        if( m_t1Osc ) ; /// TODO: If T1OSCEN = 1: Crystal oscillator on T1OSI/T1OSO pins
        else          enableExtClock( true );
        break;
    case 3: break;
        /// TODO: Timer1 clock source is Capacitive Sensing Oscillator (CAPOSC)
    } 


}

//--------------------------------------------------
// TIMER 3 (PIC18) ---------------------------------

PicTimer3::PicTimer3( eMcu* mcu, QString name)
           : PicTimer16bit( mcu, name )
{
}

PicTimer3::~PicTimer3(){}

void PicTimer3::setup()
{
    m_TMR3ON = getRegBits("TMR3ON", m_mcu );
    m_T3CKPS = getRegBits("T3CKPS0,T3CKPS1", m_mcu );
    m_TMR3CS = getRegBits("TMR3CS", m_mcu );
    m_T3SYNC = getRegBits("T3SYNC", m_mcu );
}

void PicTimer3::configureA( uint8_t NewT3CON )
{
    m_t1sync = getRegBitsVal( NewT3CON, m_T3SYNC ) ? 0 : 1; // used for sleep mode
    m_t1Osc  = false;                                        // no T1OSCEN equivalent

    uint8_t ps = getRegBitsVal( NewT3CON, m_T3CKPS );
    setPrescIndex( ps );

    m_mode = getRegBitsVal( NewT3CON, m_TMR3CS );
    configureClock();

    bool en = getRegBitsBool( NewT3CON, m_TMR3ON );
    if( en != m_running ) enable( en );
}

void PicTimer3::configureClock()
{
    m_psPerTick = m_prescaler*m_mcu->psInst();
    enableExtClock( m_mode == 1 ); // TMR3CS=1: external clock on RC0/T13CKI
}

