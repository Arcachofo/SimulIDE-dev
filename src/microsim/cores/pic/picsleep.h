/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcusleep.h"

class PicSleep : public McuSleep
{
    public:
        PicSleep( eMcu* mcu, QString name );
        ~PicSleep();
};
