/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "i51creator.h"
#include "i51core.h"
#include "i51port.h"
#include "i51timer.h"
#include "i51usart.h"
#include "mcuinterrupts.h"
#include "regwatcher.h"

I51Creator::I51Creator()
{
}
I51Creator::~I51Creator() {}

Cpu8bits* I51Creator::createCore( eMcu* eMcu )
{
    return new I51Core( eMcu );
}

Interrupt* I51Creator::newInterrupt( QString name, uint16_t vector )
{
    if( name.startsWith("USART") ) return nullptr; // RI & TI are not cleared by hardware when vector is executed
    return new AutoClearInterrupt( name, vector, m_eMcu );
}

void I51Creator::watchIntFlag( Interrupt* iv, QString flag )
{
    watchBitNames( flag, R_WRITE, iv, &Interrupt::flagWritten, m_eMcu );
}

McuPort* I51Creator::newMcuPort( QString name )
{
    return new I51Port( m_eMcu, name );
}

McuTimer* I51Creator::newTimer( QString name, int type )
{
    return new I51Timer( m_eMcu, name );
}

McuUsart* I51Creator::newUsart( QString name, int number )
{
    return new I51Usart( m_eMcu, name, number );
}
