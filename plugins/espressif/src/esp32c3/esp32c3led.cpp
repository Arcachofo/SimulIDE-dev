/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32c3led.h"
#include "simulator.h"
#include "iopin.h"

#define C3_LEDC_CHANNEL_CONF0_BASE 0x000
#define C3_LEDC_CHANNEL_DUTY_BASE  0x008
#define C3_LEDC_CHANNEL_STRIDE     0x014
#define C3_LEDC_TIMER_CONF_BASE    0x0A0
#define C3_LEDC_TIMER_VALUE_BASE   0x0A4
#define C3_LEDC_TIMER_STRIDE       0x008
#define C3_LEDC_GLOBAL_CONF        0x0D0

#define C3_LEDC_TIMER_DUTY_RES_MASK 0x0000000F
#define C3_LEDC_TIMER_DIV_MASK      0x003FFFF0
#define C3_LEDC_TIMER_PAUSE         (1U << 22)
#define C3_LEDC_TIMER_RESET         (1U << 23)
#define C3_LEDC_TIMER_PARA_UP       (1U << 25)

#define C3_LEDC_SLOW_CLK_APB       1
#define C3_LEDC_SLOW_CLK_RC_FAST   2
#define C3_LEDC_SLOW_CLK_XTAL      3

Esp32C3Led::Esp32C3Led( QemuDevice* mcu, QString name, uint32_t* clk,
                        uint64_t memStart, uint64_t memEnd )
        : QemuModule( mcu, name, 0, clk, memStart, memEnd )
        , m_globalConf( 0 )
{
    for( int i=0; i<4; ++i ){
        m_timers[i] = new LedTimer( name+"-Timer"+QString::number(i), false );
        m_timerConf[i] = 0;
    }
    for( int i=0; i<6; ++i ){
        m_leds[i] = new LedPwm( name+"-Led"+QString::number(i) );
        m_channelConf0[i] = 0;
    }
}
Esp32C3Led::~Esp32C3Led(){}

void Esp32C3Led::reset()
{
    for( LedTimer* timer : m_timers ) timer->initialize(); // Can be running if Reset pin was used
    for( LedPwm*   led   : m_leds   ) led->initialize();

    for( int i=0; i<6; ++i ) m_leds[i]->setTimer( m_timers[0] );

    m_globalConf = 0;
    for( int i=0; i<4; ++i ) m_timerConf[i] = 0;
    for( int i=0; i<6; ++i ) m_channelConf0[i] = 0;
}

void Esp32C3Led::writeRegister()
{
    const uint64_t offset = m_eventAddress-m_memStart;

    if( offset == C3_LEDC_GLOBAL_CONF ){
        m_globalConf = m_eventValue;
        return;
    }

    if( offset < C3_LEDC_CHANNEL_CONF0_BASE+6*C3_LEDC_CHANNEL_STRIDE
     && (offset%C3_LEDC_CHANNEL_STRIDE) == 0 ){
        const int channel = offset/C3_LEDC_CHANNEL_STRIDE;
        const uint32_t value = m_eventValue;
        m_channelConf0[channel] = value;
        m_leds[channel]->setTimer( m_timers[value & 0x3] );
        return;
    }

    if( offset >= C3_LEDC_CHANNEL_DUTY_BASE
     && offset < C3_LEDC_CHANNEL_DUTY_BASE+6*C3_LEDC_CHANNEL_STRIDE
     && ((offset-C3_LEDC_CHANNEL_DUTY_BASE)%C3_LEDC_CHANNEL_STRIDE) == 0 ){
        const int channel = (offset-C3_LEDC_CHANNEL_DUTY_BASE)/C3_LEDC_CHANNEL_STRIDE;
        const uint32_t timer = m_channelConf0[channel] & 0x3;
        const uint8_t resolution = m_timers[timer]->m_resolution;
        if( resolution == 0 || resolution > 14 ){
            m_leds[channel]->m_duty = 0;
            return;
        }

        // LEDC duty uses four fractional bits; C3 supports up to 14 whole bits.
        uint32_t duty = (m_eventValue >> 4) & 0x7FFF;
        const uint32_t maxDuty = 1U << resolution;
        if( duty > maxDuty ) duty = maxDuty;
        m_leds[channel]->m_duty = (uint32_t)(1000ULL*duty/maxDuty);
        return;
    }

    if( offset >= C3_LEDC_TIMER_CONF_BASE
     && offset < C3_LEDC_TIMER_CONF_BASE+4*C3_LEDC_TIMER_STRIDE
     && ((offset-C3_LEDC_TIMER_CONF_BASE)%C3_LEDC_TIMER_STRIDE) == 0 ){
        const int timer = (offset-C3_LEDC_TIMER_CONF_BASE)/C3_LEDC_TIMER_STRIDE;
        const uint32_t value = m_eventValue;
        const uint8_t resolution = value & C3_LEDC_TIMER_DUTY_RES_MASK;
        const uint32_t divider = (value & C3_LEDC_TIMER_DIV_MASK) >> 4;
        uint32_t sourceHz = 0;
        // C3 uses the global slow-clock selector. Timer bit 24 is reserved,
        // unlike the timer-specific REF_TICK selector on the original ESP32.
        switch( m_globalConf & 0x3 ){
            case C3_LEDC_SLOW_CLK_APB:     sourceHz = m_frequency ? *m_frequency : 0; break;
            case C3_LEDC_SLOW_CLK_RC_FAST: sourceHz = 17500000U; break;
            case C3_LEDC_SLOW_CLK_XTAL:    sourceHz = 40000000U; break;
            default: break;
        }

        uint64_t frequency = 0;
        if( divider && resolution && resolution <= 14 && sourceHz )
            frequency = (uint64_t)sourceHz*256ULL/(divider*(1ULL << resolution));

        m_timerConf[timer] = value & ~(C3_LEDC_TIMER_RESET | C3_LEDC_TIMER_PARA_UP);
        const uint64_t period = frequency ? 1000000000000ULL/frequency : 0;
        m_timers[timer]->configure( period, resolution,
                                    !!(value & C3_LEDC_TIMER_PARA_UP),
                                    !!(value & C3_LEDC_TIMER_RESET),
                                    !!(value & C3_LEDC_TIMER_PAUSE) );
    }
}

void Esp32C3Led::readRegister()
{
    const uint64_t offset = m_eventAddress-m_memStart;
    uint32_t value = 0;

    if( offset == C3_LEDC_GLOBAL_CONF ) value = m_globalConf;
    else if( offset < C3_LEDC_CHANNEL_CONF0_BASE+6*C3_LEDC_CHANNEL_STRIDE
          && (offset%C3_LEDC_CHANNEL_STRIDE) == 0 ){
        value = m_channelConf0[offset/C3_LEDC_CHANNEL_STRIDE];
    }else if( offset >= C3_LEDC_TIMER_CONF_BASE
           && offset < C3_LEDC_TIMER_CONF_BASE+4*C3_LEDC_TIMER_STRIDE ){
        const uint64_t timerOffset = offset-C3_LEDC_TIMER_CONF_BASE;
        const int timer = timerOffset/C3_LEDC_TIMER_STRIDE;
        if( (timerOffset%C3_LEDC_TIMER_STRIDE) == 0 ) value = m_timerConf[timer];
        else if( (timerOffset%C3_LEDC_TIMER_STRIDE) == 4 )
            value = m_timers[timer]->readCounter() & 0x3FFF;
    }

    m_arena->regData = value;
    m_arena->qemuAction = SIM_READ;
}

IoPin** Esp32C3Led::getPinPtr( int n )
{
    if( n < 0 || n >= 6 ) return nullptr;
    return &m_leds[n]->m_pin;
}

void Esp32C3Led::setDummy( IoPin* pin )
{
    for( int i=0; i<6; ++i ) m_leds[i]->m_pin = pin;
}
