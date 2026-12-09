/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemuspi.h"

// ESP8266 HSPI: the user-accessible SPI controller (SPI1 in the SDK,
// REG_SPI_BASE(1) = 0x60000100). Its pads are GPIO12 (MISO), GPIO13 (MOSI),
// GPIO14 (CLK) and GPIO15 (CS), selected with IO_MUX function 2.
//
// SPI0 (0x60000200) is the internal flash controller and is not modelled here.
//
// Bridge register window (QEMU writes/reads the same offsets as the
// ESP32-S3/C3 SPI bridges, relative to the window start 0x100):
//   0x18  clock period in ps (full period, SimulIDE uses half of it)
//   0x38  mode: 1 = master, 0 = off
//   0x40  config: bit0 CPOL, bit1 LSB first, bit2 CPHA
//   0x44  chip select level (0 = low, nonzero = high)
//   0x80  write: transfer one byte; read: last received byte
//   0x84  read: 1 while a byte transfer is in progress, 0 when idle
class Esp8266Spi : public QemuSpi
{
    public:
        Esp8266Spi( QemuDevice* mcu, QString name, int n, uint32_t* clk,
                    uint64_t memStart, uint64_t memEnd, IoPin* dummyPin );
        ~Esp8266Spi();

        void reset() override;
        void connected( bool c ) override;
        void StartTransaction() override;
        void endTransaction() override;

    private:
        void writeRegister() override;
        void readRegister() override;
        void applyPinModes();

        IoPin* m_dummyPin; // Placeholder assigned to pads not routed to HSPI
        bool m_busy;       // Byte transfer in progress
};
