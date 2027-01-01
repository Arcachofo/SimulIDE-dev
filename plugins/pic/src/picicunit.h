/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuicunit.h"

class PicIcUnit : public McuIcUnit
{
    friend class PicCcpUnit;
    friend class Pic18Ccp;

    public:
        PicIcUnit( eMcu* mcu, QString name );
        virtual ~PicIcUnit();

        virtual void configure( uint8_t CCPxM ) override;

        void seticRegL( uint8_t* icRegL ) { m_icRegL = icRegL; }
        void seticRegH( uint8_t* icRegH ) { m_icRegH = icRegH; }
};
