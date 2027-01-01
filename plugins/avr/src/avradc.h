/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuadc.h"
#include "mcutypes.h"

class eMcu;
class IoPin;
class AvrTimer800;
class AvrTimer16bit;
class McuOcUnit;
class McuIcUnit;
class McuComp;

class AvrAdc : public McuAdc
{
    public:
        AvrAdc( eMcu* mcu, QString name );
        ~AvrAdc();

 static AvrAdc* createAdc( eMcu* mcu, QString name, int type );

        virtual void setup() override;
        virtual void initialize() override;

        virtual void configureA( uint8_t newADCSRA ) override;
        virtual void configureB( uint8_t newADCSRB ) override;
        virtual void setChannel( uint8_t newADMUX ) override;
        virtual void reset() override;
        virtual void callBack() override;
        virtual void sleep( int mode ) override;

    protected:
        void updateAcme( uint8_t newVal );
        virtual void autotriggerConf(){;}
        virtual void endConversion() override;

        double voltToAdc( double volt, double steps );

        void toAdcMux();
        McuPin* muxPin();

        bool m_acme;
        bool m_acmeReg;     // ACME is not in the register of ADTS
        bool m_autoTrigger;
        bool m_freeRunning;
        uint m_initCycles;

        uint8_t m_refSelect;
        uint8_t m_trigger;

        //uint8_t* m_ADCSRA;
        regBits_t m_ADEN;
        regBits_t m_ADSC;
        regBits_t m_ADATE;
        regBits_t m_ADIF;
        regBits_t m_ADPS;

        // ADCSB
        regBits_t m_ADTS;
        regBits_t m_ACME;

        //ADMUX
        regBits_t m_MUX;
        regBits_t m_ADLAR;
        regBits_t m_REFS;

        IoPin* m_aRefPin;
        IoPin* m_aVccPin;

        Interrupt* m_int0Ovf;
        Interrupt* m_int0OCA;
        Interrupt* m_intxOCB;

        Interrupt* m_int1Ovf;
        Interrupt* m_int1Cap;

        McuComp* m_aComp;
        Interrupt* m_compInt;

        Interrupt* m_intExt0;
};

class AvrAdc00 : public AvrAdc
{
    public:
        AvrAdc00( eMcu* mcu, QString name );
        ~AvrAdc00();

        virtual void setup() override;

    protected:
        virtual void autotriggerConf() override;
        virtual void updtVref() override;
};

class AvrAdc02 : public AvrAdc00
{
    public:
        AvrAdc02( eMcu* mcu, QString name );
        ~AvrAdc02();

        virtual void setup() override;

    protected:
        virtual void updtVref() override;
};

class AvrAdc03 : public AvrAdc00
{
    public:
        AvrAdc03( eMcu* mcu, QString name );
        ~AvrAdc03();

        virtual void setup() override;

        virtual void startConversion() override;

    protected:
        virtual void specialConv() override;
        virtual void updtVref() override;

        double m_lowVref;
        double m_bandgap;
};

class AvrAdc04 : public AvrAdc03
{
    public:
        AvrAdc04( eMcu* mcu, QString name );
        ~AvrAdc04();

        virtual void setup() override;

        virtual void configureB( uint8_t newADCSRB ) override;

    protected:

        // ADCSB
        regBits_t m_MUX5;
};

class AvrAdc10 : public AvrAdc
{
    public:
        AvrAdc10( eMcu* mcu, QString name );
        ~AvrAdc10();

        virtual void setup() override;

    protected:
        virtual void autotriggerConf() override;
        virtual void updtVref() override;

        Interrupt* m_intPinC;
};

class AvrAdc11 : public AvrAdc10
{
    public:
        AvrAdc11( eMcu* mcu, QString name );
        ~AvrAdc11();

        virtual void setup() override;

        virtual void setChannel( uint8_t newADMUX ) override;

        virtual void startConversion() override;

    protected:
        virtual void updtVref() override;

        regBits_t m_REFS2;
};


class AvrAdc20 : public AvrAdc
{
    public:
        AvrAdc20( eMcu* mcu, QString name );
        ~AvrAdc20();

        virtual void setup() override;

        virtual void configureB( uint8_t newSFIOR ) override;

    protected:
        virtual void autotriggerConf() override;
        virtual void updtVref() override;
};
