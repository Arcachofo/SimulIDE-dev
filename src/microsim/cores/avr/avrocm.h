/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuocm.h"

class AvrOcm : public McuOcm
{
    friend class McuCreator;

    public:
        AvrOcm( eMcu* mcu, QString name);
        ~AvrOcm();

        virtual void configureA( uint8_t newVal ) override;

    protected:
        virtual void OutputOcm() override;
};
