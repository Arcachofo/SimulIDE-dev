/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"
#include "e-element.h"
#include "esp8266pin.h"

class Esp8266IoMux;

class Esp8266Gpio : public QemuModule, public eElement
{
    public:
        Esp8266Gpio( QemuDevice* mcu, QString name,
                     uint64_t memStart, uint64_t memEnd );
        ~Esp8266Gpio();

        void stamp() override;
        void reset() override;
        void voltChanged() override;

        Esp8266Pin* createPin( int number, QString id, QemuDevice* mcu );
        Esp8266Pin* pin( int number ) const;
        Esp8266Pin* dummyPin() const { return m_dummyPin; }

    protected:
        void writeRegister() override;
        void readRegister() override;

    private:
        void setGpioState( uint32_t newState );
        void setGpioDir( uint32_t newEnable );

        static constexpr int PinCount = 17;
        static constexpr int GpioCount = 16; // GPIO0..GPIO15 (GPIO16 is RTC only)
        //static constexpr uint32_t GpioBridgeBase = 0x300;
        static constexpr uint32_t RtcBridgeBase = 0x700;
        static constexpr uint32_t PadCfgBase = 0x28;  // GPIO_PIN0, relative to 0x300
        static constexpr uint64_t PadDriverBit = 1u << 2;

        uint32_t readPort() const;

        void applyRtcGpio();

        Esp8266Pin* m_espPad[PinCount];
        Esp8266Pin* m_dummyPin;

        uint32_t m_gpioState;
        uint32_t m_gpioEnable;
        uint32_t m_rtcOut;
        uint32_t m_rtcEnable;
        uint32_t m_lastInput;
};
