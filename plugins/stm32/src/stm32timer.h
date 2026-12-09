/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemutimer.h"

class Stm32OcUnit;
class Stm32Pin;

class Stm32Timer : public QemuTimer //, public McuTimer
{
    friend class Stm32;

    public:
        Stm32Timer( QemuDevice* mcu, QString name, int n, uint32_t* clk=nullptr, uint64_t memStart=0, uint64_t memEnd=0 );
        ~Stm32Timer();

        void reset();

        void setOcPins( Stm32Pin* oc0Pin, Stm32Pin* oc1Pin, Stm32Pin* oc2Pin, Stm32Pin* oc3Pin );

    private:
        void writeRegister() override;

        Stm32OcUnit* m_channel[4];
};
