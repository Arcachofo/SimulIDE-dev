/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "esp32gpio.h"

class Esp32C3Gpio : public Esp32Gpio
{
    friend class Esp32C3;

    public:
        Esp32C3Gpio( QemuDevice* mcu, QString name, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~Esp32C3Gpio();

        //void reset() override;

    protected:
        void writeRegister() override;
        void readRegister() override;

        uint32_t readPort();

        void createIoMux() override;
};
