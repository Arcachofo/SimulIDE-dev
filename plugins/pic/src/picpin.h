/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcupin.h"

class Component;
class McuPort;
class eMcu;

class PicPin : public McuPin
{
    friend class McuPort;

    public:
        PicPin( McuPort* port, int i, QString id , Component* mcu );
        ~PicPin();

        virtual void ConfExtInt( uint8_t bits ) override;

        virtual void setAnalog( bool an ) override;
        virtual bool getInpState() override { return (m_isAnalog && m_analogZero) ? false : McuPin::getInpState(); }

        void setAnalogZero() { m_analogZero = true; } // Analog pins read 0 (only PIC18 by now)

        bool isHigh() { return !m_isAnalog && getVoltage() > m_inpHighV; } // Doesn't change the input state: pin interrupts need the old one

    private:
        bool m_analogZero;
};
