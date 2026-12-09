/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "esp32s3iomux.h"
#include "esp32s3gpio.h"

#define ESP32S3_IOMUX_BASE 0x00009000
#define ESP32S3_GPIO_LAST  48

Esp32S3IoMux::Esp32S3IoMux( QemuDevice* mcu, QString name, Esp32S3Gpio* gpio,
                            uint64_t memStart, uint64_t memEnd )
              : QemuModule( mcu, name, 0, nullptr, memStart, memEnd )
              , m_gpio( gpio )
{
    reset();
}

Esp32S3IoMux::~Esp32S3IoMux() {}

void Esp32S3IoMux::reset()
{
    for( int pin=0; pin<=ESP32S3_GPIO_LAST; ++pin )
    {
        m_registers[pin] = 0;
        m_gpio->writeIoMuxReg( pin, 0 );
    }
}

int Esp32S3IoMux::getMuxGpio( uint64_t offset )
{
    if( offset < 0x04 || offset > 0xC4 || (offset & 3) ) return -1;

    int pin = (offset - 0x04)/4;
    if( pin >= 22 && pin <= 25 ) return -1;
    return pin;
}

void Esp32S3IoMux::writeRegister()
{
    int pin = getMuxGpio( m_eventAddress - ESP32S3_IOMUX_BASE );
    if( pin < 0 ) return;

    m_registers[pin] = m_eventValue;
    m_gpio->writeIoMuxReg( pin, m_eventValue );
}

void Esp32S3IoMux::readRegister()
{
    int pin = getMuxGpio( m_eventAddress - ESP32S3_IOMUX_BASE );
    m_arena->regData = (pin >= 0) ? m_registers[pin] : 0;
    m_arena->qemuAction = SIM_READ;
}
