/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDebug>
#include <QDomElement>

#include "piccreator.h"
#include "datautils.h"
#include "regwatcher.h"

//#include "mcu.h"
//#include "e_mcu.h"
//#include "mcucreator.h"          // only for the generic helpers we delegate to
//#include "datautils.h"

#include "pic12core.h"
#include "pic14core.h"
#include "pic14ecore.h"
#include "pic18core.h"
#include "picport.h"
#include "pictimer.h"
#include "picccpunit.h"
#include "picicunit.h"
#include "picinterrupt.h"
#include "pic14einterrupt.h"
#include "pic18interrupt.h"
#include "picusart.h"
#include "picmssp.h"
#include "pictwi.h"
#include "picspi.h"
#include "picadc.h"
#include "picdac.h"
#include "piccomparator.h"
#include "picvref.h"
#include "picwdt.h"
#include "piceeprom.h"
#include "pic18ccp.h"
#include "picconfigword.h"
#include "picintosc.h"
#include "picsleep.h"


PicCreator::PicCreator()
{
}
PicCreator::~PicCreator() {}

Cpu8bits* PicCreator::createCore( eMcu* eMcu )
{
    if( m_core == "Pic12" )  return new Pic12Core( eMcu );
    if( m_core == "Pic14" )  return new Pic14Core( eMcu );
    if( m_core == "Pic14e" ) return new Pic14eCore( eMcu );
    if( m_core == "Pic18" )  return new Pic18Core( eMcu );
    return nullptr;
}

void PicCreator::createInterrupt( QDomElement* el )
{
    McuCreator::createInterrupt( el );

    if( m_core != "Pic14" && m_core != "Pic14e" ) return; // Pic18: done by Pic18Core

    QString enable = el->attribute("enable");
    QString flag   = el->attribute("flag");
    if( enable.isEmpty() || !m_eMcu->bitRegs()->contains("PEIE") ) return;
    if( m_eMcu->bitRegs()->value( flag ) == m_eMcu->getRegAddress("INTCON") ) return; // Doesn't need PEIE

    PicInterrupt* iv = static_cast<PicInterrupt*>( m_eMcu->interrupts()->getInterrupt( el->attribute("name") ) );
    if( !iv ) return;
    iv->setPeripheral( true );
    watchBitNames( enable, R_WRITE, iv, &PicInterrupt::enableWritten, m_eMcu );
    watchBitNames( "PEIE", R_WRITE, iv, &PicInterrupt::peieWritten, m_eMcu );
}

void PicCreator::watchIntFlag( Interrupt* iv, QString flag ) // Writing 1 to a flag doesn't clear it
{
    if( m_core == "Pic18" ) watchBitNames( flag, R_WRITE, static_cast<Pic18Interrupt*>( iv ), &Pic18Interrupt::flagWritten, m_eMcu );
    else                    watchBitNames( flag, R_WRITE, iv, &Interrupt::flagWritten, m_eMcu );
}

void PicCreator::createCfgWord( QDomElement* e )
{
    QString name = e->attribute("name");
    QString type = e->attribute("type");

    ConfigWord* cfgWord = PicConfigWord::createCfgWord( m_eMcu, name, type );
    if( !cfgWord ) return;

    m_eMcu->setCfgWord( cfgWord );

    PicConfigWord06* cfgWord06 = dynamic_cast<PicConfigWord06*>( cfgWord );
    if( cfgWord06 ) cfgWord06->setCcp2( m_ccp2 );
    m_ccp2 = nullptr;

    QDomNode node = e->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();
        if( el.tagName() == "word" )
        {
            //QString name = el.attribute("name");
            uint16_t addr  = el.attribute("address").toUInt( nullptr, 16 );
            uint16_t value = el.attribute("value").toUInt( nullptr, 16 );
            cfgWord->addCfgWord( addr, value );
        }
        node = node.nextSibling();
    }
}

void PicCreator::createCcpUnit( QDomElement* c )
{
    PicCcpUnit* ccpUnit = nullptr;
    if     ( m_core == "Pic14" ) ccpUnit = new PicCcpUnit( m_eMcu, c->attribute("name"), c->attribute("type").toInt() );
    else if( m_core == "Pic14e") ccpUnit = new PicCcpUnit( m_eMcu, c->attribute("name"), c->attribute("type").toInt() );
    else if( m_core == "Pic18" ) ccpUnit = new Pic18Ccp( m_eMcu, c->attribute("name"), c->attribute("type").toInt() );
    if( !ccpUnit ) return;

    m_eMcu->addModule( ccpUnit );

    McuPin* pin = m_eMcu->getMcuPin( c->attribute("pin") );
    if( m_core == "Pic18" )
    {
        McuPin* altPin = nullptr;
        McuPin* fault  = nullptr;
        if( c->hasAttribute("altpin") ) altPin = m_eMcu->getMcuPin( c->attribute("altpin") );
        if( c->hasAttribute("fault") )  fault  = m_eMcu->getMcuPin( c->attribute("fault") );

        std::vector<McuPin*> pwmPins;
        if( c->hasAttribute("pins") )
            for( QString name : c->attribute("pins").split(",") ) pwmPins.emplace_back( m_eMcu->getMcuPin( name ) );

        Pic18Ccp* ccp18 = static_cast<Pic18Ccp*>( ccpUnit );
        ccp18->setPins( pin, altPin, pwmPins, fault );
        if( altPin ) m_ccp2 = ccp18;
    }
    else ccpUnit->setPin( pin );

    QStringList regs = c->attribute("ccpreg").split(",");
    QString lowByte  = regs.value(0);
    QString highByte = regs.value(1);

    if( !lowByte.isEmpty() ){
        uint8_t* regL = m_eMcu->getReg( lowByte );
        ccpUnit->m_ccpRegL = regL;
        ccpUnit->m_capUnit->seticRegL( regL );
        watchRegNames( lowByte, R_WRITE, ccpUnit, &PicCcpUnit::ccprWriteL, m_eMcu );
    }
    if( !highByte.isEmpty() ){
        uint8_t* regH = m_eMcu->getReg( highByte );
        ccpUnit->m_ccpRegH = regH;
        ccpUnit->m_capUnit->seticRegH( regH );
        watchRegNames( highByte, R_WRITE, ccpUnit, &PicCcpUnit::ccprWriteH, m_eMcu );
    }
    setConfigRegs( c, ccpUnit );
    setInterrupt( c->attribute("interrupt"), ccpUnit );
}

void PicCreator::createMsspUnit( QDomElement* c )
{
    PicMssp* msspUnit = new PicMssp( m_eMcu, c->attribute("name"), c->attribute("type").toInt() );

    m_eMcu->addModule( msspUnit );
    setConfigRegs( c, msspUnit );

    QDomNode node = c->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();
        if     ( el.tagName() == "twi") createTwi( &el );
        else if( el.tagName() == "spi") createSpi( &el );
        node = node.nextSibling();
    }
    msspUnit->m_twiUnit = static_cast<PicTwi*>( m_twi );
    msspUnit->m_spiUnit = static_cast<PicSpi*>( m_spi );
}

int PicCreator::progMemValue()
{
    if     ( m_core == "Pic12" )  return 0x0FFF;
    else if( m_core == "Pic14" )  return 0x3FFF;
    else if( m_core == "Pic14e" ) return 0x3FFF;
    else if( m_core == "Pic18" )  return 0xFFFF;

    return 0xFFFF;
}

McuEeprom* PicCreator::newEeprom( QString name )
{
    if( m_core == "Pic18" ) return new PicEeprom18( m_eMcu, name );
    return new PicEeprom( m_eMcu, name );
}

McuIntOsc* PicCreator::newIntOsc( QString name, QString type )
{
    return PicIntOsc::createIntOsc( m_eMcu, name, type );
}

McuPort* PicCreator::newMcuPort( QString name )
{
    return new PicPort( m_eMcu, name );
}

McuTimer* PicCreator::newTimer( QString name, int type )
{
    return PicTimer::createTimer( m_eMcu, name, type );
}

McuUsart* PicCreator::newUsart( QString name, int number )
{
    return new PicUsart( m_eMcu, name, number );
}

McuTwi* PicCreator::newTwi( QString name )
{
    return new PicTwi( m_eMcu, name );
}

McuSpi* PicCreator::newSpi( QString name )
{
    return new PicSpi( m_eMcu, name );
}

McuAdc* PicCreator::newAdc( QString name, int type )
{
    return PicAdc::createAdc( m_eMcu, name, type );
}

McuDac* PicCreator::newDac( QString name )
{
    return new PicDac( m_eMcu, name );
}

McuComp* PicCreator::newAcomp( QString name, int type )
{
    return PicComp::createComparator( m_eMcu, name, type );
}

McuVref* PicCreator::newVref( QString name )
{
        if( m_core == "Pic14e" ) return new PicVrefE( m_eMcu, name );

        return new PicVref( m_eMcu, name );
}

McuWdt* PicCreator::newWdt( QString name, int type )
{
    return PicWdt::createWdt( m_eMcu, name, type );
}

McuSleep* PicCreator::newSleep( QString name )
{
    return new PicSleep( m_eMcu, name );
}

Interrupt* PicCreator::newInterrupt( QString intName, uint16_t intVector )
{
    if     ( m_core == "Pic14" ) return new PicInterrupt( intName, intVector, m_eMcu );
    else if( m_core == "Pic14e") return new Pic14eInterrupt( intName, intVector, m_eMcu );
    else if( m_core == "Pic18" ) return new Pic18Interrupt( intName, intVector, m_eMcu );
    return nullptr;
}
