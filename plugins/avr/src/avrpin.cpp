/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "avrpin.h"
#include "mcuinterrupts.h"
#include "datautils.h"

AvrPin::AvrPin( McuPort* port, int i, QString id, Component* mcu )
      : McuPin( port, i, id, mcu )
{
    m_rstPu  = false;
    m_gpioPu = false;
}
AvrPin::~AvrPin() {}

void AvrPin::setPortState( bool state )
{
    m_gpioPu = state;
    McuPin::setPortState( state ); // Saves m_portState
    if( !m_rstPu ) setPullup( state ? 1e5 : 0 ); // While used as Reset pin, RRST pull-up is independent of PORT
}

void AvrPin::stamp()
{
    McuPin::stamp();
    if( m_rstPu ) setPullup( 1e5 ); // McuPin::stamp() reapplies pull-up from m_puMask
}

void AvrPin::setResetPullup( bool on )
{
    m_rstPu = on;
    setPullup( on ? 1e5 : (m_gpioPu ? 1e5 : 0) ); // Restore I/O pull-up when Reset pin is released
}

void AvrPin::ConfExtInt( uint8_t bits )
{
    if( !m_extInt ) return;
    uint8_t mode = getRegBitsVal( bits, m_extIntBits );
    uint8_t mask = m_extIntBits.mask;
    bool singleBit = (mask & (mask-1)) == 0;

    if( singleBit ) m_extIntTrigger = mode ? pinRising : pinFalling; // mega16/32 INT2: only edges
    else            m_extIntTrigger = (extIntTrig_t)mode;

    m_extInt->setContinuous( m_extIntTrigger == pinLow );
    voltChanged();
}
