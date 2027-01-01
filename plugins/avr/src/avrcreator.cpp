/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDomElement>

#include "avrcreator.h"
#include "avrcore.h"
#include "avreeprom.h"
#include "avrintosc.h"
#include "avrport.h"
#include "avrtimer.h"
#include "avrocm.h"
#include "avrocunit.h"
#include "avricunit.h"
#include "avrusart.h"
#include "avrtwi.h"
#include "avrspi.h"
#include "avrusi.h"
#include "avradc.h"
#include "avrcomparator.h"
#include "avrwdt.h"
#include "avrsleep.h"
#include "e_mcu.h"
#include "mcuinterrupts.h"
#include "iopin.h"
#include "regwatcher.h"

AvrCreator::AvrCreator()
{
}
AvrCreator::~AvrCreator() {}

IoPin* AvrCreator::newResetPin( int angle, QPoint pos, QString id, int index, Component* parent )
{
    IoPin* pin = new IoPin( angle, pos, id, index, parent, input );
    pin->setOutHighV( 5 );  // Pull-up voltage
    pin->setPullup( 1e5 ); // AVR Reset Pull-up Resistor (RRST)
    return pin;
}

Cpu8bits* AvrCreator::createCore( eMcu* eMcu )
{
    return new AvrCore( eMcu );
}

void AvrCreator::createUsi( QDomElement* e )
{
    QString name = e->attribute( "name" );
    AvrUsi* usi = new AvrUsi( m_eMcu, name );

    m_eMcu->addModule( usi );

    setConfigRegs( e, usi );

    setInterrupt( e->attribute("interrupt") , usi );
    usi->m_startInte = m_eMcu->interrupts()->getInterrupt( "USISTA" );

    usi->setPins( e->attribute("pins").remove(" ") );
}

void AvrCreator::connectPortInReg( McuPort* port, uint16_t addr )
{
    watchRegister( addr, R_WRITE, static_cast<AvrPort*>( port ), &AvrPort::pinRegChanged, m_eMcu );
}

void AvrCreator::watchIntFlag( Interrupt* iv, QString flag )
{
}

Interrupt* AvrCreator::newInterrupt( QString name, uint16_t vector )
{
    m_eMcu->interrupts()->setNestAll( true ); // Priority only used to choose between pending interrupts
    if( name == "WDT" ) return new AvrWdtInterrupt( name, vector, m_eMcu );
    return new AutoClearInterrupt( name, vector, m_eMcu );
}

McuEeprom* AvrCreator::newEeprom( QString name )
{
    return new AvrEeprom( m_eMcu, name );
}

McuIntOsc* AvrCreator::newIntOsc( QString name, QString type )
{
    return new AvrIntOsc( m_eMcu, "intOsc" );
}

McuPort* AvrCreator::newMcuPort( QString name )
{
    return new AvrPort( m_eMcu, name );
}

McuTimer* AvrCreator::newTimer( QString name, int type )
{
    return AvrTimer::createTimer( m_eMcu, name, type );
}

McuOcm* AvrCreator::newOcm( QString name )
{
    return new AvrOcm( m_eMcu, name );
}

McuOcUnit* AvrCreator::newOcUnit( QString name )
{
    return new AvrOcUnit( m_eMcu, name );
}

McuIcUnit* AvrCreator::newIcUnit( QString name )
{
    return new AvrIcUnit( m_eMcu, name );
}

McuUsart* AvrCreator::newUsart( QString name, int number )
{
    return new AvrUsart( m_eMcu, name, number );
}

McuTwi* AvrCreator::newTwi( QString name )
{
    return new AvrTwi( m_eMcu, name );
}

McuSpi* AvrCreator::newSpi( QString name )
{
    return new AvrSpi( m_eMcu, name );
}

McuAdc* AvrCreator::newAdc( QString name, int type )
{
    return AvrAdc::createAdc( m_eMcu, name, type );
}

McuComp* AvrCreator::newAcomp( QString name, int type )
{
    return new AvrComp( m_eMcu, name );
}

McuWdt* AvrCreator::newWdt( QString name, int type )
{
    return AvrWdt::createWdt( m_eMcu, name, type );
}

McuSleep* AvrCreator::newSleep( QString name )
{
    return new AvrSleep( m_eMcu, name );
}
