/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "stm32timer.h"
#include "stm32ocunit.h"
#include "stm32pin.h"

Stm32Timer::Stm32Timer( QemuDevice* mcu, QString name, int n, uint32_t* clk, uint64_t memStart, uint64_t memEnd )
          : QemuTimer( mcu, name, n, clk, memStart, memEnd )
{
    for( int i=0; i<4; ++i )
        m_channel[i] = new Stm32OcUnit( name+"-OcUnit"+QString::number(i) );
}

Stm32Timer::~Stm32Timer()
{
    for( int i=0; i<4; ++i ) delete m_channel[i];
}

void Stm32Timer::reset()
{
    for( int i=0; i<4; ++i ) m_channel[i]->reset();
}

void Stm32Timer::writeRegister()
{
    // QEMU writes only output-change notifications through the shared arena.
    if( m_eventAddress != m_memStart ) return;

    int channel = m_eventValue & 0x03;
    bool state = m_eventValue & (1<<8);

    if( channel < 4 && m_channel[channel]->m_pin )
        m_channel[channel]->m_pin->setOutState( state );
}

void Stm32Timer::setOcPins( Stm32Pin* oc0Pin, Stm32Pin* oc1Pin, Stm32Pin* oc2Pin, Stm32Pin* oc3Pin )
{
    m_channel[0]->m_pin = oc0Pin;
    m_channel[1]->m_pin = oc1Pin;
    m_channel[2]->m_pin = oc2Pin;
    m_channel[3]->m_pin = oc3Pin;
}
