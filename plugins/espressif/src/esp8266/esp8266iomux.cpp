/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>

#include "esp8266iomux.h"
#include "esp8266gpio.h"
#include "esp8266pin.h"

// Bridged IO_MUX window (QEMU forwards PERIPHS_IO_MUX_*_U at 0x800+offset).
#define IOMUX_BRIDGE_BASE 0x800

// Reset values indexed by GPIO number. Source: esp8266js iomux.ts, with
// GPIO1 (U0TXD) set to WPU (0x80) per the NONOS SDK, which disables the pad
// pull-up before selecting UART0 TX (driver_lib/driver/uart.c:70).
static const uint32_t s_resetValues[Esp8266IoMux::PinCount] = {
    0x80, // GPIO0  PERIPHS_IO_MUX_GPIO0_U
    0x80, // GPIO1  PERIPHS_IO_MUX_U0TXD_U (changed from JS 0x00)
    0xa0, // GPIO2  PERIPHS_IO_MUX_GPIO2_U
    0x80, // GPIO3  PERIPHS_IO_MUX_U0RXD_U
    0x00, // GPIO4  PERIPHS_IO_MUX_GPIO4_U
    0x00, // GPIO5  PERIPHS_IO_MUX_GPIO5_U
    0x10, // GPIO6  PERIPHS_IO_MUX_SD_CLK_U
    0x10, // GPIO7  PERIPHS_IO_MUX_SD_DATA0_U
    0x10, // GPIO8  PERIPHS_IO_MUX_SD_DATA1_U
    0x10, // GPIO9  PERIPHS_IO_MUX_SD_DATA2_U
    0x10, // GPIO10 PERIPHS_IO_MUX_SD_DATA3_U
    0x10, // GPIO11 PERIPHS_IO_MUX_SD_CMD_U
    0x80, // GPIO12 PERIPHS_IO_MUX_MTDI_U
    0x80, // GPIO13 PERIPHS_IO_MUX_MTCK_U
    0x80, // GPIO14 PERIPHS_IO_MUX_MTMS_U
    0x80, // GPIO15 PERIPHS_IO_MUX_MTDO_U
};

Esp8266IoMux::Esp8266IoMux( QemuDevice* mcu, QString name, uint64_t memStart, uint64_t memEnd )
            : QemuModule( mcu, name, 0, nullptr, memStart, memEnd )
{
    m_gpio = nullptr;
}

Esp8266IoMux::~Esp8266IoMux() {}

void Esp8266IoMux::reset()
{
    QemuModule::reset();
    for( int i=0; i<PinCount; ++i ) applyPad( i, s_resetValues[i] );
}

int Esp8266IoMux::pinForOffset( uint64_t offset ) const
{
    switch( offset )
    {
        case 0x04: return 12; // MTDI
        case 0x08: return 13; // MTCK
        case 0x0c: return 14; // MTMS
        case 0x10: return 15; // MTDO
        case 0x14: return 3;  // U0RXD
        case 0x18: return 1;  // U0TXD
        case 0x1c: return 6;  // SD_CLK
        case 0x20: return 7;  // SD_DATA0
        case 0x24: return 8;  // SD_DATA1
        case 0x28: return 9;  // SD_DATA2
        case 0x2c: return 10; // SD_DATA3
        case 0x30: return 11; // SD_CMD
        case 0x34: return 0;  // GPIO0
        case 0x38: return 2;  // GPIO2
        case 0x3c: return 4;  // GPIO4
        case 0x40: return 5;  // GPIO5
        default:   return -1;
    }
}

void Esp8266IoMux::applyPad( int gpio, uint32_t value )
{
    if( !m_gpio ) return;
    Esp8266Pin* pad = m_gpio->pin( gpio );
    if( !pad ) return;
    if( m_device->launched() ) pad->writeIoMuxReg( value );
    else                       pad->initIoMuxReg( value );
}

void Esp8266IoMux::writeRegister()
{
    uint64_t offset = m_eventAddress - IOMUX_BRIDGE_BASE;
    int gpio = pinForOffset( offset );
    if( gpio < 0 ) return;

    applyPad( gpio, m_eventValue );
}
