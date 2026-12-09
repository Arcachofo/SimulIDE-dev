/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include "qemudevice.h"

class Esp32S3Gpio;
class Esp32S3IoMux;
class Esp32S3Led;
class EspS3Adc;

class Esp32S3 : public QemuDevice
{
    public:
        Esp32S3( QString type, QString id, QString device );
        ~Esp32S3();

        void stamp() override;

    protected:
        Pin* addPin( QString id, QString type, QString label,
                     int n, int x, int y, int angle, int length=8, double space=0 ) override;

        bool createArgs() override;
        void updtFrequency() override;

        void createMatrix();

        uint32_t m_cpuFreq;
        uint32_t m_apbFreq;

        Esp32S3Gpio* m_gpio;
        Esp32S3IoMux* m_iomux;
        Esp32S3Led* m_leds;
        EspS3Adc* m_adc;
};
