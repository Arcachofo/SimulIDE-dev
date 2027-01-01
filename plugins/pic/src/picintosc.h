/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QList>

#include "mcuintosc.h"

class PicClocked // Module with times calculated from the clock of the MCU
{
    public:
        virtual void clockChanged()=0;
};

class PicIntOsc : public McuIntOsc
{
    public:
        PicIntOsc( eMcu* mcu, QString name );
        ~PicIntOsc();

        virtual void stamp() override;

        virtual void setPin( int n, McuPin* p ) override;

 static PicIntOsc* createIntOsc( eMcu* mcu, QString name, QString type );

 static void addClocked( eMcu* mcu, PicClocked* module ); // Call clockChanged() if clock changes

    protected:
        void setClock( double freq );

        bool m_cfgWordCtrl;

        QList<PicClocked*> m_clocked;
};

class PicIntOsc00 : public PicIntOsc
{
    public:
        PicIntOsc00( eMcu* mcu, QString name );
        ~PicIntOsc00();

        virtual void setup() override;

        virtual void configureA( uint8_t newOSCCON ) override;

        virtual bool freqChanged() override;

    protected:
        regBits_t m_SCS;
        regBits_t m_IRCF;
};

class PicIntOsc01 : public PicIntOsc
{
    public:
        PicIntOsc01( eMcu* mcu, QString name );
        ~PicIntOsc01();

        virtual void setup() override;

        virtual void configureA( uint8_t newOSCCON ) override;

        virtual bool freqChanged() override;

    protected:
        regBits_t m_OSCF;
};

class PicIntOsc02 : public PicIntOsc
{
    public:
        PicIntOsc02( eMcu* mcu, QString name );
        ~PicIntOsc02();

        virtual void setup() override;

        virtual void configureA( uint8_t newOSCCON ) override;

        virtual bool freqChanged() override;

    protected:
        regBits_t m_SCS;
        regBits_t m_IRCF;
        regBits_t m_SPLLEN;
};

class PicIntOsc03 : public PicIntOsc
{
    public:
        PicIntOsc03( eMcu* mcu, QString name );
        ~PicIntOsc03();

        virtual void initialize() override;

    protected:
};

class PicIntOsc04 : public PicIntOsc
{
    public:
        PicIntOsc04( eMcu* mcu, QString name );
        ~PicIntOsc04();

        virtual void initialize() override;

    protected:
};

class PicIntOsc18 : public PicIntOsc // PIC18F: PLL and 3 clock sources
{
    public:
        PicIntOsc18( eMcu* mcu, QString name );
        ~PicIntOsc18();

        virtual void setup() override;

        virtual void configureA( uint8_t newOSCCON ) override;
        virtual void configureB( uint8_t newOSCTUNE ) override;

        void readOSCCON( uint8_t val );

        virtual bool freqChanged() override;

    protected:
        uint8_t m_ircf;
        uint8_t m_scs;
        bool m_pllen;
        bool m_intsrc;

        regBits_t m_SCS;
        regBits_t m_IRCF;
        regBits_t m_IOFS;
        regBits_t m_OSTS;
        regBits_t m_PLLEN;
        regBits_t m_INTSRC;
        regBits_t m_T1OSCEN;
};
