/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuadc.h"
#include "mcutypes.h"

class eMcu;
class McuPin;
class PicTimer80;
class PicTimer16bit;
//class McuOcUnit;

class PicAdc : public McuAdc
{
    public:
        PicAdc( eMcu* mcu, QString name );
        ~PicAdc();

 static PicAdc* createAdc( eMcu* mcu, QString name, int type );

        virtual void setup() override;
        virtual void initialize() override;

        virtual void configureA( uint8_t newADCON0 ) override;
        //virtual void configureB( uint8_t newADCON1 ) override;
        //virtual void callBack() override { if( !m_converting ) startConversion(); }

        virtual void sleep( int mode ) override;

    protected:
        virtual void endConversion() override;
        void setAdcClock( uint8_t prs );

        uint8_t m_mode;

        regBits_t m_ADON;
        regBits_t m_ADSC;
        regBits_t m_CHS;
        regBits_t m_GODO;

        regBits_t m_ADFM;
};

class PicAdc00 : public PicAdc
{
    public:
        PicAdc00( eMcu* mcu, QString name );
        ~PicAdc00();

        virtual void setup() override;

        virtual void configureB( uint8_t newADCSRB ) override;

    protected:
        virtual void updtVref() override;

        regBits_t m_PCFG;
};

class PicAdc01 : public PicAdc
{
    public:
        PicAdc01( eMcu* mcu, QString name );
        ~PicAdc01();

        virtual void setup() override;

        virtual void configureB( uint8_t newADCSRB ) override;

    protected:
        virtual void updtVref() override;

        regBits_t m_PCFG;
};

class PicAdc02 : public PicAdc
{
    public:
        PicAdc02( eMcu* mcu, QString name );
        ~PicAdc02();

        virtual void setup() override;

        virtual void configureA( uint8_t newADCON0 ) override;

    protected:
        virtual void startConversion() override;
        virtual void specialConv() override;

        regBits_t m_ANS;
};

class PicAdc1 : public PicAdc
{
    public:
        PicAdc1( eMcu* mcu, QString name );
        ~PicAdc1();

        virtual void setup() override;

        virtual void setANSEL( uint8_t newANSEL );
        void updtANSEL();

    protected:
        virtual void updtVref() override;

        uint8_t* m_ANSEL;
        uint8_t* m_ANSELH;

        regBits_t m_VCFG;
};

class PicAdc10 : public PicAdc1
{
    public:
        PicAdc10( eMcu* mcu, QString name );
        ~PicAdc10();

        virtual void setup() override;

        virtual void configureB( uint8_t newADCSRB ) override;

        void setANSELH( uint8_t newANSELH );
};

class PicAdc11 : public PicAdc1
{
    public:
        PicAdc11( eMcu* mcu, QString name );
        ~PicAdc11();

        virtual void setup() override;

        virtual void configureA( uint8_t newADCON0 ) override;
        //virtual void configureB( uint8_t newADCSRB ) override;
        virtual void setANSEL( uint8_t newANSEL ) override;
};

class PicVrefE;

class PicAdc20 : public PicAdc
{
    public:
        PicAdc20( eMcu* mcu, QString name );
        ~PicAdc20();

        virtual void setup() override;

        virtual void configureA( uint8_t newADCON0 ) override;
        virtual void configureB( uint8_t newADCON1 ) override;

    protected:
        virtual void updtVref() override;

        regBits_t m_ADXREF;

        PicVrefE* m_fvr;
};

class PicAdc3 : public PicAdc
{
    public:
        PicAdc3( eMcu* mcu, QString name );
        ~PicAdc3();

    protected:
};

// PIC18F4520 ADC: ADCON0 = ADON, GO/DONE, CHS3-0; ADCON1 = PCFG3-0, VCFG0/1;
// ADCON2 = ADCS2-0, ACQT3-0, ADFM.
class PicAdc18 : public PicAdc
{
    public:
        PicAdc18( eMcu* mcu, QString name, bool pins28=false );
        ~PicAdc18();

        virtual void setup() override;
        virtual void configureA( uint8_t newADCON0 ) override;
        virtual void configureB( uint8_t newADCON1 ) override;
        virtual void configureC( uint8_t newADCON2 ) override;

        virtual void initialize() override;
        virtual void runEvent() override;
        virtual void startConversion() override;

    protected:
        virtual void updtVref() override;

        bool m_pins28;      // Channels 5, 6 and 7 don't exist
        bool m_acquiring;   // Conversion starts after acquisition time
        uint8_t m_adcs;
        uint8_t m_acqt;

        regBits_t m_PCFG;
        regBits_t m_VCFG;
        regBits_t m_ACQT;
        uint8_t m_vcfg;
};
