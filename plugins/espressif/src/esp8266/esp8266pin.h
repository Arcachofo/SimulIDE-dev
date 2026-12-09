/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "iopin.h"
#include "esp32/esp32pin.h" // funcPin

// One ESP8266 pad (GPIO0..GPIO16).
//
// The pad can be controlled by two sides:
//  - GPIO peripheral registers (GPIO_OUT, GPIO_ENABLE): setPortState(), setPortDir().
//  - A peripheral routed by IO_MUX (UART0, ...): setOutState(), scheduleState().
// IO_MUX FUNC decides which side drives the pad. GPIO is selected when FUNC
// equals the pad's GPIO function index (0 or 3, depending on the pad).
class Esp8266Pin : public IoPin
{
    public:
        Esp8266Pin( int i, QString id, QemuDevice* mcu, IoPin* dummyPin );
        ~Esp8266Pin();

        void stamp() override;
        void updateStep() override;

        void setOutState( bool high ) override;
        void scheduleState( bool high, uint64_t time ) override;

        // GPIO peripheral side
        void setPortState( bool high );
        void setPortDir( bool output );
        void setOpenDrain( bool od ); // GPIO_PIN PAD_DRIVER bit (open-drain output)

        // IO_MUX side
        void initIoMuxReg( uint32_t value );
        void writeIoMuxReg( uint32_t value );
        void setIoMuxFuncs( QList<funcPin> functions );
        void selectIoMuxFunc( uint8_t func );

        int  ioMuxFunc() const { return m_iomuxIndex; }
        bool gpioSelected() const;

    protected:
        void paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w ) override;

    private:
        void setPinState( bool high );
        void applyGpioConfig();
        void cfgPullup( bool on );

        static constexpr int IoMuxFuncCount = 8;
        static constexpr int NoGpioFunc = -1;

        QString m_pinLabel;
        double m_pullResist;

        IoPin* m_dummyPin;
        funcPin m_iomuxFuncs[IoMuxFuncCount];
        int m_gpioFunc;
        int m_iomuxIndex;

        bool m_pullUp;
        bool m_iomuxOe; // IO_MUX OE bit, stored only (not used for direction)
        bool m_portOut;
        bool m_portDir;
        bool m_openDrain;
};
