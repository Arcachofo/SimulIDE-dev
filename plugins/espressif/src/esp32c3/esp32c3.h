/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemudevice.h"

class Esp32C3Gpio;
class Esp32C3IoMux;
class Esp32C3Spi;
class Esp32C3Led;
class Esp32C3Adc;

class Esp32C3 : public QemuDevice
{
    public:
        Esp32C3( QString type, QString id, QString device );
        ~Esp32C3();

        void stamp() override;

    protected:
        Pin* addPin( QString id, QString type, QString label,
                     int n, int x, int y, int angle, int length=8, double space=0 ) override;

        bool createArgs() override;
        void updtFrequency() override;

        void createMatrix();

        uint32_t m_cpuFreq;
        uint32_t m_apbFreq;

        Esp32C3Gpio* m_gpio;
        Esp32C3IoMux* m_iomux;
        Esp32C3Spi* m_spi;
        Esp32C3Led* m_leds;
        Esp32C3Adc* m_adc;
};
