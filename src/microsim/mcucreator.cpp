/***************************************************************************
 *   Copyright (C) 2020 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QDomDocument>
#include <QDomElement>
#include <QFileInfo>
#include <QDebug>
#include <QObject>
#include <math.h>

#include "mcucreator.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "subcircuit.h"
#include "datautils.h"
#include "regwatcher.h"
#include "e_mcu.h"
#include "mcu.h"
#include "mcuport.h"
#include "ioport.h"
#include "mcupin.h"
#include "usarttx.h"
#include "usartrx.h"
#include "watcher.h"
#include "console.h"
#include "mcudac.h"
#include "mcuvref.h"

#include "mcueeprom.h"
#include "mcuintosc.h"
#include "mcutimer.h"
#include "mcuocunit.h"
#include "mcuicunit.h"
#include "mcuocm.h"
#include "mcuuart.h"
#include "mcuadc.h"
#include "mcucomparator.h"
#include "mcutwi.h"
#include "mcuspi.h"
#include "mcuwdt.h"
#include "mcusleep.h"
#include "mcuinterrupts.h"

// Cores
#include "scriptcpu.h"
#include "scriptport.h"
#include "scriptusart.h"
#include "scriptspi.h"
#include "scripttwi.h"
#include "scripttcp.h"
#include "scriptprop.h"
#include "scriptdisplay.h"

#include "utils.h"

QList<DisplayArea*> McuCreator::m_displays;
bool McuCreator::m_console;

QString McuCreator::m_core = "";
QString McuCreator::m_CompName = "";
QString McuCreator::m_basePath = "";
QString McuCreator::m_txRegName = "";
Mcu*    McuCreator::m_mcuComp = nullptr;
eMcu*   McuCreator::m_eMcu = nullptr;
McuTwi* McuCreator::m_twi = nullptr;
McuSpi* McuCreator::m_spi = nullptr;
bool    McuCreator::m_newStack;
QDomElement McuCreator::m_stackEl;
std::vector<ScriptPerif*> McuCreator::m_scriptPerif;
QMap<QString, McuCreator*> McuCreator::m_mcuCreators;

McuCreator* McuCreator::m_creator = nullptr;


McuCreator::McuCreator(){}
McuCreator::~McuCreator(){;}

int McuCreator::createMcu( Mcu* mcuComp, QString name )
{
    m_CompName = name;
    m_mcuComp  = mcuComp;
    m_newStack = false;
    m_console  = false;
    m_scriptPerif.clear();
    m_displays.clear();

    m_twi = nullptr;
    m_spi = nullptr;

    m_eMcu = &(mcuComp->m_eMcu);
    QString dataFile = mcuComp->m_dataFile;
    m_basePath = QFileInfo( dataFile ).absolutePath();
    dataFile   = QFileInfo( dataFile ).fileName();

    int error = processFile( dataFile );

    if( error == 0 ) m_mcuComp->setupMcu();

    return error;
}

void McuCreator::registerMcuCreator( QString corePrefix, McuCreator* creator )
{
    m_mcuCreators[corePrefix] = creator;
}

McuCreator* McuCreator::findMcuCreator( QString core )
{
    for( auto it = m_mcuCreators.cbegin(); it != m_mcuCreators.cend(); ++it )
    {
        if( core.startsWith( it.key() ) ) return it.value();
    }
    return nullptr;
}

IoPin* McuCreator::createResetPin( int angle, QPoint pos, QString id, int index, Component* parent )
{
    // m_creator is resolved in processFile() during Mcu creation, before setupMcu() loads the package pins
    if( m_creator ) return m_creator->newResetPin( angle, pos, id, index, parent );
    return new IoPin( angle, pos, id, index, parent, input );
}

IoPin* McuCreator::newResetPin( int angle, QPoint pos, QString id, int index, Component* parent )
{
    return new IoPin( angle, pos, id, index, parent, input );
}

Cpu8bits* McuCreator::createCore( eMcu* eMcu )
{
    if( m_core == "scripted" ) return new ScriptCpu( eMcu );
    else                            return new Mcu8bits( eMcu );
}

int McuCreator::processFile( QString fileName )
{
    fileName = m_basePath+"/"+fileName;
    QDomDocument domDoc = fileToDomDoc( fileName, "McuCreator::processFile" );
    if( domDoc.isNull() ) return 1;

    QDomElement root = domDoc.documentElement();

    QString tagName = root.tagName();

    if( tagName != "mcu" && tagName != "iou" && tagName != "mpu" && tagName != "parts")
    {
        QDomNode node = root.firstChild();

        while( !node.isNull() )
        {
            root = node.toElement();
            tagName = root.tagName();
            if( tagName == "mcu" || tagName == "mpu" || tagName == "iou" || tagName == "parts" ) break;
            node = node.nextSibling();
        }
    }

    if( root.hasAttribute("core") )
    {
        m_core = root.attribute("core");

        static McuCreator defaultCreator;
        m_creator = findMcuCreator( m_core );
        if( !m_creator ) m_creator = &defaultCreator;

        if( root.hasAttribute("data") )       m_creator->createDataMem( root.attribute("data").toUInt(0,0) );
        if( root.hasAttribute("eeprom") )     m_creator->createRomMem( root.attribute("eeprom").toUInt(0,0) );
        if( root.hasAttribute("prog") )       m_creator->createProgMem( root.attribute("prog").toUInt(0,0) );
        if( root.hasAttribute("progword") )   m_eMcu->m_wordSize = root.attribute("progword").toUInt(0,0);
        if( root.hasAttribute("progpage") )   m_eMcu->m_pgmPage = root.attribute("progpage").toUInt(0,0);
        if( root.hasAttribute("inst_cycle") ) m_eMcu->setInstCycle( root.attribute("inst_cycle").toDouble() );
        if( root.hasAttribute("cpu_cycle") )  m_eMcu->m_cPerTick = root.attribute("cpu_cycle").toDouble();
        if( root.hasAttribute("freq") )       m_mcuComp->m_uiFreq = root.attribute("freq").toDouble();
    }

    int error = 0;
    QDomNode node = root.firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();
        QString   part = el.tagName();

        if     ( part == "regblock" )   m_creator->createRegisters( &el );
        else if( part == "datablock" )  m_creator->createDataBlock( &el );
        else if( part == "progblock" )  m_creator->createProgBlock( &el );
        else if( part == "stack" )      { m_stackEl = el; m_newStack = true; }
        else if( part == "interrupts" ) m_creator->createInterrupts( &el );
        else if( part == "port" )       m_creator->createMcuPort( &el );
        else if( part == "mcuport" )    m_creator->createMcuPort( &el );
        else if( part == "ioport" )     m_creator->createIoPort( &el );
        else if( part == "timer" )      m_creator->createTimer( &el );
        else if( part == "ocm" )        m_creator->createOcm( &el );
        else if( part == "ccpunit" )    m_creator->createCcpUnit( &el );
        else if( part == "msspunit" )   m_creator->createMsspUnit( &el );
        else if( part == "usart" )      m_creator->createUsart( &el );
        else if( part == "twi" )        m_creator->createTwi( &el );
        else if( part == "spi" )        m_creator->createSpi( &el );
        else if( part == "tcp" )        m_creator->createTcp( &el );
        else if( part == "usi" )        m_creator->createUsi( &el );
        else if( part == "adc" )        m_creator->createAdc( &el );
        else if( part == "dac" )        m_creator->createDac( &el );
        else if( part == "comp" )       m_creator->createAcomp( &el );
        else if( part == "vref" )       m_creator->createVref( &el );
        else if( part == "wdt" )        m_creator->createWdt( &el );
        else if( part == "rom" )        m_creator->createEeprom( &el );
        else if( part == "sleep" )      m_creator->createSleep( &el );
        else if( part == "configwords") m_creator->createCfgWord( &el );
        else if( part == "intosc")      m_creator->createIntOsc( &el );
        else if( part == "display" )    m_creator->createDisplay( &el );
        else if( part == "console" )    m_console = true;

        else if( part == "include" )
        {
            error = processFile( el.attribute("file") );
            if( error ) return error;
        }
        node = node.nextSibling();
    }
    if( root.hasAttribute("core") )
    {
        m_eMcu->m_cpu = m_creator->createCore( m_eMcu );

        if( m_core == "scripted" )
        {
            ScriptCpu* cpu = (ScriptCpu*)m_eMcu->m_cpu;
            m_mcuComp->m_scripted = true;

            //if( root.attribute("linkable") == "true"
            // || root.attribute("linker"  ) == "true" )
            m_mcuComp->setScriptCpu( cpu );

            node = root.firstChild();
            while( !node.isNull() )
            {
                QDomElement e = node.toElement();
                QString  part = e.tagName();

                if( part == "propertygroup" )  // Properties in .mcu file
                {
                    SubCircuit* subC = Circuit::self()->getSubcircuit();
                    QString group = e.attribute("name");

                    QList<ComProperty*> mcuProps;
                    QList<ComProperty*> subProps;

                    QDomNode node = e.firstChild();
                    while( !node.isNull() )
                    {
                        QDomElement el = node.toElement();

                        if( el.tagName() == "property" )
                        {
                            QString name  = el.attribute("name");
                            QString label = el.attribute("label");
                            QString type  = el.attribute("type");
                            QString unit  = el.attribute("unit");

                            if( label.isEmpty() ) label = name;

                            ComProperty* p = cpu->addProperty( name, label, type, unit );

                            if( el.attribute("add") == "true" ) subProps.append( p );
                            else                                mcuProps.append( p );
                        }
                        node = node.nextSibling();
                    }
                    propGroup* pg = m_mcuComp->getPropGroup( group );
                    if( pg ){
                        for( ComProperty* p : mcuProps ) m_mcuComp->addProperty( group, p );
                    }
                    else m_mcuComp->addPropGroup( {group, mcuProps, 0} );

                    if( subC ){
                        pg = subC->getPropGroup( group );
                        if( pg ){
                            for( ComProperty* p : subProps ) subC->addProperty( group, p/*, false*/ ); // If false properties are saved but not set at circuit open
                        }
                        else subC->addPropGroup( {group, subProps, 0}/*, false*/ );
                    }
                }
                node = node.nextSibling();
            }
            cpu->setPeriferals( m_scriptPerif );

            cpu->setScriptFile( m_basePath+"/"+root.attribute("script") );
        }

        if( m_displays.size() )
        {
            m_eMcu->m_cpu->createWatcher();
            for( DisplayArea* display : m_displays )
            {
                m_eMcu->m_cpu->m_display = display;
                m_eMcu->m_cpu->getWatcher()->addWidget( display );
            }
        }
        if( m_console )
        {
            m_eMcu->m_cpu->createWatcher();
            m_eMcu->m_cpu->getWatcher()->addConsole();
        }
        if( m_newStack ) m_creator->createStack( &m_stackEl );
    }

    if( root.hasAttribute("clkpin") )
    {
        m_eMcu->m_clkPin = m_eMcu->getIoPin( root.attribute("clkpin") );
    }
    return 0;
}

void McuCreator::createProgMem( uint32_t size )
{
    m_eMcu->m_flashSize = size;
    m_eMcu->m_progMem.resize( size, progMemValue() );

}

void McuCreator::createDataMem( uint32_t size )
{
    m_eMcu->m_ramSize = size;
    m_eMcu->m_dataMem.resize( size, 0 );
    m_eMcu->m_addrMap.resize( size, 0xFFFF ); // Not Maped values = 0xFFFF -> don't exist
}

void McuCreator::createRomMem( uint32_t size )
{
    if( size == 0 ) return;

    m_eMcu->m_romSize = size;
    m_eMcu->m_eeprom.resize( size );
    m_eMcu->m_eeprom.fill( 0xFF );
}

void McuCreator::createEeprom( QDomElement* e )
{
    QString eepromName = e->attribute("name");
    McuEeprom* eeprom = newEeprom( eepromName );

    if( !eeprom ) return;

    m_eMcu->addModule( eeprom );

    setConfigRegs( e, eeprom );

    if( e->hasAttribute("dataregs") ){
        QStringList regs = e->attribute("dataregs").split(",");
        eeprom->m_dataReg = m_eMcu->getReg( regs.value(0) );
    }

    if( e->hasAttribute("addressreg") )
    {
        QStringList regs = e->attribute("addressreg").split(",");
        QString lowByte  = regs.value(0);
        QString highByte = regs.value(1);

        if( !lowByte.isEmpty() ){
            eeprom->m_addressL = m_eMcu->getReg( lowByte );
            watchRegNames( lowByte, R_WRITE, eeprom, &McuEeprom::addrWriteL, m_eMcu );
        }
        if( !highByte.isEmpty() ){
            eeprom->m_addressH = m_eMcu->getReg( highByte );
            watchRegNames( highByte, R_WRITE, eeprom, &McuEeprom::addrWriteH, m_eMcu );
    }   }
    setInterrupt( e->attribute("interrupt"), eeprom );
}

void McuCreator::createDataBlock( QDomElement* d )
{
    uint16_t datStart = d->attribute("start").toUInt(0,0);
    uint16_t datEnd   = d->attribute("end").toUInt(0,0);
    uint16_t mapTo    = datStart;

    if( datEnd >= m_eMcu->m_ramSize )
    {
        qDebug() << "McuCreator::createDataBlock  ERROR creating DataBlock";
        qDebug() << "dataMemSize  = " << m_eMcu->m_ramSize;
        qDebug() << "dataBlockEnd = " << datEnd;
        return;
    }
    if( d->hasAttribute("mapto") ) mapTo = d->attribute("mapto").toUInt(0,0);

    for( int i=datStart; i<=datEnd; ++i )
    {
        if( m_eMcu->m_addrMap.at(i) == 0xFFFF ) m_eMcu->m_addrMap.at(i) = mapTo; // Don't overwrite previous values
        mapTo++;
    }
    getRegisters( d );
}

void McuCreator::createRegisters( QDomElement* e )
{
    uint16_t regStart = e->attribute("start").toUInt(0,0);
    uint16_t regEnd   = e->attribute("end").toUInt(0,0);
    uint16_t offset   = e->attribute("offset").toUInt(0,0);

    if( regEnd >= m_eMcu->m_ramSize )
    {
        qDebug() << "McuCreator::createRegisters  ERROR creating Registers";
        qDebug() << "dataMemSize  = " << m_eMcu->m_ramSize;
        qDebug() << "RegistersEnd = " << regEnd;
        return;
    }
    if( regStart < m_eMcu->m_regStart ) m_eMcu->m_regStart = regStart;
    if( regEnd   > m_eMcu->m_regEnd )
    {
        m_eMcu->m_regEnd = regEnd;
        m_eMcu->m_regMask.resize( regEnd+1, 0xFF );
    }
    for( int i=regStart; i<=regEnd; ++i )
        if( m_eMcu->m_addrMap.at(i) == 0xFFFF ) m_eMcu->m_addrMap.at(i) = i; // Don't overwrite previous values

    getRegisters( e, offset );
}

void McuCreator::getRegisters( QDomElement* e, uint16_t offset )
{
    QString stReg;
    if( e->hasAttribute("streg") ) stReg = e->attribute("streg");

    QDomNode node = e->firstChild();
    while( !node.isNull() ) // Create Registers
    {
        QDomElement el = node.toElement();

        if( el.tagName() == "register" )
        {
            QString  regName = el.attribute("name");
            uint16_t regAddr = el.attribute("addr").toUInt(0,0)+offset;

            if( regAddr >= m_eMcu->m_ramSize )
            {
                qDebug() << "McuCreator::getRegisters  ERROR creating Register"<< regName ;
                qDebug() << "dataMemSize  = " << m_eMcu->m_ramSize;
                qDebug() << "Register Address = " << regAddr<<"\n";
            }
            else{
                uint8_t resetVal = el.attribute("reset").toUInt(0,2);
                QString    wMask = el.attribute("mask");
                QString     bits = el.attribute("bits");

                if( !wMask.isEmpty() )
                {
                    if( regAddr >= m_eMcu->m_regMask.size() )
                    {
                        qDebug() << "McuCreator::getRegisters  ERROR creating Register Mask"<< regName ;
                        qDebug() << "regMask Size  = " << m_eMcu->m_regMask.size();
                        qDebug() << "Register Address = " << regAddr<<"\n";
                    }
                    else m_eMcu->m_regMask.at(regAddr) = wMask.toUInt(0,2);
                }
                m_eMcu->m_addrMap.at(regAddr) = regAddr;

                regInfo_t regInfo = { regAddr, resetVal/*, writeMask*/ };
                m_eMcu->m_regInfo.insert( regName, regInfo );

                if( !bits.isEmpty() )                    // Create bitMasks
                {
                    QString bitName;
                    QStringList bitList = bits.split(",");
                    for( int i=0; i<bitList.size(); ++i )
                    {
                        bitName = bitList.value( i );
                        if( bitName == "0" ) continue;

                        for( QString alias : bitName.split("|") ) // Bit name variations: alias first used bit name
                        {                                         // Example tiny WDTCR.WDTIE is 328 WDTCSR.WDIE
                            m_eMcu->m_bitMasks.insert( alias, 1<<i );
                            m_eMcu->m_bitRegs.insert( alias, regAddr );
                    }   }
                    if( !stReg.isEmpty() && ( regName == stReg ) ) // Status Register
                    {
                        m_eMcu->m_sregAddr = regAddr;
                        m_eMcu->setStatusBits( bitList );
                    }
                }
            }
        }
        else if( el.tagName() == "mapped" )
        {
            uint16_t regAddr = el.attribute("addr").toUInt(0,0)+offset;
            uint16_t mapTo   = el.attribute("mapto").toUInt(0,0);
            m_eMcu->m_addrMap.at(regAddr) = mapTo;
        }
        node = node.nextSibling();
}   }

void McuCreator::createProgBlock( QDomElement* p )
{
    QDomNode node = p->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();
        if( el.tagName() == "progval" )
        {
            uint16_t addr  = el.attribute("addr").toUInt(0,0);
            uint16_t value = el.attribute("value").toUInt(0,0);

            if( addr >= m_eMcu->m_flashSize )
            {
                qDebug() << "McuCreator::createProgBlock  ERROR writing Program Memory";
                qDebug() << "Address:" << addr << "> PMG End:" << m_eMcu->m_flashSize;
            }
            else m_eMcu->setFlashValue( addr, value );
        }
        node = node.nextSibling();
}   }

void McuCreator::createIntOsc( QDomElement* p )
{
    QString name = p->attribute("name");
    QString type = p->attribute("type");

    McuIntOsc* intOsc = newIntOsc( name, type );

    if( !intOsc ) intOsc = new McuIntOsc( m_eMcu, "intOsc");

    m_eMcu->addModule( intOsc );
    m_eMcu->m_intOsc = intOsc;

    setConfigRegs( p, intOsc );

    if( p->hasAttribute("clockpins") )
    {
        QStringList pins = p->attribute("clockpins").split(",");
        for( int i=0; i<pins.size(); ++i )
            m_eMcu->m_intOsc->setPin( i, m_eMcu->getMcuPin( pins.value(i) ) );
    }
    if( p->hasAttribute("clockoutpin") )
    {
        m_eMcu->m_intOsc->setPin( 2, m_eMcu->getMcuPin( p->attribute("clockoutpin") ) );
    }
}

void McuCreator::createIoPort( QDomElement* p )
{
    QString name = p->attribute("name");

    IoPort* port = new IoPort( name );
    m_eMcu->m_ioPorts.insert( name, port );

    port->createPins( m_mcuComp, p->attribute("pins"), 0xFFFFFFFF );
}

void McuCreator::createMcuPort( QDomElement* p )
{
    QString name = p->attribute("name");

    McuPort* port = newMcuPort( name );

    if( !port )
    {
        if( p->hasAttribute("type") && ( p->attribute("type") == "scripted" ))
        {
            port = new ScriptPort( m_eMcu, name );
            ScriptPort* sPort = (ScriptPort*)port;
            sPort->setScriptFile( m_basePath+"/"+p->attribute("script"));
        }
        else port = new McuPort( m_eMcu, name );
    }

    m_eMcu->m_mcuPorts.insert( name, port );
    m_eMcu->addModule( port );

    uint32_t pinMask=0xFFFFFFFF;
    if( p->hasAttribute("pinmask") ) pinMask = p->attribute("pinmask").toUInt( 0, 2 );
    port->createPins( m_mcuComp, p->attribute("pins"), pinMask );

    setConfigRegs( p, port );

    if( p->hasAttribute("resetpin") )
        m_mcuComp->m_portRstPin = port->getPin( p->attribute("resetpin") );

    QString Oreg = "";
    if( p->hasAttribute( "outreg" ) )
    {
        QStringList outRegList = p->attribute( "outreg" ).split(",");
        Oreg = outRegList.first();
        for( QString outReg : outRegList )
        {
            uint16_t addr = m_eMcu->getRegAddress( outReg );
            port->m_outAddr = addr;
            port->m_outReg  = m_eMcu->getReg( outReg );
            watchRegNames( outReg, R_WRITE, port, &McuPort::outChanged, m_eMcu );
    }   }
    if( p->hasAttribute( "inreg" ) ) // Connect to PORT In Register
    {
        QString inReg = p->attribute( "inreg" );
        uint16_t inAddr = m_eMcu->getRegAddress( inReg );
        port->m_inAddr = inAddr;
        port->m_inReg  = m_eMcu->getReg( inReg );
        connectPortInReg( port, inAddr );
    }
    else if( !Oreg.isEmpty() ) watchRegNames( Oreg, R_READ, port, &McuPort::readPort, m_eMcu ); // No Input register, read pin states

    if( p->hasAttribute( "dirreg" ) ) // Connect to PORT Dir Register
    {
        QString dirreg = p->attribute( "dirreg" );
        if( dirreg.startsWith("!") )
        {
            port->m_dirInv = true;
            dirreg.remove( 0, 1 );
        }
        uint16_t addr = m_eMcu->getRegAddress( dirreg );
        port->m_dirAddr = addr;
        port->m_dirReg  = m_eMcu->getReg( dirreg );
        watchRegNames( dirreg, R_WRITE, port, &McuPort::dirChanged, m_eMcu );
    }
    if( p->hasAttribute("outmask") ) // Permanent Outputs
    {
        uint outMask = p->attribute("outmask").toUInt( 0, 2 );
        for( int i=0; i<port->m_numPins; ++i )
            port->m_pins[i]->m_outMask = outMask & 1<<i;
    }
    if( p->hasAttribute("inpmask") ) // Permanent Inputs
    {
        uint inpMask = p->attribute("inpmask").toUInt( 0, 2 );
        for( int i=0; i<port->m_numPins; ++i )
            port->m_pins[i]->m_inpMask = inpMask & 1<<i;
    }
    if( p->hasAttribute("pullups") )
    {
        QString pullups = p->attribute( "pullups" );
        bool ok = false;
        uint pullup = pullups.toUInt( &ok, 2 );
        if( ok ){
            for( int i=0; i<port->m_numPins; ++i )          // Permanent Pullups
                port->m_pins[i]->m_puMask = pullup & 1<<i;
        }else{
            if( m_eMcu->regExist( pullups ) )
                watchRegNames( pullups, R_WRITE, port, &McuPort::setPullups, m_eMcu );
            else{
                if( pullups.startsWith("!") ){
                    pullups = pullups.remove( 0,1 );
                    watchBitNames( pullups, R_WRITE, port, &McuPort::clearAllPullups, m_eMcu );
                }
                else watchBitNames( pullups, R_WRITE, port, &McuPort::setAllPullups, m_eMcu );
            }
        }
    }
    if( p->hasAttribute("opencol") ) // OPen Drain
    {
        uint opencol = p->attribute("opencol").toUInt( 0, 2 );
        for( int i=0; i<port->m_numPins; ++i )
            if( opencol & 1<<i ) port->m_pins[i]->m_openColl = true;
    }
    QDomNode node = p->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();

        if( el.tagName() == "interrupt" )
        {
            setInterrupt( el.attribute("name"), port );  // Pin change interrupt

            if( el.hasAttribute("mask") )
            {
                QString mask = el.attribute( "mask" );
                bool ok = false;
                int bits = mask.toInt( &ok,2 );
                port->rstIntMask( !ok );
                if( ok ) port->setIntMask( bits ); // Hardcode Interrupt to Pin
                else                               // Interrupt controlled by register
                {
                    watchRegNames( mask, R_WRITE, port, &McuPort::intChanged, m_eMcu );
                }
            }
            else if(  el.hasAttribute("bitmask") )
            {
                QString bitNames = el.attribute( "bitmask" );
                port->m_intBits = getRegBits( bitNames, m_eMcu );
                watchBitNames( bitNames, R_WRITE, port, &McuPort::intChanged, m_eMcu );
            }
        }
        else if( el.tagName() == "extint" )
        {
            QString intName = el.attribute("name");
            Interrupt* inte = m_eMcu->m_interrupts.m_intList.value( intName );

            McuPin* pin = port->getPin( el.attribute("pin") );
            if( pin ) pin->m_extInt = inte;

            if( el.hasAttribute("configbits") )
            {
                QString configBits = el.attribute("configbits");
                watchBitNames( configBits, R_WRITE, pin, &McuPin::ConfExtInt, m_eMcu );
                if( pin ) pin->m_extIntBits = getRegBits( configBits, m_eMcu );
        }   }
        node = node.nextSibling();
}   }

void McuCreator::createTimer( QDomElement* t )
{
    QString timerName = t->attribute("name");
    int type = t->attribute("type").toInt();

    McuTimer* timer = newTimer( timerName, type );

    if( !timer ) { qDebug() << "Error creating Timer"<< timerName; return; }

    m_eMcu->m_timerList.insert( timerName, timer );
    m_eMcu->addModule( timer );

    setConfigRegs( t, timer );

    if( t->hasAttribute("counter") )
    {
        QStringList regs = t->attribute("counter").split(",");
        QString lowByte  = regs.value(0);
        QString highByte = regs.value(1);

        if( !lowByte.isEmpty() ){
            timer->m_countL = m_eMcu->getReg( lowByte );
            watchRegNames( lowByte, R_WRITE, timer, &McuTimer::countWriteL, m_eMcu );
            watchRegNames( lowByte, R_READ,  timer, &McuTimer::updtCount, m_eMcu );
        }
        if( !highByte.isEmpty() ){
            timer->m_countH = m_eMcu->getReg( highByte );
            watchRegNames( highByte, R_WRITE, timer, &McuTimer::countWriteH, m_eMcu );  // Low byte triggers read/write operations
            watchRegNames( highByte, R_READ,  timer, &McuTimer::updtCount, m_eMcu );
    }   }
    if( t->hasAttribute("enable") )
    {
        QString enable = t->attribute("enable");
        watchBitNames( enable, R_WRITE, timer, &McuTimer::enable, m_eMcu );
    }

    if( t->hasAttribute("clockpin") )
    {
        QStringList pinList = t->attribute("clockpin").split(",");
        timer->setClockPins( pinList );
    }

    QString topReg0 = "";
    if( t->hasAttribute("topreg0") ) /// Still done in AvrTimer16bit
    {
        topReg0 = t->attribute("topreg0");
        QStringList list = topReg0.split(",");

        timer->m_topReg0L = m_eMcu->getReg( list.value(0) );
        watchRegNames( topReg0, R_WRITE, timer, &McuTimer::topReg0Changed, m_eMcu );

        if( list.size() > 1 ) timer->m_topReg0H = m_eMcu->getReg( list.value(1) );
    }
    setInterrupt( t->attribute("interrupt"), timer );
    setPrescalers( t->attribute("prescalers"), timer );
    if( t->hasAttribute("prselect") ) timer->m_prSelBits = getRegBits( t->attribute("prselect"), m_eMcu );

    QDomNode node = t->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();

        if( el.tagName() == "ocunit" )
        {
            QString ocName = el.attribute("name");
            McuOcUnit* ocUnit = newOcUnit( ocName );
            if( !ocUnit ) { node = node.nextSibling(); continue; }

            timer->addOcUnit( ocUnit );
            ocUnit->m_timer = timer;
            ocUnit->m_ocPin = m_eMcu->getMcuPin( el.attribute("pin") );

            QStringList regs = el.attribute("ocreg").split(",");
            QString lowByte = regs.value(0);
            QString highByte =regs.value(1);

            if( !lowByte.isEmpty() ){
                uint8_t* ocRegL = m_eMcu->getReg( lowByte );
                ocUnit->m_ocRegL = ocRegL;
                if( topReg0 == "" && ocName.endsWith("A") ) // OCRA managed in Timer
                {
                    timer->m_topReg0L = ocRegL;
                    watchRegNames( lowByte, R_WRITE, timer, &McuTimer::topReg0Changed, m_eMcu );
                }
                else watchRegNames( lowByte, R_WRITE, ocUnit, &McuOcUnit::ocrWriteL, m_eMcu );
            }
            if( !highByte.isEmpty() ){
                uint8_t* ocRegH = m_eMcu->getReg( highByte );
                ocUnit->m_ocRegH = ocRegH;
                if( ocName.endsWith("A") ) timer->m_topReg0H = ocRegH;
                /// Low byte triggers red/write operations
                watchRegNames( highByte, R_WRITE, ocUnit, &McuOcUnit::ocrWriteH, m_eMcu );
            }
            if( el.hasAttribute("bits") ) // This doesn't watch register, configure must be called from Timer
            {
                ocUnit->m_configBitsA = getRegBits( el.attribute("bits"), m_eMcu );
            }
            else setConfigRegs( &el, ocUnit );

            setInterrupt( el.attribute("interrupt"), ocUnit );
        }
        else if( el.tagName() == "icunit" )
        {
            QString icName = el.attribute("name");
            McuIcUnit* icUnit = newIcUnit( icName );
            if( !icUnit ) { node = node.nextSibling(); continue; }

            timer->m_ICunit = icUnit;
            icUnit->m_timer = timer;
            icUnit->m_icPin = m_eMcu->getMcuPin( el.attribute("pin") );

            QStringList regs = el.attribute("icreg").split(",");
            if( !regs.isEmpty() ) icUnit-> m_icRegL = m_eMcu->getReg( regs.value(0) );
            if( !regs.isEmpty() ) icUnit-> m_icRegH = m_eMcu->getReg( regs.value(1) );

            if( el.hasAttribute("bits") )
            {
                QString configBits = el.attribute("bits");
                watchBitNames( configBits, R_WRITE, icUnit, &McuIcUnit::configure, m_eMcu );
            }
            setInterrupt( el.attribute("interrupt"), icUnit );
        }
        node = node.nextSibling();
}   }

void McuCreator::createOcm( QDomElement* e )
{
    QString name = e->attribute("name");

    McuOcm* ocm = newOcm( name );
    if( !ocm ) return;

    m_eMcu->addModule( ocm );
    setConfigRegs( e, ocm );

    QStringList ocunits = e->attribute("ocunits").split(",");
    for( int i=0; i<2; i++ )
    {
        QString ocunit = ocunits.takeFirst();
        McuTimer* timer = m_eMcu->getTimer("TIMER"+ocunit.mid( 2, 1) );

        McuOcUnit* ocUnit = timer->getOcUnit( ocunit );
        ocUnit->m_ocm = ocm;
        if( i == 0 ) ocm->m_OC1 = ocUnit;
        else         ocm->m_OC2 = ocUnit;
    }
}

void McuCreator::createUsart( QDomElement* u )
{
    QString name = u->attribute( "name" );
    int   number = u->attribute( "number" ).toInt();

    QString core = m_core;
    if( u->hasAttribute("core") ) core = u->attribute("core");

    McuUsart* usartM = nullptr;
    McuCreator* creator = findMcuCreator( core );
    if( creator ) usartM = creator->newUsart( name, number );

    if( core == "scripted"){
        ScriptUsart* su = new ScriptUsart( m_eMcu, name, number );
        usartM = su;
        m_scriptPerif.push_back( su );
    }
    if( !usartM ) return;

    m_eMcu->m_transModules.emplace_back( usartM );
    m_eMcu->addModule( usartM );

    setConfigRegs( u, usartM );
    setInterrupt( u->attribute("interrupt"), usartM );

    QDomNode node = u->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();

        if( el.tagName() == "trunit" )
        {
            UartTR* trUnit = nullptr;
            QString type = el.attribute( "type" );
            if( type == "tx" )
            {
                trUnit = usartM->m_sender;
                m_txRegName = el.attribute( "register" );
                watchRegNames( m_txRegName, R_WRITE, usartM, &McuUsart::sendByte, m_eMcu );
            }
            else if( type == "rx" )
            {
                trUnit = usartM->m_receiver;
                QString regName = el.attribute( "register" );
                if( regName.isEmpty() ) regName = m_txRegName; // Tx and rx using the same register
                watchRegNames( regName, R_READ, usartM, &McuUsart::readByte, m_eMcu );
            }
            if( trUnit )
            {
                setConfigRegs( &el, trUnit );

                QStringList pinNames = el.attribute( "pin" ).split(",");
                QList<IoPin*> pinList;
                for( QString pinName : pinNames ) pinList.append( m_eMcu->getIoPin( pinName ) );
                trUnit->setPins( pinList );

                if( el.hasAttribute("enable") )
                {
                    QString enable = el.attribute( "enable" );
                    watchBitNames( enable, R_WRITE, trUnit, &UartTR::enable, m_eMcu );
                }
                setInterrupt( el.attribute("interrupt"), trUnit );
            }
        }
        node = node.nextSibling();
}   }

void McuCreator::createAdc( QDomElement* e )
{
    QString name = e->attribute( "name" );
    int type = e->attribute("type").toInt();

    McuAdc* adc = newAdc( name, type );
    if( !adc ) return;

    m_eMcu->addModule( adc );

    setConfigRegs( e, adc );

    if( e->hasAttribute("bits") )
    {
        bool ok = false;
        adc->m_bits = e->attribute("bits").toInt( &ok );
        if( ok ) adc->m_maxValue = pow( 2, adc->m_bits )-1;
    }
    if( e->hasAttribute("dataregs") )
    {
        QStringList regs = e->attribute("dataregs").split(",");
        QString lowByte  = regs.value(0);
        QString highByte = regs.value(1);

        if( !lowByte.isEmpty() )  adc->m_ADCL = m_eMcu->getReg( lowByte );
        if( !highByte.isEmpty() ) adc->m_ADCH = m_eMcu->getReg( highByte );
    }
    if( e->hasAttribute("multiplex") )
    {
        QString configRegs = e->attribute("multiplex");
        watchRegNames( configRegs, R_WRITE, adc, &McuAdc::setChannel, m_eMcu );
    }
    if( e->hasAttribute("interrupt") )
    {
        setInterrupt( e->attribute("interrupt"), adc );
    }
    if( e->hasAttribute("prescalers") )
    {
        setPrescalers( e->attribute("prescalers"), adc );
    }

    QStringList pins = e->attribute("adcpins").remove(" ").split(",");
    for( QString pinName : pins )
    {
        McuPin* pin = m_eMcu->getMcuPin( pinName );
        if( pin ) adc->m_adcPin.emplace_back( pin );
    }
    if( e->hasAttribute("vrefpins") )
    {
        pins = e->attribute("vrefpins").remove(" ").split(",");
        for( QString pinName : pins )
        {
            McuPin* pin = m_eMcu->getMcuPin( pinName );
            if( pin ) adc->m_refPin.emplace_back( pin );
    }   }
}

void McuCreator::createDac( QDomElement* e )
{
    QString name = e->attribute( "name" );
    McuDac* dac = newDac( name );
    if( !dac ) return;

    m_eMcu->addModule( dac );

    setConfigRegs( e, dac );

    if( e->hasAttribute("dacreg") )
    {
        QString dacReg = e->attribute("dacreg");
        dac->m_dacReg = m_eMcu->getReg( dacReg );
        watchRegNames( dacReg, R_WRITE, dac, &McuDac::outRegChanged, m_eMcu );
    }
    if( e->hasAttribute("pins") )
    {
        QStringList pins = e->attribute("pins").remove(" ").split(",");
        for( QString pinName : pins )
        {
            McuPin* pin = m_eMcu->getMcuPin( pinName );
            if( pin ) dac->m_pins.emplace_back( pin );
    }   }
}

void McuCreator::createAcomp( QDomElement* e )
{
    QString name = e->attribute( "name" );
    int type = e->attribute("type").toInt();

    McuComp* comp = newAcomp( name, type );
    if( !comp ) return;

    m_eMcu->addModule( comp );
    m_eMcu->m_comparator = comp;
    setConfigRegs( e, comp );

    QStringList pins = e->attribute( "pins" ).split(",");
    for( QString pinName : pins )
    {
        McuPin* pin = m_eMcu->getMcuPin( pinName );
        if( pin ) comp->m_pins.emplace_back( pin );
    }
    setInterrupt( e->attribute("interrupt"), comp );
}

void McuCreator::createVref( QDomElement* e )
{
    QString name = e->attribute( "name" );
    McuVref* vref = newVref( name );

    if( !vref ) return;

    m_eMcu->addModule( vref );
    m_eMcu->m_vrefModule = vref;

    setConfigRegs( e, vref );

    if( e->hasAttribute("pinout") )
        vref->m_pinOut = m_eMcu->getMcuPin( e->attribute("pinout") );
}

void McuCreator::createTwi( QDomElement* e )
{
    QString name = e->attribute( "name" );

    m_twi = newTwi( name );

    if( m_core == "scripted"){
        ScriptTwi* twi = new ScriptTwi( m_eMcu, name );
        m_twi = twi;
        m_scriptPerif.push_back( twi );
    }
    if( !m_twi ) return;

    m_eMcu->addModule( m_twi );
    m_eMcu->m_transModules.emplace_back( m_twi );

    setConfigRegs( e, m_twi );

    if( e->hasAttribute("dataregs") )
    {
        QString dataReg = e->attribute("dataregs");
        m_twi->m_dataReg = m_eMcu->getReg( dataReg );
        watchRegNames( dataReg, R_WRITE, m_twi, &McuTwi::writeTwiReg, m_eMcu );
        watchRegNames( dataReg, R_READ, m_twi, &McuTwi::readTwiReg, m_eMcu );
    }
    if( e->hasAttribute("addressreg") )
    {
        QString addrReg = e->attribute("addressreg");
        m_twi->m_addrReg = m_eMcu->getReg( addrReg );
        watchRegNames( addrReg, R_WRITE, m_twi, &McuTwi::writeAddrReg, m_eMcu );
    }
    if( e->hasAttribute("statusreg") )
    {
        QString statReg = e->attribute("statusreg");
        m_twi->m_statReg = m_eMcu->getReg( statReg );
        watchRegNames( statReg, R_WRITE, m_twi, &McuTwi::writeStatus, m_eMcu );
    }
    setInterrupt( e->attribute("interrupt"), m_twi );
    setPrescalers( e->attribute("prescalers"), m_twi );

    QStringList pins = e->attribute("pins").remove(" ").split(",");
    m_twi->setSdaPin( m_eMcu->getIoPin( pins.value(0) ) );
    m_twi->setSclPin( m_eMcu->getIoPin( pins.value(1) ) );
}

void McuCreator::createSpi( QDomElement* e )
{
    QString name = e->attribute( "name" );

    m_spi = newSpi( name );
    if( m_core == "scripted"){
        ScriptSpi* su = new ScriptSpi( m_eMcu, name );
        m_spi = su;
        m_scriptPerif.push_back( su );
    }
    if( !m_spi ) return;

    m_eMcu->addModule( m_spi );
    m_eMcu->m_transModules.emplace_back( m_spi );

    setConfigRegs( e, m_spi );

    if( e->hasAttribute("dataregs") )
    {
        QString dataReg = e->attribute("dataregs");
        m_spi->m_dataReg = m_eMcu->getReg( dataReg );
        watchRegNames( dataReg, R_WRITE, m_spi, &McuSpi::writeSpiReg, m_eMcu );
    }
    if( e->hasAttribute("statusreg") )
    {
        QString statReg = e->attribute("statusreg");
        m_spi->m_statReg = m_eMcu->getReg( statReg );
        watchRegNames( statReg, R_WRITE, m_spi, &McuSpi::writeStatus, m_eMcu );
    }
    setInterrupt(  e->attribute("interrupt") , m_spi );
    setPrescalers( e->attribute("prescalers"), m_spi );

    QStringList pins = e->attribute("pins").remove(" ").split(",");
    m_spi->setMosiPin( m_eMcu->getIoPin( pins.value(0) ) );
    m_spi->setMisoPin( m_eMcu->getIoPin( pins.value(1) ) );
    m_spi->setSckPin(  m_eMcu->getIoPin( pins.value(2) ) );
    m_spi->setSsPin(   m_eMcu->getIoPin( pins.value(3) ) );
}

void McuCreator::createTcp( QDomElement* e )
{
    QString name = e->attribute( "name" );

    if( m_core == "scripted"){
        ScriptTcp* su = new ScriptTcp( m_eMcu, name );
        m_scriptPerif.push_back( su );
        m_eMcu->m_transModules.emplace_back( su );
        /// mcu->addModule( su );
    }
    else return;
}

void McuCreator::createWdt( QDomElement* e )
{
    QString name = e->attribute( "name" );
    int type = e->attribute("type").toInt();

    McuWdt* wdt = newWdt( name, type );
    if( !wdt ) return;

    m_eMcu->addModule( wdt );
    m_eMcu->m_wdt = wdt;

    setConfigRegs( e, wdt );
    setInterrupt( e->attribute("interrupt"), wdt );
    setPrescalers( e->attribute("prescalers"), wdt );
}

void McuCreator::createSleep( QDomElement* e )
{
    QString name = e->attribute( "name" );
    McuSleep* sleep = newSleep( name );
    if( !sleep ) return;

    m_eMcu->addModule( sleep );
    m_eMcu->m_sleepModule = sleep;

    setConfigRegs( e, sleep );
}

void McuCreator::createDisplay( QDomElement* e )
{
    QString name = e->attribute("name");

    int width  = e->attribute("width").toInt();
    int height = e->attribute("height").toInt();

    DisplayArea* display = nullptr;
    if( m_core == "scripted" )
    {
        ScriptDisplay* d = new ScriptDisplay( width, height, name, nullptr );
        m_scriptPerif.push_back( d );
        display = d;
    }
    else display = new DisplayArea( width, height, name, nullptr );

    if( e->hasAttribute("scale") ){
        double scale = e->attribute("scale").toDouble();
        display->setMonitorScale( scale );
    }
    if( e->hasAttribute("monitorscale") ){
        double scale = e->attribute("monitorscale").toDouble();
        display->setMonitorScale( scale );
    }
    if( e->hasAttribute("margins") ) m_mcuComp->setMargins( e->attribute("margins") );

    bool embed = e->attribute("embeed") == "true";
    display->setEmbed( embed );
    if( embed ) m_mcuComp->setBackData( display->getBackData() ); // Display in Package
    else        m_displays.append( display );                     // Display in Mcu Monitor
}

void McuCreator::createStack( QDomElement* s )
{
    QStringList spRegs = s->attribute("spreg").split(",");
    m_eMcu->m_cpu->m_spl = m_eMcu->getReg( spRegs.value(0) );
    if( spRegs.size() > 1 )
        m_eMcu->m_cpu->m_sph = m_eMcu->getReg( spRegs.value(1) );

    QString inc = s->attribute("increment");

    m_eMcu->m_cpu->m_spPre = inc.contains("pre");
    m_eMcu->m_cpu->m_spInc = inc.contains("inc") ? 1:-1;
}

void McuCreator::createInterrupts( QDomElement* i )
{
    QString enable = i->attribute("enable");
    if( !enable.isEmpty() )
    {
        m_eMcu->m_interrupts.m_enGlobalFlag = getRegBits( enable, m_eMcu );
        watchBitNames( enable, R_WRITE, m_eMcu, &eMcu::enableInterrupts, m_eMcu );
    }
    QDomNode node = i->firstChild();
    while( !node.isNull() )
    {
        QDomElement el = node.toElement();
        if( el.tagName() == "interrupt" ) createInterrupt( &el );
        node = node.nextSibling();
}   }

void McuCreator::watchIntFlag( Interrupt* iv, QString flag )
{
    watchBitNames( flag, R_WRITE, iv, &Interrupt::flagCleared, m_eMcu );
}

void McuCreator::createInterrupt( QDomElement* el )
{
    QString  intName = el->attribute("name");
    if( intName.isEmpty() ) return;

    uint16_t intVector  = el->attribute("vector").toUInt(0,0);

    Interrupt* iv = newInterrupt( intName, intVector );

    if( !iv ) iv = new Interrupt( intName, intVector, m_eMcu );

    m_eMcu->m_interrupts.m_intList.insert( intName, iv );
    iv->m_interrupts = &(m_eMcu->m_interrupts);

    QString enable = el->attribute("enable");
    if( !enable.isEmpty() ) watchBitNames( enable, R_WRITE, iv, &Interrupt::enableFlag, m_eMcu );

    QString intFlag = el->attribute("flag");
    iv->m_flagMask = m_eMcu->m_bitMasks.value( intFlag );
    iv->m_flagReg  = m_eMcu->m_bitRegs.value( intFlag );

    QString intPrio = el->attribute("priority");
    bool ok = false;
    uint8_t prio = intPrio.toUInt(&ok,0);

    if( ok ) iv->setPriority( prio );
    else     watchBitNames( intPrio, R_WRITE, iv, &Interrupt::setPriority, m_eMcu );

    watchIntFlag( iv, intFlag );
    if( el->hasAttribute("clear") ) // If clear="1" Clear flag by writting 1 to it
    {
        uint8_t val = el->attribute("clear").toUInt();
        if( val ) watchRegister( iv->m_flagReg, R_WRITE, iv, &Interrupt::writeFlag, m_eMcu );
    }
    if( el->hasAttribute("autoclear") ) // If autoclear="0" deactivate autoclear
    {
        uint8_t val = el->attribute("autoclear").toUInt();
        if( val ) iv->m_autoClear = true;
        else      iv->m_autoClear = false;
    }
    if( el->hasAttribute("pin") )
    {
        iv->m_intPin = m_eMcu->getIoPin( el->attribute("pin") );
    }
    if( el->hasAttribute("wakeup") )
    {
        iv->m_wakeup = el->attribute("wakeup").toUInt( 0, 2 );
}   }

void McuCreator::setInterrupt( QString intName, McuModule* module )
{
    if( intName.isEmpty() ) return;
    Interrupt* inte = m_eMcu->m_interrupts.m_intList.value( intName );
    if( !inte ) qDebug() << "    Error: Interrupt not found: " << intName << Qt::endl;
    module->setInterrupt( inte );
}

void McuCreator::setConfigRegs( QDomElement* u, McuModule* module )
{
    if( u->hasAttribute("configregsA") )
    {
        QString regs = u->attribute("configregsA");
        watchRegNames( regs, R_WRITE, module, &McuModule::configureA, m_eMcu );
    }
    if( u->hasAttribute("configregsB") )
    {
        QString regs = u->attribute("configregsB");
        watchRegNames( regs, R_WRITE, module, &McuModule::configureB, m_eMcu );
    }
    if( u->hasAttribute("configregsC") )
    {
        QString regs = u->attribute("configregsC");
        watchRegNames( regs, R_WRITE, module, &McuModule::configureC, m_eMcu );
    }
    if( u->hasAttribute("configbitsA") )
    {
        QString configBits = u->attribute("configbitsA");
        watchBitNames( configBits, R_WRITE, module, &McuModule::configureA, m_eMcu );
        module->m_configBitsA = getRegBits( configBits, m_eMcu );
    }
    if( u->hasAttribute("configbitsB") )
    {
        QString configBits = u->attribute("configbitsB");
        watchBitNames( configBits, R_WRITE, module, &McuModule::configureB, m_eMcu );
        module->m_configBitsB = getRegBits( configBits, m_eMcu );
    }
    if( u->hasAttribute("configbitsC") )
    {
        QString configBits = u->attribute("configbitsC");
        watchBitNames( configBits, R_WRITE, module, &McuModule::configureC, m_eMcu );
        module->m_configBitsC = getRegBits( configBits, m_eMcu );
}   }

void McuCreator::setPrescalers( QString pr, McuPrescaled* module )
{
    if( pr.isEmpty() ) return;
    QStringList prescalers = pr.remove(" ").split(",");
    module->m_prescList.resize( prescalers.size() );

    for( int i=0; i<prescalers.size(); ++i )
    {
        QString prStr = prescalers.value(i);
        uint prVal;
        if     ( prStr == "EXT_F" ) prVal = 0x8000; // Ext clock, falling edge
        else if( prStr == "EXT_R" ) prVal = 0x8001; // Ext clock, rising edge
        else                        prVal = prStr.toUInt();
        module->m_prescList[i] = prVal;
    }
}
