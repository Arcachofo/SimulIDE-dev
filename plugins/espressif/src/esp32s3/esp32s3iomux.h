/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"

class Esp32S3Gpio;

class Esp32S3IoMux : public QemuModule
{
    public:
        Esp32S3IoMux( QemuDevice* mcu, QString name, Esp32S3Gpio* gpio,
                      uint64_t memStart, uint64_t memEnd );
        ~Esp32S3IoMux();

        void reset() override;

    private:
        void writeRegister() override;
        void readRegister() override;

        static int getMuxGpio( uint64_t offset );

        Esp32S3Gpio* m_gpio;
        uint32_t m_registers[49];
};
