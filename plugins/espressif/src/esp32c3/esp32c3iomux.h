/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"

class Esp32C3Gpio;

class Esp32C3IoMux : public QemuModule
{
    public:
        Esp32C3IoMux( QemuDevice* mcu, QString name, Esp32C3Gpio* gpio,
                      uint64_t memStart, uint64_t memEnd );
        ~Esp32C3IoMux();

        void reset() override;

    private:
        void writeRegister() override;
        void readRegister() override;

        Esp32C3Gpio* m_gpio;
        uint32_t m_registers[22];
};
