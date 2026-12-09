/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "i51creator.h"
#include "i51core.h"
#include "i51port.h"
#include "i51timer.h"
#include "i51usart.h"

I51Creator::I51Creator()
{
}
I51Creator::~I51Creator() {}

Cpu8bits* I51Creator::createCore( eMcu* eMcu )
{
    return new I51Core( eMcu );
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
