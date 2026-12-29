/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32s3led.h"
#include "simulator.h"
#include "iopin.h"

#define S3_LEDC_CHANNEL_CONF0_BASE 0x000
#define S3_LEDC_CHANNEL_DUTY_BASE  0x008
#define S3_LEDC_CHANNEL_STRIDE     0x014
#define S3_LEDC_TIMER_CONF_BASE    0x0A0
#define S3_LEDC_TIMER_VALUE_BASE   0x0A4
#define S3_LEDC_TIMER_STRIDE       0x008
#define S3_LEDC_GLOBAL_CONF        0x0D0

#define S3_LEDC_TIMER_DUTY_RES_MASK 0x0000000F
#define S3_LEDC_TIMER_DIV_MASK      0x003FFFF0
#define S3_LEDC_TIMER_PAUSE         (1U << 22)
#define S3_LEDC_TIMER_RESET         (1U << 23)
#define S3_LEDC_TIMER_TICK_SEL      (1U << 24)
#define S3_LEDC_TIMER_PARA_UP       (1U << 25)

#define S3_LEDC_CLK_APB             1
#define S3_LEDC_CLK_RC_FAST         2
#define S3_LEDC_CLK_XTAL            3

Esp32S3Led::Esp32S3Led( QemuDevice* mcu, QString name, uint32_t* clk,
                        uint64_t memStart, uint64_t memEnd )
         : QemuModule( mcu, name, 0, clk, memStart, memEnd )
         , m_globalConf( 0 )
{
    for( int i=0; i<4; ++i )
        m_timers[i] = new LedTimer( name+"-Timer"+QString::number(i), false );
    for( int i=0; i<8; ++i )
        m_leds[i] = new LedPwm( name+"-Led"+QString::number(i) );

    reset();
}
Esp32S3Led::~Esp32S3Led(){}

void Esp32S3Led::reset()
{
    for( LedTimer* timer : m_timers ) timer->initialize(); // Can be running if Reset pin was used
    for( LedPwm*   led   : m_leds   ) led->initialize();
    for( int i=0; i<8; ++i ) m_leds[i]->setTimer( m_timers[0] );

    m_globalConf = 0;
    for( int i=0; i<4; ++i ) m_timerConf[i] = 0;
    for( int i=0; i<8; ++i ){
        m_channelConf0[i] = 0;
        m_dutyRegs[i] = 0;
        m_leds[i]->m_duty = 0;
    }
}

void Esp32S3Led::writeRegister()
{
    const uint64_t offset = m_eventAddress-m_memStart;

    if( offset == S3_LEDC_GLOBAL_CONF ){
        m_globalConf = m_eventValue;
        //qDebug() << "[LEDC-S3] global configuration"
        //         << "value" << QString::number(m_globalConf, 16)
        //         << "clock_select" << int(m_globalConf & 0x3);
        return;
    }

    if( offset < S3_LEDC_CHANNEL_CONF0_BASE+8*S3_LEDC_CHANNEL_STRIDE
     && (offset%S3_LEDC_CHANNEL_STRIDE) == 0 ){
        const int channel = offset/S3_LEDC_CHANNEL_STRIDE;
        m_channelConf0[channel] = m_eventValue;
        m_leds[channel]->setTimer( m_timers[m_eventValue & 0x3] );
        updateDuty( channel );
        return;
    }

    if( offset >= S3_LEDC_CHANNEL_DUTY_BASE
     && offset < S3_LEDC_CHANNEL_DUTY_BASE+8*S3_LEDC_CHANNEL_STRIDE
     && ((offset-S3_LEDC_CHANNEL_DUTY_BASE)%S3_LEDC_CHANNEL_STRIDE) == 0 ){
        const int channel = (offset-S3_LEDC_CHANNEL_DUTY_BASE)/S3_LEDC_CHANNEL_STRIDE;
        m_dutyRegs[channel] = m_eventValue;
        updateDuty( channel );
        return;
    }

    if( offset >= S3_LEDC_TIMER_CONF_BASE
     && offset < S3_LEDC_TIMER_CONF_BASE+4*S3_LEDC_TIMER_STRIDE
     && ((offset-S3_LEDC_TIMER_CONF_BASE)%S3_LEDC_TIMER_STRIDE) == 0 ){
        const int timer = (offset-S3_LEDC_TIMER_CONF_BASE)/S3_LEDC_TIMER_STRIDE;
        const uint32_t value = m_eventValue;
        const uint32_t previousConf = m_timerConf[timer];
        uint32_t config = previousConf & (S3_LEDC_TIMER_DUTY_RES_MASK
                                        | S3_LEDC_TIMER_DIV_MASK
                                        | S3_LEDC_TIMER_TICK_SEL);
        const uint32_t dividerField = value & S3_LEDC_TIMER_DIV_MASK;
        const uint32_t resolutionField = value & S3_LEDC_TIMER_DUTY_RES_MASK;

        // The S3 HAL writes the timer divider, resolution, and update control
        // as separate MMIO field writes. Preserve previously staged fields
        // until PARA_UP latches them into the timer.
        if( dividerField )
            config = (config & ~S3_LEDC_TIMER_DIV_MASK) | dividerField;
        if( resolutionField )
            config = (config & ~S3_LEDC_TIMER_DUTY_RES_MASK) | resolutionField;
        if( (dividerField && resolutionField)
         || (value & S3_LEDC_TIMER_TICK_SEL) ){
            config &= ~S3_LEDC_TIMER_TICK_SEL;
            config |= value & S3_LEDC_TIMER_TICK_SEL;
        }

        const uint32_t effectiveValue = config
                                      | (value & (S3_LEDC_TIMER_PAUSE
                                                | S3_LEDC_TIMER_RESET
                                                | S3_LEDC_TIMER_PARA_UP));
        const uint8_t resolution = effectiveValue & S3_LEDC_TIMER_DUTY_RES_MASK;
        const uint32_t divider = (effectiveValue & S3_LEDC_TIMER_DIV_MASK) >> 4;

        uint32_t sourceHz = 0;
        // LEDC_CONF.clk_en forces register access; the low selector bits choose
        // the timer source independently of that bit.
        if( effectiveValue & S3_LEDC_TIMER_TICK_SEL ) sourceHz = 1000000U; // REF_TICK
        else{
            switch( m_globalConf & 0x3 ){
                case S3_LEDC_CLK_APB:
                    sourceHz = m_frequency ? *m_frequency : 0;
                    break;
                case S3_LEDC_CLK_RC_FAST: sourceHz = 20000000U; break;
                case S3_LEDC_CLK_XTAL:    sourceHz = 40000000U; break;
                default: break;
            }
        }

        uint64_t frequency = 0;
        if( divider && resolution && resolution <= 14 && sourceHz )
            frequency = (uint64_t)sourceHz*256ULL/(divider*(1ULL << resolution));

        const uint64_t period = frequency ? 1000000000000ULL/frequency : 0;
        //qDebug() << "[LEDC-S3] timer configuration"
        //         << "timer" << timer
        //         << "raw" << QString::number(value, 16)
        //         << "effective" << QString::number(effectiveValue, 16)
        //         << "resolution" << int(resolution)
        //         << "divider_q8_8" << divider
        //         << "tick_sel" << bool(effectiveValue & S3_LEDC_TIMER_TICK_SEL)
        //         << "global_clock_select" << int(m_globalConf & 0x3)
        //         << "source_hz" << sourceHz
        //         << "calculated_hz" << frequency
        //         << "period_ps" << period
        //         << "para_up" << bool(effectiveValue & S3_LEDC_TIMER_PARA_UP)
        //         << "reset" << bool(effectiveValue & S3_LEDC_TIMER_RESET)
        //         << "pause" << bool(effectiveValue & S3_LEDC_TIMER_PAUSE);

        m_timerConf[timer] = config | (effectiveValue & S3_LEDC_TIMER_PAUSE);
        m_timers[timer]->configure( period, resolution,
                                    !!(effectiveValue & S3_LEDC_TIMER_PARA_UP),
                                    !!(effectiveValue & S3_LEDC_TIMER_RESET),
                                    !!(effectiveValue & S3_LEDC_TIMER_PAUSE) );

        for( int channel=0; channel<8; ++channel )
            if( (m_channelConf0[channel] & 0x3) == uint32_t(timer) ) updateDuty( channel );
    }
}

void Esp32S3Led::updateDuty( int channel )
{
    const int timer = m_channelConf0[channel] & 0x3;
    m_leds[channel]->setTimer( m_timers[timer] );

    const uint32_t resolution = m_timers[timer]->m_resolution;
    if( resolution == 0 || resolution > 14 ){
        m_leds[channel]->m_duty = 0;
        return;
    }

    // S3 LEDC duty is 15.4 fixed-point, with up to 14 whole bits.
    uint32_t duty = (m_dutyRegs[channel] >> 4) & 0x7FFF;
    const uint32_t maxDuty = 1U << resolution;
    if( duty > maxDuty ) duty = maxDuty;
    m_leds[channel]->m_duty = (uint32_t)(1000ULL*duty/maxDuty);

    if( !m_timers[timer]->m_paused )
        m_leds[channel]->updatePhase( m_timers[timer]->m_period,
                                      m_timers[timer]->phaseAt( Simulator::self()->circTime() ) );
}

void Esp32S3Led::readRegister()
{
    const uint64_t offset = m_eventAddress-m_memStart;
    uint32_t value = 0;

    if( offset == S3_LEDC_GLOBAL_CONF ) value = m_globalConf;
    else if( offset < S3_LEDC_CHANNEL_CONF0_BASE+8*S3_LEDC_CHANNEL_STRIDE
          && (offset%S3_LEDC_CHANNEL_STRIDE) == 0 ){
        value = m_channelConf0[offset/S3_LEDC_CHANNEL_STRIDE];
    }else if( offset >= S3_LEDC_CHANNEL_DUTY_BASE
           && offset < S3_LEDC_CHANNEL_DUTY_BASE+8*S3_LEDC_CHANNEL_STRIDE ){
        const uint64_t channelOffset = offset-S3_LEDC_CHANNEL_DUTY_BASE;
        const int channel = channelOffset/S3_LEDC_CHANNEL_STRIDE;
        const uint64_t regOffset = channelOffset%S3_LEDC_CHANNEL_STRIDE;
        if( regOffset == 0 ) value = m_dutyRegs[channel];
        else if( regOffset == 8 ) value = m_dutyRegs[channel]; // DUTY_R
    }else if( offset >= S3_LEDC_TIMER_CONF_BASE
           && offset < S3_LEDC_TIMER_CONF_BASE+4*S3_LEDC_TIMER_STRIDE ){
        const uint64_t timerOffset = offset-S3_LEDC_TIMER_CONF_BASE;
        const int timer = timerOffset/S3_LEDC_TIMER_STRIDE;
        if( (timerOffset%S3_LEDC_TIMER_STRIDE) == 0 ) value = m_timerConf[timer];
        else if( (timerOffset%S3_LEDC_TIMER_STRIDE) == 4 )
            value = m_timers[timer]->readCounter() & 0x3FFF;
    }

    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

IoPin** Esp32S3Led::getPinPtr( int n )
{
    if( n < 0 || n >= 8 ) return nullptr;
    return &m_leds[n]->m_pin;
}

void Esp32S3Led::setDummy( IoPin* pin )
{
    for( int i=0; i<8; ++i ) m_leds[i]->m_pin = pin;
}
