/***************************************************************************
 *   Copyright (C) 2026 by SimulIDE                                       *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"

class Stm32Pin;

class Stm32Dac : public QemuModule
{
    public:
        Stm32Dac( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~Stm32Dac() override;

        void reset() override;
        void setPins( Stm32Pin* channel1Pin, Stm32Pin* channel2Pin );

    protected:
        void writeRegister() override;

    private:
        Stm32Pin* m_outputPins[2];
};
