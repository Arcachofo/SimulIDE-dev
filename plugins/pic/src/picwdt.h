/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuwdt.h"

class PicWdt : public McuWdt
{
    public:
        PicWdt( eMcu* mcu, QString name );
        ~PicWdt();

        static PicWdt* createWdt( eMcu* mcu, QString name, int type );

        virtual void initialize() override;
        virtual void runEvent() override;

        virtual void reset() override;

        virtual void sleep( int mode ) override;

 static void mcuReset( eMcu* mcu ); // Reset from inside the chip: RAM and EEPROM keep their values

    protected:
        void wdtReset();

        bool m_wdtSoft;
};

class PicWdt00 : public PicWdt
{
    public:
        PicWdt00( eMcu* mcu, QString name );
        ~PicWdt00();

        void setup() override;

        void configureA( uint8_t newOPTION ) override;

    private:
        regBits_t m_PS;
        regBits_t m_PSA;
};

class PicWdt01 : public PicWdt
{
    public:
        PicWdt01( eMcu* mcu, QString name );
        ~PicWdt01();

        virtual void setup() override;

        void configureA( uint8_t newWDTCON ) override;

    private:
        regBits_t m_SWDTEN;
        regBits_t m_WDTPS;
};

class PicWdt18 : public PicWdt // Postscaler in CONFIG2H
{
    public:
        PicWdt18( eMcu* mcu, QString name );
        ~PicWdt18();

        virtual void setup() override;
        virtual void initialize() override;

        void configureA( uint8_t newWDTCON ) override;

        void setPostscaler( uint8_t ps ) { m_postscaler = ps & 0x0F; }

    private:
        uint8_t m_postscaler;

        regBits_t m_SWDTEN;
};
