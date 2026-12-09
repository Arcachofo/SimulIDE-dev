/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"

class Esp8266Gpio;

// ESP8266 IO_MUX pad control registers (PERIPHS_IO_MUX_*_U).
// The QEMU side forwards writes to 0x800+offset; see esp8266_iomux.c.
// Each register is forwarded to the Esp8266Pin of its pad.
class Esp8266IoMux : public QemuModule
{
    public:
        Esp8266IoMux( QemuDevice* mcu, QString name, uint64_t memStart, uint64_t memEnd );
        ~Esp8266IoMux();

        void reset() override;

        void setGpio( Esp8266Gpio* gpio ) { m_gpio = gpio; }

        static constexpr int PinCount = 16;

    protected:
        void writeRegister() override;

    private:
        int pinForOffset( uint64_t offset ) const;
        void applyPad( int gpio, uint32_t value );

        Esp8266Gpio* m_gpio;
};
