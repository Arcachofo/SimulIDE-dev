/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "esp32pin.h"
#include "qemumodule.h"
#include "e-element.h"

class Esp32Gpio : public QemuModule, public eElement
{
    friend class Esp32;

    public:
        Esp32Gpio( QemuDevice* mcu, QString name, int n, uint32_t* clk=nullptr, uint64_t memStart=0, uint64_t memEnd=0 );
        ~Esp32Gpio();

        void reset() override;

        uint32_t readPort( int in );

        uint32_t strapMode();

        void writeIoMuxReg( uint8_t pin, uint16_t value );

        //Esp32Pin* getPin( int i ) { return m_espPad[i]; }
        //uint size(){ return m_pins.size(); }

    protected:
        static constexpr int Esp32GpioPadCount = 54;

        virtual void writeRegister() override;
        virtual void readRegister()  override;

        Esp32Pin* createPin( int i, QString id , QemuDevice* mcu );

        virtual void createIoMux();

        //void cofigPort( uint32_t config, uint8_t shift );
        //void setPortState( uint16_t state );
        void matrixInChanged( int func );
        void matrixOutChanged( int pin );
        void setGpioState( uint32_t newState );
        void setGpioDir( uint32_t newEnable );
        void setGpioState1( uint32_t newState );  // GPIO_OUT1_REG: pads 32-39
        void setGpioDir1( uint32_t newEnable );   // GPIO_ENABLE1_REG: pads 32-39
        void clearStatus( int i );

        int m_pinCount;
        int IoMuxFunctionCount = 8;
        uint32_t m_pinMask = (1u << m_pinCount) - 1;

        Esp32Pin* m_espPad[Esp32GpioPadCount];
        Esp32Pin* m_dummyPin;

        uint16_t m_pinState;

        uint32_t m_gpioState;
        uint32_t m_gpioEnable;
        uint32_t m_gpioState1;   // Second bank: pads 32-39 (bit n = pad 32+n)
        uint32_t m_gpioEnable1;
        uint32_t m_strapMode;
        uint32_t m_gpioStatus[2];

        funcPin m_matrixIn[256];  // Matrix created in Esp32::createMatrix()
        funcPin m_matrixOut[256]; // Matrix created in Esp32::createMatrix()
};
