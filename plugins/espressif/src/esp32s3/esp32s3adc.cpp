/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <cmath>
#include <cstdint>

#include "esp32s3adc.h"
#include "esp32pin.h"

namespace {
// Register offsets from the IO window base (0x60000000), i.e. the same
// addresses QEMU forwards. SENS base is 0x60008800 (sens_reg.h).
constexpr uint64_t SENS_SAR_MEAS1_CTRL2_ADDR = 0x8800 + 0x0C;
constexpr uint64_t SENS_SAR_ATTEN1_ADDR      = 0x8800 + 0x14;
constexpr uint64_t SENS_SAR_MEAS2_CTRL2_ADDR = 0x8800 + 0x30;
constexpr uint64_t SENS_SAR_ATTEN2_ADDR      = 0x8800 + 0x38;

// SENS_SAR_MEAS1_CTRL2 fields
constexpr uint32_t SENS_MEAS1_START_SAR = 1u << 17;
constexpr uint32_t SENS_MEAS1_DONE_SAR  = 1u << 16;
constexpr uint32_t SENS_MEAS1_DATA_MASK = 0xFFFF;
constexpr uint32_t SENS_MEAS1_RESULT_MASK = SENS_MEAS1_DONE_SAR | SENS_MEAS1_DATA_MASK;
constexpr int      SENS_SAR1_EN_PAD_SHIFT = 19;
constexpr uint32_t SENS_SAR1_EN_PAD_MASK  = 0xFFF;   // bits 30:19

constexpr int    ADC_CHANNELS    = 10;   // ADC1 CH0..CH9 (GPIO1..GPIO10)
constexpr int    ADC_RESOLUTION_MAX = 4095; // 12 bits

// Full-scale input (mV) per attenuation setting: ATTEN0..ATTEN3.
// ATTEN0..2 from the ESP32-S3 ADC reference (0-850, 0-1100, 0-1600 mV).
// ATTEN3 is not in that reference: 2900 mV is an unverified placeholder.
constexpr double ADC_FULL_SCALE_MV[4] = { 850.0, 1100.0, 1600.0, 2900.0 };
}

EspS3Adc::EspS3Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
         : QemuModule( mcu, name, n, clk, memStart, memEnd )
{
    m_atten  = 0xFFFFFFFF; // hardware reset value: 12 dB on every pad
    m_atten2 = 0xFFFFFFFF;
}

EspS3Adc::~EspS3Adc(){}

void EspS3Adc::reset()
{
    m_atten  = 0xFFFFFFFF;
    m_atten2 = 0xFFFFFFFF;
}

void EspS3Adc::setPins( const std::vector<Esp32Pin*>& pins )
{
    m_adcPin = pins;
}

void EspS3Adc::writeRegister()
{
    uint64_t address = m_eventAddress;

    if( address == SENS_SAR_ATTEN1_ADDR )
    {
        m_atten = static_cast<uint32_t>( m_eventValue );
        QemuModule::writeRegister();
        return;
    }
    if( address == SENS_SAR_ATTEN2_ADDR )
    {
        m_atten2 = static_cast<uint32_t>( m_eventValue );
        QemuModule::writeRegister();
        return;
    }
    if( address == SENS_SAR_MEAS1_CTRL2_ADDR || address == SENS_SAR_MEAS2_CTRL2_ADDR )
    {
        completeConversion( address, static_cast<uint32_t>( m_eventValue ),
                            address == SENS_SAR_MEAS2_CTRL2_ADDR );
        return;
    }

    QemuModule::writeRegister();
}

// Store a CTRL2 write. DONE and DATA are read-only, so they keep their
// previous value unless a conversion is started (START bit set).
// The conversion always completes: DONE is set even when no pad is selected,
// because ESP-IDF self-calibration starts ADC1 and ADC2 with EN_PAD = 0 and
// polls DONE. DATA is 0 in that case, and always 0 for ADC2.
void EspS3Adc::completeConversion( uint64_t address, uint32_t value, bool adc2 )
{
    uint32_t stored = ( value & ~SENS_MEAS1_RESULT_MASK )
                    | ( (*m_ioMem)[address] & SENS_MEAS1_RESULT_MASK );

    if( value & SENS_MEAS1_START_SAR )
    {
        // One-hot pad bitmap; pick the lowest bit if several are set.
        uint32_t enPad = ( value >> SENS_SAR1_EN_PAD_SHIFT ) & SENS_SAR1_EN_PAD_MASK;
        int channel = -1;
        for( int ch=0; ch<ADC_CHANNELS; ++ch )
        {
            if( enPad & ( 1u << ch ) ) { channel = ch; break; }
        }

        uint32_t data = 0;
        if( !adc2 && channel >= 0 )
            data = sampleChannel( channel ) & SENS_MEAS1_DATA_MASK;

        stored = ( stored & ~SENS_MEAS1_RESULT_MASK ) | SENS_MEAS1_DONE_SAR | data;
    }

    (*m_ioMem)[address] = stored;
}

uint32_t EspS3Adc::sampleChannel( int channel )
{
    if( channel < 0 || channel >= (int)m_adcPin.size() ) return 0;

    Esp32Pin* pin = m_adcPin[channel];
    if( !pin ) return 0;

    int atten = ( m_atten >> ( 2*channel ) ) & 0x3;
    double fullScale = ADC_FULL_SCALE_MV[atten];

    double voltageMv = pin->getVoltage() * 1000.0;
    uint32_t code = 0;

    if( !std::isfinite( voltageMv ) || voltageMv <= 0 ) code = 0;
    else if( voltageMv >= fullScale ) code = ADC_RESOLUTION_MAX;
    else code = static_cast<uint32_t>( voltageMv * ADC_RESOLUTION_MAX / fullScale + 0.5 );

    return code;
}
