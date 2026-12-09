/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <vector>

#include "qemumodule.h"

class Esp32Pin;

// ESP32-S3 SENS SAR ADC, oneshot mode.
// QEMU forwards SENS_SAR_MEAS1_CTRL2 / ATTEN1 and SENS_SAR_MEAS2_CTRL2 / ATTEN2
// writes here. ADC2 pads are not wired, so ADC2 conversions complete with DATA 0.
// A START write samples the selected pin and stores DONE + DATA in the
// register image, which is returned on the next read.
class EspS3Adc : public QemuModule
{
    public:
        EspS3Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~EspS3Adc() override;

        void reset() override;

        // ADC1 channels 0..9 (GPIO1..GPIO10)
        void setPins( const std::vector<Esp32Pin*>& pins );

    private:
        void writeRegister() override;

        uint32_t sampleChannel( int channel );
        void completeConversion( uint64_t address, uint32_t value, bool adc2 );

        std::vector<Esp32Pin*> m_adcPin; // ADC1 pins indexed by channel
        uint32_t m_atten;                // SENS_SAR_ATTEN1, 2 bits per channel
        uint32_t m_atten2;               // SENS_SAR_ATTEN2, 2 bits per channel
};
