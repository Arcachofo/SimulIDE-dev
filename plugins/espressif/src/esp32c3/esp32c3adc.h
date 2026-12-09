/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <vector>

#include "qemumodule.h"

class Esp32Pin;

// ESP32-C3 APB_SARADC, SAR ADC1 one-time (software triggered) sampling.
// QEMU forwards the APB_SARADC window (0x60040000) to SimulIDE. A rising edge of
// APB_SARADC_ONETIME_START with APB_SARADC1_ONETIME_SAMPLE set samples the selected
// channel and stores DONE (INT_RAW/INT_ST bit 31) and DATA (12 bits) in the register image.
// ADC2 is not modelled.
class Esp32C3Adc : public QemuModule
{
    public:
        Esp32C3Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~Esp32C3Adc() override;

        void reset() override;

        // ADC1 channels 0..4 (GPIO0..GPIO4)
        void setPins( const std::vector<Esp32Pin*>& pins );

    private:
        void writeRegister() override;

        uint32_t sampleChannel( int channel, int atten );
        void completeConversion( uint32_t value );

        std::vector<Esp32Pin*> m_adcPin; // ADC1 pins indexed by channel
};
