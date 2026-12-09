/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <cmath>
#include <cstdint>

#include "stm32adc.h"
#include "stm32pin.h"

namespace {
constexpr double STM32_ADC_VREF = 3.3;
constexpr uint16_t STM32_ADC_MAX_VALUE = 0x0FFF;
}

Stm32Adc::Stm32Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
        : QemuModule( mcu, name, n, clk, memStart, memEnd )
{}

Stm32Adc::~Stm32Adc(){}

void Stm32Adc::setPins( const std::vector<Stm32Pin*>& pins )
{
    m_adcPin = pins;
}

void Stm32Adc::readRegister()
{
    uint64_t channel = m_eventAddress - m_memStart;
    m_arena->regData = channel < m_adcPin.size()
                     ? sampleChannel( static_cast<uint8_t>( channel ) )
                     : 0;
    m_arena->qemuAction = SIM_READ;
}

uint16_t Stm32Adc::sampleChannel( uint8_t channel )
{
    if( channel >= m_adcPin.size() ) return 0;

    // PA0..PA7 // PB0..PB1 // PC0..PC5

    Stm32Pin* pin = m_adcPin[channel];
    if( !pin ) return 0;

    double voltage = pin->getVoltage();
    if( !std::isfinite( voltage ) || voltage <= 0 ) return 0;
    if( voltage >= STM32_ADC_VREF ) return STM32_ADC_MAX_VALUE;

    return static_cast<uint16_t>( voltage * STM32_ADC_MAX_VALUE / STM32_ADC_VREF + 0.5 );
}
