/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "e-element.h"

class Stm32Timer;
class Stm32Pin;

class Stm32OcUnit : public eElement // QemuOcUnit
{
    friend class Stm32Timer;

    public:
        explicit Stm32OcUnit( QString name );
        ~Stm32OcUnit();

        void reset();

    private:
        Stm32Pin* m_pin;
};
