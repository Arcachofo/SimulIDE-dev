/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "esp32gpio.h"

class Esp32S3;

class Esp32S3Gpio : public Esp32Gpio
{
    friend class Esp32S3;

    public:
        Esp32S3Gpio( QemuDevice* mcu, QString name, uint32_t* clk,
                     uint64_t memStart, uint64_t memEnd );
        ~Esp32S3Gpio();

        void reset() override;

    protected:
        void writeRegister() override;
        void readRegister() override;
        void createIoMux() override;

    private:
        uint32_t readGpioBank( int bank ) const;
        void setGpioState1( uint32_t newState );
        void setGpioDir1( uint32_t newEnable );
        void matrixInChangedS3( int func );
        void matrixOutChangedS3( int pin );

        uint32_t m_gpioState1 = 0;
        uint32_t m_gpioEnable1 = 0;
};
