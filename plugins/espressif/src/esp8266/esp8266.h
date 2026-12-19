/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#pragma once

#include <QTemporaryFile>

#include "qemudevice.h"

class Esp8266Gpio;
class Esp8266IoMux;

class Esp8266 : public QemuDevice
{
    public:
        Esp8266( QString type, QString id, QString device );
        ~Esp8266();

        void initialize() override;
        void stamp() override;

    protected:
        Pin* addPin( QString id, QString type, QString label,
                     int n, int x, int y, int angle,
                     int length=8, double space=0 ) override;
        bool createArgs() override;
        QString serialPortName( int index ) const override
        { return index == 0 ? "UART0" : "UART"+QString::number(index); }
        void updtFrequency() override;
        void contextMenu( QGraphicsSceneContextMenuEvent* e, QMenu* m ) override;

    private:
        void slotLoadRom();

        void createIoMux();
        bool padArduinoImage( qint64 size );

        QString m_flashTmp;   // padded flash copy, removed in destructor

        uint32_t m_cpuFreq;
        uint32_t m_apbFreq;
        Esp8266Gpio* m_gpio;
        Esp8266IoMux* m_iomux;
};
