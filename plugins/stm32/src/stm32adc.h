/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <vector>

#include "qemumodule.h"

class Stm32Pin;

class Stm32Adc : public QemuModule
{
    public:
        Stm32Adc( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~Stm32Adc() override;

        void setPins( const std::vector<Stm32Pin*>& pins );

    private:
        void readRegister() override;
        uint16_t sampleChannel( uint8_t channel );

        std::vector<Stm32Pin*> m_adcPin; // ADC Pins
};
