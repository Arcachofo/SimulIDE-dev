/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"
#include "e-element.h"

class Esp32Pin;
class LedTimer;
class LedPwm ;
class Esp32C3Led;
class Esp32S3Led;

class Esp32Led : public QemuModule
{
    public:
        Esp32Led( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd );
        ~Esp32Led();

        void reset() override;

        void setDummy( IoPin* pin );

        IoPin** getPinPtr( int n );
    private:
        void writeRegister() override;
        void readRegister()  override;

        LedTimer* m_timers[8];
        LedPwm*   m_leds[16];
};
// -------------------------------------------------

class LedPwm : public eElement
{
    friend class Esp32Led;
    friend class Esp32C3Led;
    friend class Esp32S3Led;
    friend class LedTimer;

    public:
        LedPwm( QString id );
        ~LedPwm();

        void initialize() override;
        void runEvent() override;

        void ovf( uint64_t p );
        void scheduleEvents();
        void updatePhase( uint64_t period, uint64_t phase );

        void setTimer( LedTimer* t );

    private:

        uint64_t m_matchTime;
        uint32_t m_duty;

        IoPin* m_pin;

        LedTimer* m_timer;
};
// -------------------------------------------------

class LedTimer : public eElement
{
    friend class Esp32Led;
    friend class Esp32C3Led;
    friend class Esp32S3Led;

    public:
        LedTimer( QString id, bool highSpeed );
        ~LedTimer();

        void initialize() override;
        void runEvent() override;

        void configure( uint64_t p, uint8_t resolution, bool update, bool reset, bool pause );
        uint32_t readCounter();

        void addLedPwm( LedPwm* l );
        void remLedPwm( LedPwm* l );

    private:
        void activatePending( bool resetPhase );
        void resetPhase();
        void setPaused( bool pause );
        uint64_t phaseAt( uint64_t time ) const;

        uint64_t m_period;
        uint8_t m_resolution;
        uint64_t m_pendingPeriod;
        uint8_t m_pendingResolution;
        uint64_t m_cycleStartTime;
        uint64_t m_phaseOffset;
        bool m_hasPending;
        bool m_highSpeed;
        bool m_paused;
        uint8_t m_loggedOverflows;

        QList<LedPwm*> m_leds;
};
