/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemuspi.h"

class Esp32S3Spi : public QemuSpi
{
    public:
        Esp32S3Spi( QemuDevice* mcu, QString name, int n, uint32_t* clk,
                    uint64_t memStart, uint64_t memEnd );
        void connected( bool c ) override;
        void endTransaction() override;

    private:
        void writeRegister() override;
        void readRegister() override;
};
