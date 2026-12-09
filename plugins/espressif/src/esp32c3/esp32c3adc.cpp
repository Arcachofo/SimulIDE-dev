/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <cmath>
#include <cstdint>

#include "esp32c3adc.h"
#include "esp32pin.h"

namespace {
// APB_SARADC register offsets from the IO window base (0x60000000).
// APB_SARADC base is 0x60040000 (apb_saradc_reg.h).
constexpr uint64_t APB_SARADC_ONETIME_SAMPLE_ADDR = 0x40000 + 0x020;
constexpr uint64_t APB_SARADC_1_DATA_STATUS_ADDR  = 0x40000 + 0x02C;
constexpr uint64_t APB_SARADC_INT_RAW_ADDR        = 0x40000 + 0x044;
constexpr uint64_t APB_SARADC_INT_ST_ADDR         = 0x40000 + 0x048;
constexpr uint64_t APB_SARADC_INT_CLR_ADDR        = 0x40000 + 0x04C;

// ONETIME_SAMPLE fields
constexpr uint32_t ONETIME_ADC1_SAMPLE = 1u << 31;
constexpr uint32_t ONETIME_START       = 1u << 29;
constexpr int      ONETIME_CHANNEL_SHIFT = 25;   // bits 28:25
constexpr int      ONETIME_ATTEN_SHIFT   = 23;   // bits 24:23

// INT_RAW / INT_ST / INT_CLR bit for ADC1 one-time done
constexpr uint32_t ADC1_DONE_INT = 1u << 31;

constexpr uint32_t ADC1_DATA_MASK = 0xFFF;       // 12-bit result
constexpr int      ADC_RESOLUTION_MAX = 4095;
constexpr int      ADC_CHANNELS = 5;             // ADC1 CH0..CH4 (GPIO0..GPIO4)

// TRM 34.2.3.2: Vdata = Vref / k * data / 4095, Vref = 1100 mV.
// k = 100%, 75%, 50%, 25% for ATTEN 0..3 (0, 2.5, 6, 12 dB).
constexpr double ADC_VREF_MV = 1100.0;
constexpr double ADC_ATTEN_K[4] = { 1.0, 0.75, 0.5, 0.25 };
}

Esp32C3Adc::Esp32C3Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
           : QemuModule( mcu, name, n, clk, memStart, memEnd )
{
}

Esp32C3Adc::~Esp32C3Adc(){}

void Esp32C3Adc::reset()
{
}

void Esp32C3Adc::setPins( const std::vector<Esp32Pin*>& pins )
{
    m_adcPin = pins;
}

void Esp32C3Adc::writeRegister()
{
    uint64_t address = m_eventAddress;

    if( address == APB_SARADC_ONETIME_SAMPLE_ADDR )
    {
        completeConversion( static_cast<uint32_t>( m_eventValue ) );
        return;
    }
    if( address == APB_SARADC_INT_CLR_ADDR )
    {
        // Write-1-to-clear: the register itself holds no state
        uint32_t clr = static_cast<uint32_t>( m_eventValue );
        (*m_ioMem)[APB_SARADC_INT_RAW_ADDR] &= ~clr;
        (*m_ioMem)[APB_SARADC_INT_ST_ADDR]  &= ~clr;
        return;
    }

    QemuModule::writeRegister();
}

// Store a ONETIME_SAMPLE write. The conversion is triggered on a rising edge of
// ONETIME_START, so read-modify-write accesses that keep START set do not restart it.
void Esp32C3Adc::completeConversion( uint32_t value )
{
    uint32_t previous = static_cast<uint32_t>( (*m_ioMem)[APB_SARADC_ONETIME_SAMPLE_ADDR] );
    (*m_ioMem)[APB_SARADC_ONETIME_SAMPLE_ADDR] = value;

    bool startRising = ( value & ONETIME_START ) && !( previous & ONETIME_START );
    if( !startRising || !( value & ONETIME_ADC1_SAMPLE ) ) return;

    int channel = ( value >> ONETIME_CHANNEL_SHIFT ) & 0xF;
    int atten   = ( value >> ONETIME_ATTEN_SHIFT ) & 0x3;

    // Conversion completes immediately in the model; DONE is always set so
    // firmware polling INT_RAW never stalls, even for an unconnected channel.
    uint32_t data = sampleChannel( channel, atten ) & ADC1_DATA_MASK;

    (*m_ioMem)[APB_SARADC_1_DATA_STATUS_ADDR] = data;
    (*m_ioMem)[APB_SARADC_INT_RAW_ADDR] |= ADC1_DONE_INT;
    (*m_ioMem)[APB_SARADC_INT_ST_ADDR]  |= ADC1_DONE_INT;
}

uint32_t Esp32C3Adc::sampleChannel( int channel, int atten )
{
    if( channel < 0 || channel >= ADC_CHANNELS || channel >= (int)m_adcPin.size() ) return 0;

    Esp32Pin* pin = m_adcPin[channel];
    if( !pin ) return 0;

    double fullScaleMv = ADC_VREF_MV / ADC_ATTEN_K[atten & 0x3];
    double voltageMv = pin->getVoltage() * 1000.0;

    if( !std::isfinite( voltageMv ) || voltageMv <= 0 ) return 0;
    if( voltageMv >= fullScaleMv ) return ADC_RESOLUTION_MAX;

    return static_cast<uint32_t>( voltageMv * ADC_RESOLUTION_MAX / fullScaleMv + 0.5 );
}
