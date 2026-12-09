/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcucreator.h"

class Mcs65Creator : public McuCreator
{
    public:
        Mcs65Creator();
        ~Mcs65Creator();

        Cpu8bits* createCore( eMcu* eMcu ) override;
};
