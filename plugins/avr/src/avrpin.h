/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcupin.h"

class Component;
class McuPort;
class eMcu;

class AvrPin : public McuPin
{
    friend class McuPort;

    public:
        AvrPin( McuPort* port, int i, QString id , Component* mcu );
        ~AvrPin();

        virtual void setPortState( bool state ) override;
        virtual void ConfExtInt( uint8_t bits ) override;
        virtual void stamp() override;
        virtual void setResetPullup( bool on ) override;

    protected:
        bool m_rstPu;   // Reset pull-up active (pin is used as Reset, not I/O)
        bool m_gpioPu;  // I/O pull-up requested by PORT register bit

};
