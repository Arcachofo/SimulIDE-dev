/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcutimer.h"

enum wgmMode_t{
    wgmNORM = 0,
    wgmPHAS,
    wgmCTC,
    wgmFAST,
};

class AvrOcUnit;

class AvrTimer : public McuTimer
{
    friend class McuCreator;

    public:
        AvrTimer( eMcu* mcu, QString name );
        ~AvrTimer();

 static McuTimer* createTimer( eMcu* mcu, QString name, int type );

        virtual void initialize() override;
        virtual void runEvent() override;

        virtual void addOcUnit( McuOcUnit* ocUnit ) override;
        virtual McuOcUnit* getOcUnit( QString name ) override;

        virtual void configureA( uint8_t newTCCRXA ) override;
        virtual void configureB( uint8_t newTCCRXB ) override;

        void freqChanged() { if( m_prIndex ) configureClock(); } // CPU frequency changed

    protected:
        virtual void updtWgm(){;}
        virtual void configureClock();
        void configureOcUnits( bool wgm3 );
        void updtPrescaler( uint8_t val );

        regBits_t m_WGM10;
        regBits_t m_WGM32;

        regBits_t m_FOCA;
        regBits_t m_FOCB;
        regBits_t m_FOCC;

        wgmMode_t m_wgmMode;
        uint8_t m_wgm10Val;
        uint8_t m_wgm32Val;

        AvrOcUnit* m_OCA;
        AvrOcUnit* m_OCB;
        AvrOcUnit* m_OCC;
};

class AvrTimer8bit : public AvrTimer
{
    public:
        AvrTimer8bit( eMcu* mcu, QString name );
        ~AvrTimer8bit();

        virtual void initialize() override;
        virtual void voltChanged() override;

        virtual void topReg0Changed( uint8_t val ) override;

    protected:
        virtual void updtWgm() override;
        virtual void configureClock() override;
        void setAsync( bool async );

    private:
        bool m_async;        // Clocked by TOSC1
        uint16_t m_clkCount; // Edges in TOSC1 since last timer step (prescaler)
};

class AvrTimer800 : public AvrTimer8bit
{
    public:
        AvrTimer800( eMcu* mcu, QString name );
        ~AvrTimer800();

        virtual void setup() override;

        virtual void configureB( uint8_t newTCCRXB ) override;
};

class AvrTimer801 : public McuTimer
{
    public:
        AvrTimer801( eMcu* mcu, QString name );
        ~AvrTimer801();

        virtual void initialize() override;

        virtual void configureA( uint8_t newTCCRX ) override;

        void freqChanged() { if( m_prIndex ) configureClock(); } // CPU frequency changed

    protected:
        void configureClock();
};

class AvrTimer810 : public AvrTimer
{
    public:
        AvrTimer810( eMcu* mcu, QString name );
        ~AvrTimer810();

        virtual void setup() override;

        virtual void configureA( uint8_t newTCCR1 ) override;
        virtual void configureB( uint8_t newGTCCR ) override;

        virtual void topReg0Changed( uint8_t val ) override;

    protected:
        void updateMode();
        void updateOcUnit( McuOcUnit*ocUnit, bool pwm );

        regBits_t m_CTC1;
        regBits_t m_PWM1A;
        regBits_t m_PWM1B;
        regBits_t m_PSR1;

        McuPin* m_oc1AiPin;
        McuPin* m_oc1BiPin;
};

class AvrTimer820 : public AvrTimer8bit
{
    public:
        AvrTimer820( eMcu* mcu, QString name );
        ~AvrTimer820();

        virtual void setup() override;
        virtual void sleep( int mode ) override;

        virtual void configureB( uint8_t newTCCRXB ) override;

    private:
        void asyncChanged( uint8_t newASSR );

        regBits_t m_AS2;
        regBits_t m_EXCLK;
};

class AvrTimer821 : public AvrTimer8bit
{
    public:
        AvrTimer821( eMcu* mcu, QString name );
        ~AvrTimer821();

        virtual void setup() override;
        virtual void sleep( int mode ) override;

        virtual void configureA( uint8_t newTCCRx ) override;

    private:
        bool m_hasAsync;
        regBits_t m_ASx;
};

class AvrTimer822 : public AvrTimer821
{
    public:
        AvrTimer822( eMcu* mcu, QString name );
        ~AvrTimer822();

        virtual void configureB( uint8_t newASSR ) override;

    private:

        regBits_t m_AS2;
};

class AvrTimer16bit : public AvrTimer
{
    public:
        AvrTimer16bit( eMcu* mcu, QString name );
        ~AvrTimer16bit();

        virtual void setup() override;
        virtual void runEvent() override;

        virtual void configureC( uint8_t newTCCRXC ) override;

        virtual void topReg0Changed( uint8_t val ) override;
        void ICRXLchanged( uint8_t val );
        //void ICRXHchanged( uint8_t val );

    protected:
        virtual void updtWgm() override;
        void setICRX( QString reg );

        bool m_useICR;

        uint8_t m_wgmVal;

        uint8_t* m_topReg1L;
        uint8_t* m_topReg1H;
};
