/***************************************************************************
 *   Copyright (C) 2027 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/
//
// Reference: PIC18F4520 datasheet DS39631E, sections 15 and 16.

#include "pic18ccp.h"
#include "picicunit.h"
#include "datautils.h"
#include "regwatcher.h"
#include "mcuinterrupts.h"
#include "picpin.h"
#include "mcutimer.h"
#include "e_mcu.h"
#include "simulator.h"

Pic18PwmDelay::Pic18PwmDelay( Pic18Pwm* pwm, QString id )
             : eElement( id )
{
    m_pwm = pwm;
}

void Pic18PwmDelay::runEvent() { m_pwm->delayEnd(); }

//------------------------------------------------------
//-- PWM -----------------------------------------------

Pic18Pwm::Pic18Pwm( eMcu* mcu, QString name )
        : PicPwmUnit( mcu, name )
        , m_delay( this, mcu->getId()+"-"+name+"-delay" )
{
    m_ccp = nullptr;
    m_used = 0;
    m_invert = 0;
    m_bridge = m_nextBridge = 0;
    m_deadBand = 0;
    m_shutState = 0;
    m_started = m_signal = m_dead = m_blank = m_shut = m_restart = false;
    m_ccprL = nullptr;
    m_ccprH = nullptr;
}
Pic18Pwm::~Pic18Pwm(){}

void Pic18Pwm::setup()
{
    QString n = m_name.right(1);

    m_DCxB  = getRegBits("DC"+n+"B0,DC"+n+"B1", m_mcu );
    m_ccprL = m_mcu->getReg("CCPR"+n+"L");
    m_ccprH = m_mcu->getReg("CCPR"+n+"H");

    m_enhanced = n == "1" && m_mcu->bitRegs()->contains("P1M0");
    if( m_enhanced ) m_PxM = getRegBits("P1M0,P1M1", m_mcu );
}

void Pic18Pwm::initialize() // PWM mode disabled
{
    Simulator::self()->cancelEvents( this );
    Simulator::self()->cancelEvents( &m_delay );
    clear();
    releasePins();

    m_comMatch = 0;
    m_bridge = m_nextBridge = 0;
    m_started = m_signal = m_dead = m_blank = false;
}

void Pic18Pwm::configure( uint8_t newCCPxCON )
{
    uint8_t bridge = m_enhanced ? getRegBitsVal( newCCPxCON, m_PxM ) : 0;

    m_invert = 0;
    if( m_enhanced && (newCCPxCON & 2) ) m_invert |= 0b0101; // P1A, P1C active low
    if( m_enhanced && (newCCPxCON & 1) ) m_invert |= 0b1010; // P1B, P1D active low

    m_nextBridge = bridge;
    bool newDir = m_started && isFullBridge() && (bridge & 1); // Direction changes at the end of this period
    if( !newDir )
    {
        if( m_bridge != bridge )
        {
            m_dead = false;
            Simulator::self()->cancelEvents( &m_delay );
        }
        m_bridge = bridge;
    }
    uint8_t used = (bridge & 1) ? 0b1111 : bridge ? 0b0011 : 0b0001;
    if( used != m_used )
    {
        releasePins();
        m_used = used;
        for( uint i=0; i<m_pins.size(); ++i )
            if( m_pins[i] && (m_used & 1<<i) ) m_pins[i]->controlPin( true, false );
        if( m_shut ) shutPins();
    }
    m_enabled = true;
    updatePins();

    if( m_timer && m_timer->running() ) sheduleEvents( m_timer->ovfMatch(), m_timer->getCount() );
}

void Pic18Pwm::tov() // Start of period
{
    if( !m_enabled ) return;

    if( m_ccp ) m_ccp->checkShutdown();

    m_comMatch = (*m_ccprL<<2) | getRegBitsVal( m_DCxB ); // Duty cycle is latched here
    *m_ccprH   = *m_ccprL;

    if( m_shut && m_restart )
    {
        m_shut = m_restart = false;
        for( uint i=0; i<m_pins.size(); ++i )
            if( m_pins[i] && (m_used & 1<<i) ) m_pins[i]->controlPin( true, false ); // Pin direction given back to TRIS
    }
    m_bridge  = m_nextBridge;
    m_started = true;
    m_blank   = false;
    setSignal( m_comMatch > 0 );
    updatePins();
}

void Pic18Pwm::runEvent() // End of duty cycle
{
    if( m_enabled ) setSignal( false );
}

void Pic18Pwm::setSignal( bool s )
{
    if( m_signal == s ) return;
    m_signal = s;

    if( m_bridge == 2 ) // Half-bridge: one output turns off now, the other one turns on after the dead band
    {
        Simulator::self()->cancelEvents( &m_delay );
        m_dead = m_deadBand > 0;
        if( m_dead ) Simulator::self()->addEvent( m_deadBand*m_mcu->psInst(), &m_delay );
    }
    updatePins();
}

void Pic18Pwm::delayEnd()
{
    if( !m_enabled ) return;

    if( m_bridge != m_nextBridge ) // Full-bridge: 1 Timer2 tick before next period
    {
        m_bridge = m_nextBridge;
        m_blank  = true;
    }
    m_dead = false;
    updatePins();
}

void Pic18Pwm::sheduleEvents( uint32_t ovf, uint32_t countVal, int )
{
    Simulator::self()->cancelEvents( this );
    if( !m_enabled || !m_timer->running() ) return;

    uint64_t tick    = m_timer->psPerTick();
    uint64_t elapsed = countVal*tick;              // Since the beginning of this period
    if( m_timer->timeOffset() ) elapsed += tick-m_timer->timeOffset();

    uint64_t ticks = countVal > ovf ? m_timer->maxCount()+1 : ovf+1;
    uint64_t match = m_comMatch*tick/4;            // 8 + 2 bits
    if( m_comMatch && match >= elapsed && m_comMatch < ticks*4 )
        Simulator::self()->addEvent( match-elapsed, this );

    if( m_bridge != m_nextBridge )
    {
        uint64_t change = (ticks-1)*tick;
        Simulator::self()->cancelEvents( &m_delay );
        if( change > elapsed ) Simulator::self()->addEvent( change-elapsed, &m_delay );
        else                   delayEnd();
    }
}

void Pic18Pwm::updatePins()
{
    if( m_shut || !m_enabled ) return;

    uint8_t active = 0;
    if( m_started )
    {
        bool modulated = m_signal && !m_blank;
        switch( m_bridge ) {
            case 0: active = m_signal ? 0b0001 : 0;            break; // Single output
            case 1: active = 0b0001 | (modulated ? 0b1000:0);  break; // Full-bridge forward: P1A active, P1D modulated
            case 2: active = m_dead ? 0 : m_signal ? 0b0001 : 0b0010; break;
            case 3: active = 0b0100 | (modulated ? 0b0010:0);  break; // Full-bridge reverse: P1C active, P1B modulated
        }
    }
    active ^= m_invert;

    for( uint i=0; i<m_pins.size(); ++i )
        if( m_pins[i] && (m_used & 1<<i) ) m_pins[i]->scheduleState( active & 1<<i, 0 );
}

void Pic18Pwm::releasePins()
{
    for( uint i=0; i<m_pins.size(); ++i )
        if( m_pins[i] && (m_used & 1<<i) ) m_pins[i]->controlPin( false, false );
    m_used = 0;
}

void Pic18Pwm::shutdown( bool on, uint8_t state )
{
    bool newState = m_shutState != state;
    m_shutState = state;

    if( !on ){ m_restart = m_shut; return; }
    m_restart = false;
    if( m_shut && !newState ) return;

    m_shut = true;
    shutPins();
}

void Pic18Pwm::shutPins()
{
    for( uint i=0; i<m_pins.size(); ++i )
    {
        if( !m_pins[i] || !(m_used & 1<<i) ) continue;

        uint8_t state = (i & 1) ? m_shutState & 3 : m_shutState>>2 & 3; // P1B, P1D: PSSBD. P1A, P1C: PSSAC
        if( state > 1 )
        {
            m_pins[i]->controlPin( true, true );
            m_pins[i]->setPinMode( input );
        }else{
            m_pins[i]->controlPin( true, false );
            m_pins[i]->scheduleState( state, 0 );
        }
    }
}

//------------------------------------------------------
//-- CCP -----------------------------------------------

Pic18Ccp::Pic18Ccp( eMcu* mcu, QString name, int type )
        : PicCcpUnit( mcu, name, type )
{
    m_comUnit3 = new PicOcUnit( mcu, "OC3"+name.right(1) );
    m_pwm18    = static_cast<Pic18Pwm*>( m_pwmUnit );
    m_pwm18->setCcp( this );

    m_pin      = nullptr;
    m_altPin   = nullptr;
    m_faultPin = nullptr;
    m_asReg    = nullptr;

    m_useAlt  = false;
    m_useT3   = false;
    m_restart = false;
}
Pic18Ccp::~Pic18Ccp(){} // Compare units are deleted by their Timers

void Pic18Ccp::setPins( McuPin* pin, McuPin* altPin, std::vector<McuPin*> pwmPins, McuPin* fault )
{
    m_pin      = pin;
    m_altPin   = altPin;
    m_faultPin = fault;
    if( pwmPins.size() > 1 ) m_pwm18->setPins( pwmPins );
    else                     m_pwm18->setPins( { pin } );
    setPin( pin );
    m_comUnit3->m_ocPin = pin;
}

void Pic18Ccp::setup()
{
    PicCcpUnit::setup();

    m_comUnit3->setup();
    McuTimer* timer3 = m_mcu->getTimer("TIMER3");
    m_comUnit3->m_timer = timer3;
    if( timer3 ) timer3->addOcUnit( m_comUnit3 );

    bool isCcp1 = m_name.right(1) == "1";
    m_comUnit->m_startAdc = m_comUnit3->m_startAdc = !isCcp1; // Only CCP2 starts a conversion

    m_T3CCP1 = getRegBits("T3CCP1", m_mcu );
    m_T3CCP2 = getRegBits("T3CCP2", m_mcu );
    watchRegNames("T3CON", R_WRITE, this, &Pic18Ccp::t3conWritten, m_mcu );

    if( !isCcp1 || !m_mcu->regExist("ECCP1AS") ) return;

    m_asReg = m_mcu->getReg("ECCP1AS");
    m_C1OUT = getRegBits("C1OUT", m_mcu );
    m_C2OUT = getRegBits("C2OUT", m_mcu );
    watchRegNames("ECCP1AS", R_WRITE, this, &Pic18Ccp::asWritten, m_mcu );
    watchRegNames("PWM1CON", R_WRITE, this, &Pic18Ccp::delayWritten, m_mcu );

    Interrupt* comp = m_mcu->interrupts()->getInterrupt("CM");
    if( comp ) comp->callBack( this, true );
}

void Pic18Ccp::initialize()
{
    PicCcpUnit::initialize();
    m_useT3   = false;
    m_restart = false;

    if( !m_altPin ) return;
    McuPin* pin = m_useAlt ? m_altPin : m_pin;
    setPin( pin );
    m_comUnit3->m_ocPin = pin;
    m_pwm18->setPins( { pin } );
}

void Pic18Ccp::setInterrupt( Interrupt* i )
{
    PicCcpUnit::setInterrupt( i );
    m_comUnit3->m_interrupt = i;
}

void Pic18Ccp::ccprWriteL( uint8_t val )
{
    PicCcpUnit::ccprWriteL( val );
    m_comUnit3->ocrWriteL( val );
}

void Pic18Ccp::ccprWriteH( uint8_t val )
{
    PicCcpUnit::ccprWriteH( val );
    if( m_ccpMode != ccpPWM ) m_comUnit3->ocrWriteH( val );
}

void Pic18Ccp::stop() // Leave current mode
{
    switch( m_ccpMode ) {
        case ccpCAP: m_capUnit->initialize();                            break;
        case ccpCOM: m_comUnit->initialize(); m_comUnit3->initialize();  break;
        case ccpPWM: m_pwm18->initialize();                              break;
        default: break;
    }
    m_ccpMode = ccpOFF;
}

void Pic18Ccp::configureA( uint8_t CCPxCON )
{
    if( CCPxCON == m_mode ) return;
    uint8_t oldM = getRegBitsVal( m_mode, m_CCPxM );
    m_mode = CCPxCON;

    uint8_t CCPxM = getRegBitsVal( CCPxCON, m_CCPxM );
    if( CCPxM > 11 )
    {
        if( m_ccpMode != ccpPWM ) stop();
        m_ccpMode = ccpPWM;
        m_pwm18->configure( CCPxCON );
    }
    else if( CCPxM != oldM ) setMode( CCPxM );
}

void Pic18Ccp::setMode( uint8_t CCPxM ) // Capture, Compare or off
{
    bool capture = CCPxM > 3 && CCPxM < 8;
    bool compare = CCPxM > 7 || CCPxM == 2;

    ccpMode_t mode = capture ? ccpCAP : compare ? ccpCOM : ccpOFF;
    if( m_ccpMode != mode ) stop();
    m_ccpMode = mode;

    if( capture )
    {
        McuTimer* timer3 = m_comUnit3->m_timer;
        m_capUnit->m_timer = m_useT3 ? timer3 : m_comUnit->m_timer;
        m_capUnit->configure( CCPxM );
    }
    else if( compare )
    {
        compareUnit()->setMatch( *m_ccpRegL | *m_ccpRegH<<8 );
        compareUnit()->configure( CCPxM );
    }
}

void Pic18Ccp::t3conWritten( uint8_t val )
{
    bool t3both = getRegBitsBool( val, m_T3CCP2 );
    bool t3ccp2 = getRegBitsBool( val, m_T3CCP1 ) && m_name.right(1) == "2";
    bool useT3  = t3both || t3ccp2;
    if( useT3 == m_useT3 ) return;

    ccpMode_t mode = m_ccpMode;
    if( mode == ccpCAP || mode == ccpCOM ) stop();
    m_useT3 = useT3;
    if( mode == ccpCAP || mode == ccpCOM ) setMode( getRegBitsVal( m_mode, m_CCPxM ) );
}

// ---- Auto-shutdown

void Pic18Ccp::delayWritten( uint8_t val ) // PWM1CON
{
    m_restart = val & 0x80;
    m_pwm18->setDeadBand( val & 0x7F );
}

void Pic18Ccp::asWritten( uint8_t val ) // ECCP1AS
{
    if( m_faultPin ) m_faultPin->changeCallBack( this, val & 0x40 );

    uint8_t shut = val & 0x80;
    *m_asReg = val;
    if( shutdownEvent() ) shut = 0x80;     // ECCPASE can't be cleared while the event is active

    m_mcu->m_regOverride = (val & 0x7F) | shut;
    m_pwm18->shutdown( shut, val & 0x0F );
}

bool Pic18Ccp::shutdownEvent()
{
    uint8_t source = *m_asReg>>4 & 7;
    return ( (source & 1) && getRegBitsBool( m_C1OUT ) )
        || ( (source & 2) && getRegBitsBool( m_C2OUT ) )
        || ( (source & 4) && m_faultPin && !static_cast<PicPin*>( m_faultPin )->isHigh() );
}

void Pic18Ccp::checkShutdown()
{
    if( !m_asReg ) return;

    bool event = shutdownEvent();
    bool shut  = *m_asReg & 0x80;
    if( event == shut ) return;
    if( !event && !(m_restart && (*m_asReg & 0x70)) ) return; // Cleared by the program

    *m_asReg = event ? *m_asReg | 0x80 : *m_asReg & 0x7F;
    m_pwm18->shutdown( event, *m_asReg & 0x0F );
}

void Pic18Ccp::voltChanged() { checkShutdown(); }

void Pic18Ccp::callBack() { checkShutdown(); }
