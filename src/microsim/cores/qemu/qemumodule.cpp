/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QElapsedTimer>
#include <QThread>

#include <atomic>

#include "qemumodule.h"
#include "utils.h"

QemuModule::QemuModule( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
{
    m_device = mcu;
    m_number = n;
    m_name   = name;
    m_frequency = clk;

    m_memStart = memStart;
    m_memEnd   = memEnd;

    m_ioMem = m_device->getIoMem();
    m_arena = m_device->getArena();

    m_device->addModule( this );
    //qDebug() << "QemuModule::QemuModule" << m_name << toHex32( memStart ) << toHex32( memEnd ) << clk;
}
QemuModule::~QemuModule(){}

void QemuModule::reset()
{
    //nextEvent = nullptr;
    //eventTime = 0;
}

void QemuModule::runAction()
{
    //qDebug() << "QemuModule::runAction" << m_name << m_eventAction;
    if     ( m_eventAction == SIM_READ  ) readRegister();
    else if( m_eventAction == SIM_WRITE ) writeRegister();
    else qDebug() << "QemuModule::runAction ERROR: wrong action" << m_eventAction;
}

void QemuModule::writeRegister()
{
    (*m_ioMem)[m_eventAddress] = m_eventValue;
}

void QemuModule::readRegister()
{
    uint32_t data = (*m_ioMem)[m_eventAddress];
    //qDebug() << "QemuModule::runEvent Read" << m_eventAddress << data;
    m_arena->regData = data;
    m_arena->qemuAction = SIM_READ;
}

void QemuModule::setInterrupt( uint64_t number, uint64_t level )
{
    constexpr qint64 waitTimeoutMs = 10000;
    static uint64_t timeoutCount = 0;

    if( m_arena->irqNumber ){
        QElapsedTimer timer;
        timer.start();

        while( m_arena->irqNumber )
        {
            if( !m_arena->running ) return;

            if( timer.elapsed() >= waitTimeoutMs ){
                timeoutCount++;
                if( timeoutCount == 1 || !(timeoutCount & (timeoutCount-1)) )
                    qWarning() << "QemuModule::setInterrupt timed out; dropping interrupt"
                               << m_name << number << "timeouts" << timeoutCount;
                return;
            }
        }
    }
    // Publish the payload before the number. QEMU's acquire load of the
    // number makes the corresponding level visible before it acknowledges.
    m_arena->irqLevel  = level;
    m_arena->irqNumber = number;
}
