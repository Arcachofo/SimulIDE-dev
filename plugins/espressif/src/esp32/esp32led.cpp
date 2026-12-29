/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32led.h"
#include "qemudevice.h"
#include "simulator.h"
#include "iopin.h"

// Bridge payload: frequency [0:26], resolution [27:31], update [32], reset [33], pause [34].
#define LEDC_TIMER_BRIDGE_FREQ_MASK 0x07FFFFFFU
#define LEDC_TIMER_BRIDGE_RES_SHIFT 27
#define LEDC_TIMER_BRIDGE_UPDATE (1ULL << 32)
#define LEDC_TIMER_BRIDGE_RESET  (1ULL << 33)
#define LEDC_TIMER_BRIDGE_PAUSE  (1ULL << 34)

Esp32Led::Esp32Led( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
        : QemuModule( mcu, name, n, clk, memStart, memEnd )
{
    for( int i=0; i<8; ++i )
        m_timers[i] = new LedTimer( name+"-Timer"+QString::number(i), i < 4 );

    for( int i=0; i<16; ++i )
        m_leds[i] = new LedPwm( name+"-Led"+QString::number(i) );
}
Esp32Led::~Esp32Led(){}

void Esp32Led::reset()
{
    for( LedTimer* timer : m_timers ) timer->initialize(); // Can be running if Reset pin was used
    for( LedPwm*   led   : m_leds   ) led->initialize();

    for( int i=0;  i<8; ++i ) m_leds[i]->setTimer( m_timers[0] );
    for( int i=8; i<16; ++i ) m_leds[i]->setTimer( m_timers[4] );
}

void Esp32Led::writeRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    //qDebug() << "Esp32Led::writeRegister" << offset;
    switch( offset ) {
        case 0x000:   // LEDC_HSCHx_CONF0_REG
        case 0x014:
        case 0x028:
        case 0x03C:
        case 0x050:
        case 0x064:
        case 0x078:
        case 0x08C:
        case 0x0A0:   // LEDC_LSCHx_CONF0_REG
        case 0x0B4:
        case 0x0C8:
        case 0x0DC:
        case 0x0F0:
        case 0x104:
        case 0x118:
        case 0x12C:{
            int led = offset/0x14;
            int timer = m_eventValue & 0b11;
            int timerIndex = timer + (led < 8 ? 0 : 4);
            m_leds[led]->setTimer( m_timers[timerIndex] );
            //qDebug() << "LedPwm Timer" << led << timer;
        }break;
        case 0x008:   // LEDC_HSCHx_DUTY_REG
        case 0x01C:
        case 0x030:
        case 0x044:
        case 0x058:
        case 0x06C:
        case 0x080:
        case 0x094:
        case 0x0A8:   // LEDC_LSCHx_DUTY_REG
        case 0x0BC:
        case 0x0D0:
        case 0x0E4:
        case 0x0F8:
        case 0x10C:
        case 0x120:
        case 0x134:{
            int led = (offset-0x008)/0x14;
            uint32_t duty = m_eventValue > 1000 ? 1000 : m_eventValue;
            m_leds[led]->m_duty = duty;
            //qDebug() << "LedPwm Duty" << led << m_eventValue;
        }break;

        case 0x140:   // LEDC_HSTIMERx_CONF_REG
        case 0x148:
        case 0x150:
        case 0x158:
        case 0x160:   // LEDC_LSTIMERx_CONF_REG
        case 0x168:
        case 0x170:
        case 0x178:{
            int timer = (offset-0x140)/8;
            uint32_t freq = m_eventValue & LEDC_TIMER_BRIDGE_FREQ_MASK;
            uint8_t resolution = (m_eventValue >> LEDC_TIMER_BRIDGE_RES_SHIFT) & 0x1F;
            bool update = m_eventValue & LEDC_TIMER_BRIDGE_UPDATE;
            bool reset = m_eventValue & LEDC_TIMER_BRIDGE_RESET;
            bool pause = m_eventValue & LEDC_TIMER_BRIDGE_PAUSE;
            uint64_t period_ps = freq ? 1000000000000ULL/freq : 0;
            m_timers[timer]->configure( period_ps, resolution, update, reset, pause );
            //qDebug() << "LedPwm Timer freq" << timer << freq;
        }break;
    }
}

void Esp32Led::readRegister()
{
    uint64_t offset = m_eventAddress - m_memStart;
    uint32_t value = 0;
    //qDebug() <<"Esp32Led::readRegister"<< m_number << offset<< m_eventValue ;
    switch( offset ) {
        case 0x144:   // LEDC_HSTIMERx_VALUE_REG
        case 0x14C:
        case 0x154:
        case 0x15C:
        case 0x164:   // LEDC_LSTIMERx_VALUE_REG
        case 0x16C:
        case 0x174:
        case 0x17C:{
            int timer = (offset-0x144)/8;
            value = m_timers[timer]->readCounter();
        }break;
    }
    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

IoPin** Esp32Led::getPinPtr( int n )
{
    if( n > 15 ) return nullptr;
    return &m_leds[n]->m_pin;
}

void Esp32Led::setDummy( IoPin* pin )
{
    for( int i=0; i<16; ++i ) m_leds[i]->m_pin = pin;
}

// -------------------------------------------------

LedPwm::LedPwm( QString id )
      : eElement( id )
{
    m_duty = 0;
    m_matchTime = 0;
    m_timer = nullptr;
}
LedPwm::~LedPwm(){}

void LedPwm::initialize()
{
    Simulator::self()->cancelEvents( this );
    m_duty = 0;
    m_timer = nullptr;
}

void LedPwm::runEvent()
{
    if( m_pin ) m_pin->setOutState( false );
}

void LedPwm::scheduleEvents()
{
    Simulator::self()->addEvent( m_matchTime, this );
}

void LedPwm::updatePhase( uint64_t period, uint64_t phase )
{
    Simulator::self()->cancelEvents( this );
    if( !m_duty || !period ){
        if( m_pin ) m_pin->setOutState( false );
        return;
    }
    if( m_duty >= 1000 ){
        if( m_pin ) m_pin->setOutState( true );
        return;
    }

    uint64_t match = period*m_duty/1000;
    if( phase < match ){
        if( m_pin ) m_pin->setOutState( true );
        m_matchTime = match-phase;
        scheduleEvents();
    }else{
        if( m_pin ) m_pin->setOutState( false );
    }
}

void LedPwm::ovf( uint64_t p )
{
    if( !m_duty || p == 0 ){
        Simulator::self()->cancelEvents( this );
        if( m_pin ) m_pin->setOutState( false );
        return;
    }
    if( m_duty >= 1000 ){
        Simulator::self()->cancelEvents( this );
        if( m_pin ) m_pin->setOutState( true );
        return;
    }
    if( m_pin ) m_pin->setOutState( true );
    m_matchTime = p*m_duty/1000;
    //qDebug() << "LedPwm::ovf" << m_matchTime << p << m_duty;
    if( m_matchTime < p ) scheduleEvents();
}

void LedPwm::setTimer( LedTimer* t )
{
    if( m_timer == t ){
        if( m_timer ) m_timer->addLedPwm( this );
        return;
    }

    if( m_timer ) m_timer->remLedPwm( this );
    m_timer = t;
    m_timer->addLedPwm( this );
}
// -------------------------------------------------

LedTimer::LedTimer( QString id, bool highSpeed )
        : eElement( id )
{
    m_period = 0;
    m_resolution = 0;
    m_pendingPeriod = 0;
    m_pendingResolution = 0;
    m_cycleStartTime = 0;
    m_phaseOffset = 0;
    m_hasPending = false;
    m_highSpeed = highSpeed;
    m_paused = false;
    m_loggedOverflows = 0;
}
LedTimer::~LedTimer(){}

void LedTimer::initialize()
{
    Simulator::self()->cancelEvents( this );
    m_period = 0;
    m_resolution = 0;
    m_pendingPeriod = 0;
    m_pendingResolution = 0;
    m_cycleStartTime = 0;
    m_phaseOffset = 0;
    m_hasPending = false;
    m_paused = false;
    m_loggedOverflows = 0;
    m_leds.clear();
}

void LedTimer::runEvent()
{
    if( m_paused ){
        //qDebug() << "[LEDC-TIMER]" << getId() << "overflow while paused";
        return;
    }

    m_cycleStartTime = Simulator::self()->circTime();
    m_phaseOffset = 0;
    // High-speed timer parameters latch at overflow.
    if( m_highSpeed && m_hasPending ){
        m_period = m_pendingPeriod;
        m_resolution = m_pendingResolution;
        m_hasPending = false;
    }

    if( m_loggedOverflows < 8 ){
        //qDebug() << "[LEDC-TIMER]" << getId() << "overflow"
        //         << "count" << int(m_loggedOverflows+1)
        //         << "time_ps" << m_cycleStartTime
        //         << "period_ps" << m_period
        //         << "resolution" << int(m_resolution)
        //         << "channels" << m_leds.size();
        ++m_loggedOverflows;
    }

    for( LedPwm* pwm : m_leds ) pwm->ovf( m_period );

    if( m_period ) Simulator::self()->addEvent( m_period, this );
}

void LedTimer::configure( uint64_t p, uint8_t resolution, bool update, bool reset, bool pause )
{
    //qDebug() << "[LEDC-TIMER]" << getId() << "configure"
    //         << "period_ps" << p
    //         << "resolution" << int(resolution)
    //         << "update" << update << "reset" << reset << "pause" << pause
    //         << "active_period_ps" << m_period
    //         << "active_resolution" << int(m_resolution)
    //         << "paused" << m_paused;

    m_pendingPeriod = p;
    m_pendingResolution = resolution;
    m_hasPending = true;

    if( pause ) setPaused( true );

    // Low-speed timers require PARA_UP; high-speed timers latch at overflow.
    bool apply = m_highSpeed ? (m_period == 0 || update || reset) : update;
    if( reset ){
        if( apply ) activatePending( true );
        else        resetPhase();
    }else if( apply ) activatePending( false );

    if( !pause && m_paused ) setPaused( false );
}

void LedTimer::activatePending( bool resetPhaseNow )
{
    if( !m_hasPending ){
        //qDebug() << "[LEDC-TIMER]" << getId()
        //         << "activate requested without pending parameters"
        //         << "reset_phase" << resetPhaseNow;
        if( resetPhaseNow ) resetPhase();
        return;
    }

    uint64_t now = Simulator::self()->circTime();
    uint64_t oldPeriod = m_period;
    uint8_t oldResolution = m_resolution;
    uint64_t oldPhase = oldPeriod ? phaseAt( now ) : 0;

    m_period = m_pendingPeriod;
    m_resolution = m_pendingResolution;
    m_hasPending = false;

    //qDebug() << "[LEDC-TIMER]" << getId() << "activated"
    //         << "old_period_ps" << oldPeriod
    //         << "old_resolution" << int(oldResolution)
    //         << "new_period_ps" << m_period
    //         << "new_resolution" << int(m_resolution)
    //         << "old_phase_ps" << oldPhase
    //         << "reset_phase" << resetPhaseNow
    //         << "paused" << m_paused
    //         << "channels" << m_leds.size();

    if( resetPhaseNow || !oldPeriod ){
        resetPhase();
        return;
    }
    if( oldPeriod == m_period && oldResolution == m_resolution ) return;

    if( !m_period ){
        Simulator::self()->cancelEvents( this );
        m_cycleStartTime = now;
        m_phaseOffset = 0;
        if( !m_paused )
            for( LedPwm* pwm : m_leds ) pwm->ovf( 0 );
        return;
    }

    // Preserve the fractional cycle position when a low-speed update changes period.
    uint64_t newPhase = (uint64_t)((long double)oldPhase*m_period/oldPeriod);
    m_cycleStartTime = now;
    m_phaseOffset = newPhase;
    Simulator::self()->cancelEvents( this );
    if( m_paused ) return;
    Simulator::self()->addEvent( m_period-newPhase, this );
    for( LedPwm* pwm : m_leds ) pwm->updatePhase( m_period, newPhase );
}

void LedTimer::resetPhase()
{
    m_cycleStartTime = Simulator::self()->circTime();
    m_phaseOffset = 0;
    //qDebug() << "[LEDC-TIMER]" << getId() << "reset phase"
    //         << "time_ps" << m_cycleStartTime
    //         << "period_ps" << m_period
    //         << "resolution" << int(m_resolution)
    //         << "paused" << m_paused
    //         << "channels" << m_leds.size();
    Simulator::self()->cancelEvents( this );
    if( m_paused ) return;
    if( m_period ) Simulator::self()->addEvent( m_period, this );
    for( LedPwm* pwm : m_leds ) pwm->ovf( m_period );
}

void LedTimer::setPaused( bool pause )
{
    if( m_paused == pause ) return;

    uint64_t now = Simulator::self()->circTime();
    if( pause ){
        m_phaseOffset = phaseAt( now );
        m_cycleStartTime = now;
        m_paused = true;
        //qDebug() << "[LEDC-TIMER]" << getId() << "paused"
        //         << "time_ps" << now << "phase_ps" << m_phaseOffset
        //         << "period_ps" << m_period;
        Simulator::self()->cancelEvents( this );
        for( LedPwm* pwm : m_leds ) Simulator::self()->cancelEvents( pwm );
        return;
    }

    m_cycleStartTime = now;
    m_paused = false;
    //qDebug() << "[LEDC-TIMER]" << getId() << "resumed"
    //         << "time_ps" << now << "phase_ps" << m_phaseOffset
    //         << "period_ps" << m_period
    //         << "resolution" << int(m_resolution);
    if( !m_period ){
        for( LedPwm* pwm : m_leds ) pwm->ovf( 0 );
        return;
    }

    uint64_t timeToOverflow = m_period-m_phaseOffset;
    if( !timeToOverflow ) timeToOverflow = m_period;
    Simulator::self()->addEvent( timeToOverflow, this );
    for( LedPwm* pwm : m_leds ) pwm->updatePhase( m_period, m_phaseOffset );
}

uint32_t LedTimer::readCounter()
{
    if( !m_period || !m_resolution || m_resolution > 20 ) return 0;

    uint64_t phase = phaseAt( Simulator::self()->circTime() );
    uint64_t counterRange = 1ULL << m_resolution;
    uint64_t counter = phase*counterRange/m_period;
    return counter & 0x000FFFFF;
}

uint64_t LedTimer::phaseAt( uint64_t time ) const
{
    if( !m_period ) return 0;
    if( m_paused ) return m_phaseOffset;
    uint64_t elapsed = time >= m_cycleStartTime ? time-m_cycleStartTime : 0;
    uint64_t phase = elapsed % m_period;
    phase += m_phaseOffset;
    if( phase >= m_period ) phase -= m_period;
    return phase;
}

void LedTimer::addLedPwm( LedPwm* l )
{
    if( !m_leds.contains( l) ){
        m_leds.append( l );
        //qDebug() << "[LEDC-TIMER]" << getId() << "channel attached"
        //         << l->getId() << "channel_count" << m_leds.size();
    }
}

void LedTimer::remLedPwm( LedPwm* l )
{
    if( m_leds.removeOne( l) ){;}
        // qDebug() << "[LEDC-TIMER]" << getId() << "channel detached"
        //          << l->getId() << "channel_count" << m_leds.size();
}
