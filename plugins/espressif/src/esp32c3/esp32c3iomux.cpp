/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32c3iomux.h"
#include "esp32c3gpio.h"

Esp32C3IoMux::Esp32C3IoMux( QemuDevice* mcu, QString name, Esp32C3Gpio* gpio,
                            uint64_t memStart, uint64_t memEnd )
              : QemuModule( mcu, name, 0, nullptr, memStart, memEnd )
              , m_gpio( gpio )
{
    reset();
}

Esp32C3IoMux::~Esp32C3IoMux() {}

void Esp32C3IoMux::reset()
{
    for( int i=0; i<22; ++i )
    {
        m_registers[i] = 0;
        m_gpio->writeIoMuxReg( i, 0 );
    }
}

void Esp32C3IoMux::writeRegister()
{
    int pin = (m_eventAddress - m_memStart)/4;
    if( pin < 0 || pin >= 22 ) return;

    m_registers[pin] = m_eventValue;
    m_gpio->writeIoMuxReg( pin, m_eventValue );
}

void Esp32C3IoMux::readRegister()
{
    int pin = (m_eventAddress - m_memStart)/4;
    m_arena->regData = (pin >= 0 && pin < 22) ? m_registers[pin] : 0;
    m_arena->qemuAction = SIM_READ;
}
