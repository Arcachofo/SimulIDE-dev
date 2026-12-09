/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemumodule.h"
#include "esp32led.h"

class IoPin;

class Esp32S3Led : public QemuModule
{
    public:
        Esp32S3Led( QemuDevice* mcu, QString name, uint32_t* clk,
                    uint64_t memStart, uint64_t memEnd );
        ~Esp32S3Led();

        void reset() override;

        void setDummy( IoPin* pin );
        IoPin** getPinPtr( int n );

    private:
        void writeRegister() override;
        void readRegister() override;
        void updateDuty( int channel );

        LedTimer* m_timers[4];
        LedPwm* m_leds[8];
        uint32_t m_globalConf;
        uint32_t m_timerConf[4];
        uint32_t m_channelConf0[8];
        uint32_t m_dutyRegs[8];
};
