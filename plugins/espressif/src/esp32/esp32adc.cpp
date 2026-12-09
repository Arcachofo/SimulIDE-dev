/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <cmath>
#include <cstdint>

#include "esp32adc.h"
#include "esp32pin.h"

namespace {
// SENS register offsets relative to 0x3FF00000
constexpr uint64_t SENS_SAR_ATTEN1_OFFSET      = 0x48834;
constexpr uint64_t SENS_SAR_MEAS_START1_OFFSET = 0x48854;

// Register fields
constexpr uint32_t SENS_MEAS1_DONE   = 1u << 16;
constexpr int      SENS_EN_PAD_SHIFT = 19;
constexpr uint32_t SENS_EN_PAD_MASK  = 0xFFF;   // bits 30:19

constexpr int    ADC_RESOLUTION_MAX = 4095;      // 12 bits
constexpr int    ADC_CHANNELS = 8;               // ADC1 CH0..CH7

// Full-scale input voltage per attenuation setting (0, 2.5, 6, 12 dB)
constexpr double ADC_FULL_SCALE_V[4] = { 0.95, 1.25, 1.75, 2.45 };
}

EspAdc::EspAdc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
      : QemuModule( mcu, name, n, clk, memStart, memEnd )
{
    m_channel = -1;
    m_atten   = 0;
}

EspAdc::~EspAdc(){}

void EspAdc::reset()
{
    m_channel = -1;
    m_atten   = 0;
}

void EspAdc::setPins( const std::vector<Esp32Pin*>& pins )
{
    m_adcPin = pins;
}

void EspAdc::writeRegister()
{
    uint64_t address = m_eventAddress;

    if( address == SENS_SAR_ATTEN1_OFFSET )
    {
        m_atten = static_cast<uint32_t>( m_eventValue );
    }
    else if( address == SENS_SAR_MEAS_START1_OFFSET )
    {
        // SENS_SAR1_EN_PAD: only one bit is set for single-channel reads
        uint32_t enPad = ( static_cast<uint32_t>( m_eventValue ) >> SENS_EN_PAD_SHIFT ) & SENS_EN_PAD_MASK;
        m_channel = -1;
        for( int ch=0; ch<12; ++ch )
        {
            if( enPad & ( 1u << ch ) ) { m_channel = ch; break; }
        }
    }
    QemuModule::writeRegister();
}

void EspAdc::readRegister()
{
    if( m_eventAddress == SENS_SAR_MEAS_START1_OFFSET )
        m_arena->regData = sampleChannel();
    else
        m_arena->regData = (*m_ioMem)[m_eventAddress];

    m_arena->qemuAction = SIM_READ;
}

uint32_t EspAdc::sampleChannel()
{
    // Conversion finishes immediately in the model: DONE is always set
    if( m_channel < 0 || m_channel >= ADC_CHANNELS || m_channel >= (int)m_adcPin.size() )
        return SENS_MEAS1_DONE;

    Esp32Pin* pin = m_adcPin[m_channel];
    if( !pin ) return SENS_MEAS1_DONE;

    int atten = ( m_atten >> ( 2*m_channel ) ) & 0x3;
    double fullScale = ADC_FULL_SCALE_V[atten];

    double voltage = pin->getVoltage();
    uint32_t code = 0;

    if( !std::isfinite( voltage ) || voltage <= 0 ) code = 0;
    else if( voltage >= fullScale ) code = ADC_RESOLUTION_MAX;
    else code = static_cast<uint32_t>( voltage * ADC_RESOLUTION_MAX / fullScale + 0.5 );

    return SENS_MEAS1_DONE | code;
}
