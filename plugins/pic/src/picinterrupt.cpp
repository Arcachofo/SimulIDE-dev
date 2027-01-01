/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picinterrupt.h"
#include "e_mcu.h"
#include "datautils.h"

PicInterrupt::PicInterrupt( QString name, uint16_t vector, eMcu* mcu )
            : Interrupt( name, vector, mcu )
{
    //m_GIE = getRegBits( "GIE", mcu );

    m_autoClear = false;
    //m_remember  = true;

    m_peripheral = false;
    m_peie = false;

    m_wakeup = 0xFF; // Any interrupt triggered during sleep will wakeup MCU
}
PicInterrupt::~PicInterrupt(){}

void PicInterrupt::reset()
{
    Interrupt::reset();
    m_peie = false;
}

void PicInterrupt::raise( uint8_t v )
{
    Interrupt::raise( v );
    updatePending();
}

void PicInterrupt::peieWritten( uint8_t en )
{
    m_peie = en > 0;
    updatePending();
}

void PicInterrupt::enableWritten( uint8_t ) // Called after enableFlag()
{
    updatePending();
}

void PicInterrupt::updatePending() // With PEIE = 0 it waits until PEIE is set
{
    if( !m_peripheral ) return;

    if( m_raised && m_enabled && m_peie ) m_interrupts->addToPending( this );
    else                                  m_interrupts->remFromPending( this );
}
