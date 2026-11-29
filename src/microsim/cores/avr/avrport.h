/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuport.h"


class AvrPort : public McuPort
{
    public:
        AvrPort( eMcu* mcu, QString name );
        ~AvrPort();

        void pinRegChanged( uint8_t newPIN );

    protected:
        virtual McuPin* createPin( int i, QString id , Component* mcu ) override;
};
