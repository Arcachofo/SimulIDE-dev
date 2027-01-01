/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcueeprom.h"

class PicEeprom : public McuEeprom
{
        friend class McuCreator;

    public:
        PicEeprom( eMcu* mcu, QString name );
        ~PicEeprom();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void runEvent() override;

        virtual void configureA( uint8_t newEECON1 ) override;
        virtual void configureB( uint8_t newEECON2 ) override;

    protected:
        uint64_t m_nextCycle;
        bool m_writeEnable;

        uint8_t m_wrMask;

        regBits_t m_EEPGD;
        regBits_t m_WRERR;
        regBits_t m_WREN;
        regBits_t m_WR;
        regBits_t m_RD;
};

class PicEeprom18 : public PicEeprom // Also erases and writes program memory
{
    public:
        PicEeprom18( eMcu* mcu, QString name );
        ~PicEeprom18();

        virtual void setup() override;
        virtual void configureA( uint8_t newEECON1 ) override;

    private:
        regBits_t m_CFGS;
        regBits_t m_FREE;
};
