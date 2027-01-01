/***************************************************************************
 *   Copyright (C) 2027 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "picccpunit.h"
#include "picocunit.h"

class Pic18Ccp;
class Pic18Pwm;

class Pic18PwmDelay : public eElement // Second event of the PWM: end of dead band or direction change
{
    public:
        Pic18PwmDelay( Pic18Pwm* pwm, QString id );

        virtual void runEvent() override;

    private:
        Pic18Pwm* m_pwm;
};

// PWM of PIC18F: duty cycle buffered until next period and, if Enhanced: P1A, P1B, P1C and P1D outputs

class Pic18Pwm : public PicPwmUnit
{
    public:
        Pic18Pwm( eMcu* mcu, QString name );
        ~Pic18Pwm();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void runEvent() override;     // End of duty cycle

        virtual void configure( uint8_t newCCPxCON ) override;
        virtual void sheduleEvents( uint32_t ovf, uint32_t countVal, int rot=0 ) override;
        virtual void tov() override;          // Start of period
        virtual void ocrWriteL( uint8_t ) override {;}

        void setCcp( Pic18Ccp* ccp ) { m_ccp = ccp; }
        void setPins( std::vector<McuPin*> pins ) { m_pins = pins; }
        void setDeadBand( uint8_t cycles ) { m_deadBand = cycles; }

        void shutdown( bool on, uint8_t state );
        void delayEnd();

    private:
        void setSignal( bool s );
        void updatePins();
        void releasePins();
        void shutPins();

        bool isFullBridge() { return m_bridge & 1; }

        Pic18Ccp* m_ccp;
        Pic18PwmDelay m_delay;

        std::vector<McuPin*> m_pins;  // P1A, P1B, P1C, P1D

        uint8_t m_used;       // Pins controlled, one bit each
        uint8_t m_invert;     // Pins active low, one bit each
        uint8_t m_bridge;     // P1M bits. 0: single, 1: full-bridge forward, 2: half-bridge, 3: full-bridge reverse
        uint8_t m_nextBridge;
        uint8_t m_deadBand;   // Instruction cycles
        uint8_t m_shutState;  // PSSAC and PSSBD bits

        bool m_started;       // First period has started
        bool m_signal;        // PWM signal
        bool m_dead;          // Running dead band
        bool m_blank;         // Direction just changed: modulated outputs wait for next period
        bool m_shut;          // Pins in shutdown state
        bool m_restart;       // Shutdown ends at next period

        uint8_t* m_ccprL;
        uint8_t* m_ccprH;
};

// CCP of PIC18F: Timer1 or Timer3 for Capture and Compare, CCP2MX, auto-shutdown of CCP1

class Pic18Ccp : public PicCcpUnit
{
    public:
        Pic18Ccp( eMcu* mcu, QString name, int type );
        ~Pic18Ccp();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void voltChanged() override; // FLT0 pin
        virtual void callBack() override;    // Comparators

        virtual void ccprWriteL( uint8_t val ) override;
        virtual void ccprWriteH( uint8_t val ) override;
        virtual void configureA( uint8_t CCPxCON ) override;
        virtual void setInterrupt( Interrupt* i ) override;

        void setPins( McuPin* pin, McuPin* altPin, std::vector<McuPin*> pwmPins, McuPin* fault );
        void useAltPin( bool alt ) { m_useAlt = alt; } // CCP2MX. Used at next simulation start

        void checkShutdown();

    private:
        void t3conWritten( uint8_t val );
        void asWritten( uint8_t val );
        void delayWritten( uint8_t val );

        void setMode( uint8_t CCPxM );
        void stop();

        PicOcUnit* compareUnit() { return m_useT3 ? m_comUnit3 : m_comUnit; }
        bool shutdownEvent();

        PicOcUnit* m_comUnit3;  // Compare with Timer3
        Pic18Pwm*  m_pwm18;

        McuPin* m_pin;
        McuPin* m_altPin;
        McuPin* m_faultPin;

        bool m_useAlt;
        bool m_useT3;
        bool m_restart;         // PRSEN

        uint8_t* m_asReg;       // ECCP1AS

        regBits_t m_T3CCP1;
        regBits_t m_T3CCP2;
        regBits_t m_C1OUT;
        regBits_t m_C2OUT;
};
