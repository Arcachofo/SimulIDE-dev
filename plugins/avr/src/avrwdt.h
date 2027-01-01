/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "mcuwdt.h"
#include "mcuinterrupts.h"

class eMcu;
class AvrWdt00;

class AvrWdtInterrupt : public AutoClearInterrupt // Informs Watchdog when it is executed
{
    public:
        AvrWdtInterrupt( QString name, uint16_t vector, eMcu* mcu );
        ~AvrWdtInterrupt();

        virtual void execute() override;

        void setWdt( AvrWdt00* wdt ) { m_wdt = wdt; }

    private:
        AvrWdt00* m_wdt;
};

class AvrWdt : public McuWdt
{
    public:
        AvrWdt( eMcu* mcu, QString name );
        ~AvrWdt();

  static AvrWdt* createWdt( eMcu* mcu, QString name, int type );

        virtual void setup() override;
        virtual void initialize() override;
        virtual void runEvent() override;

        virtual void configureA( uint8_t newWDTCSR ) override;

        virtual void reset() override;

    protected:
        void wdtEnable();
        virtual void mcuReset();
        virtual void updtPrescaler( uint8_t newWDTCSR ){;}

        bool m_allowChanges;
        bool m_disabled;

        //uint8_t*  m_WDTCSR;

        regBits_t m_WDCE;
        regBits_t m_WDE;
        regBits_t m_WDP02;

        regBits_t m_WDRF;

        uint8_t  m_resetFlags; // Mask of all reset flags
        uint32_t m_sramStart;  // First address after registers
};

class AvrWdt00 : public AvrWdt
{
    public:
        AvrWdt00( eMcu* mcu, QString name );
        ~AvrWdt00();

        virtual void setup() override;

        virtual void configureA( uint8_t newWDTCSR ) override;

        void intExecuted();

        virtual void reset() override;

    protected:
        virtual void mcuReset() override;

    private:
        virtual void updtPrescaler( uint8_t newWDTCSR ) override;

        regBits_t m_WDIF;
        regBits_t m_WDIE;
        regBits_t m_WDP3;
};

class AvrWdt01 : public AvrWdt
{
    public:
        AvrWdt01( eMcu* mcu, QString name );
        ~AvrWdt01();

        virtual void configureA( uint8_t newWDTCSR ) override;

    private:
        virtual void updtPrescaler( uint8_t newWDTCSR ) override;
};

class AvrWdt02 : public AvrWdt // mega16, mega32: only disabling needs a timed sequence
{
    public:
        AvrWdt02( eMcu* mcu, QString name );
        ~AvrWdt02();

        virtual void setup() override;
        virtual void initialize() override;
        virtual void runEvent() override;
        virtual void reset() override;

        virtual void configureA( uint8_t newWDTCR ) override;

    private:
        void sheduleEvent();

        bool m_wdtoe;

        uint64_t m_startTime; // Last time Watchdog was restarted
        uint64_t m_ovfTime;   // Time of next overflow
        uint64_t m_wdtoeTime; // Time to clear WDTOE

        regBits_t m_WDTOE;
};
