/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "e-element.h"
#include "simulator.h"
#include "e-pin.h"

eElement::eElement( QString id )
{
    m_elmId = id;
    nextChanged = nullptr;
    nextEvent  = nullptr;
    eventTime = 0;
    m_pendingTime = 0;
    added = false;
    m_changed = false;
    m_step = 0;

    if( Simulator::self() ) Simulator::self()->addToElementList( this );
}
eElement::~eElement()
{
    m_ePin.clear();
    if( !Simulator::self() ) return;
    Simulator::self()->remFromElementList( this );
    Simulator::self()->cancelEvents( this );
}

void eElement::setNumEpins( int n )
{
    m_ePin.resize(n);
    for( int i=0; i<n; ++i )
    {
        if( m_ePin[i] == nullptr )
            m_ePin[i] = new ePin( m_elmId+"-ePin"+QString::number(i), i );
}   }

ePin* eElement::getEpin( int num )
{ return m_ePin[num]; }

void eElement::setEpin( int num, ePin* pin )
{ m_ePin[num] = pin; }

void eElement::pauseEvents()
{
    if( eventTime )
    {
        m_pendingTime = eventTime - Simulator::self()->circTime();
        if( !m_pendingTime ) m_pendingTime = 1; // Event is happening right now: don't lose it
        Simulator::self()->cancelEvents( this );
    }
    else m_pendingTime = 0;
}

void eElement::resumeEvents()
{
    if( !m_pendingTime ) return;
    Simulator::self()->addEvent( m_pendingTime, this );
    m_pendingTime = 0;
}
