/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <vector>

#include "qemumodule.h"

class Esp32Pin;

// ESP32 (classic) SENS SAR ADC1, single-channel one-shot conversion.
// QEMU keeps the register file; this module converts the pin voltage
// when firmware reads SENS_SAR_MEAS_START1 and honors SENS_SAR_ATTEN1.
class EspAdc : public QemuModule
{
    public:
        EspAdc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~EspAdc() override;

        void reset() override;

        // ADC1 channels 0..7 (GPIO36, 37, 38, 39, 32, 33, 34, 35)
        void setPins( const std::vector<Esp32Pin*>& pins );

    private:
        void readRegister() override;
        void writeRegister() override;

        uint32_t sampleChannel();

        std::vector<Esp32Pin*> m_adcPin; // ADC1 pins indexed by channel
        int      m_channel; // Selected channel, -1 if none
        uint32_t m_atten;   // SENS_SAR_ATTEN1 value, 2 bits per channel
};
