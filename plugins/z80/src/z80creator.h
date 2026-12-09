/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcucreator.h"

class Z80Creator : public McuCreator
{
    public:
        Z80Creator();
        ~Z80Creator();

        Cpu8bits* createCore( eMcu* eMcu ) override;
};
