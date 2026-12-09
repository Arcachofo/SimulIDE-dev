/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "stm32dac.h"
#include "stm32pin.h"


#define DAC_OUTPUT_VOLTAGE_MASK  0xFFFFFFFF
#define SIM_STM32_DAC_OUTPUT_ENABLED (1ULL << 32)

Stm32Dac::Stm32Dac( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
        : QemuModule( mcu, name, n, clk, memStart, memEnd )
        , m_outputPins{ nullptr, nullptr }
{}

Stm32Dac::~Stm32Dac(){}

void Stm32Dac::reset()
{
    //for( Stm32Pin* pin : m_outputPins )
    //    if( pin ) pin->setPinMode( input );
}

void Stm32Dac::setPins( Stm32Pin* channel1Pin, Stm32Pin* channel2Pin )
{
    m_outputPins[0] = channel1Pin;
    m_outputPins[1] = channel2Pin;
}

void Stm32Dac::writeRegister()
{
    // Private shared-arena writes used to publish STM32F1 DAC output voltages.
    // Address + channel index (0/1); regData bit 32 is enabled and bits 0..31 are mV.
    const uint64_t channel = m_eventAddress - m_memStart;

    //qDebug() << "Stm32Dac::writeRegister ch" << channel;
    if( channel >= 2 ) return;

    Stm32Pin* pin = m_outputPins[channel];
    if( !pin ) return;

    if( m_eventValue & SIM_STM32_DAC_OUTPUT_ENABLED )
    {
        // Give the DAC a finite output impedance while it drives the circuit.
        pin->setPinMode( output );
        const uint32_t millivolts = m_eventValue & DAC_OUTPUT_VOLTAGE_MASK;
        pin->setVoltage( millivolts / 1000.0 );
    }
    /// else
    /// {
    ///     // With the DAC channel disabled, return the pin to its input state.
    ///     pin->setPinMode( input );
    /// }
}
