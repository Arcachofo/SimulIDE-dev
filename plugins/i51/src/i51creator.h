/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcucreator.h"

class I51Creator : public McuCreator
{
    public:
        I51Creator();
        ~I51Creator();

        Cpu8bits* createCore( eMcu* eMcu ) override;

        Interrupt* newInterrupt( QString name, uint16_t vector ) override;
        void watchIntFlag( Interrupt* iv, QString flag ) override;

        McuPort*  newMcuPort( QString name ) override;
        McuTimer* newTimer( QString name, int type ) override;
        McuUsart* newUsart( QString name, int number ) override;
};
