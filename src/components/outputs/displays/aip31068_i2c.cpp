/***************************************************************************
 *   Copyright (C) 2016 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QMenu>

#include "aip31068_i2c.h"
#include "itemlibrary.h"
#include "simulator.h"
#include "iopin.h"
#include "utils.h"

#include "boolprop.h"
#include "doubleprop.h"
#include "intprop.h"

#define tr(str) simulideTr("Aip31068_i2c",str)

Component* Aip31068_i2c::construct( QString type, QString id )
{ return new Aip31068_i2c( type, id ); }

LibraryItem* Aip31068_i2c::libraryItem()
{
    return new LibraryItem(
        tr("Aip31068 I2C") ,
        "Displays",
        "aip31068.png",
        "Aip31068_i2c",
        Aip31068_i2c::construct );
}

Aip31068_i2c::Aip31068_i2c( QString type, QString id )
            : Hd44780_Base( type, id )
            , TwiModule( id )
{
    m_address = m_cCode = 0x3E;

    m_clearTime   = 1530000000; // 1.53 ms
    m_commandTime =   39000000; // 39 us
    m_dataTime    =   43000000; // 43 us

    m_pin.resize( 2 );

    m_pinSda = new IoPin( 270, QPoint(16, 8), id+"PinSDA", 0, this, openCo );
    m_pinSda->setLabelText( "SDA" );
    m_pin[0] = m_pinSda;
    TwiModule::setSdaPin( m_pinSda );

    m_clkPin = new IoPin( 270, QPoint(24, 8), id+"PinSCL", 0, this, openCo );
    m_clkPin->setLabelText( "SCL" );
    m_pin[1] = m_clkPin;
    TwiModule::setSclPin( m_clkPin );

    Simulator::self()->addToUpdateList( this );
    
    Aip31068_i2c::initialize();

    addPropGroup( { tr("Main"), {
        new IntProp <Aip31068_i2c>("Rows",tr("Rows") ,""
                                  , this, &Aip31068_i2c::rows, &Aip31068_i2c::setRows ,0,"uint" ),

        new IntProp <Aip31068_i2c>("Cols",tr("Columns"),""
                                , this, &Aip31068_i2c::cols, &Aip31068_i2c::setCols ,0,"uint" ),

        new IntProp <Aip31068_i2c>("Control_Code", tr("I2C Address"), ""
                                  , this, &Aip31068_i2c::cCode,  &Aip31068_i2c::setCcode,0,"uint" ),

        new DoubProp<Aip31068_i2c>("Frequency",tr("I2C Frequency"), "_kHz"
                                  , this, &Aip31068_i2c::freqKHz, &Aip31068_i2c::setFreqKHz ),

        new BoolProp<Aip31068_i2c>("StrictBusy", tr("Ignore commands while busy"), ""
                                  , this, &Aip31068_i2c::strictBusy, &Aip31068_i2c::setStrictBusy ),
    }, groupNoCopy} );
}
Aip31068_i2c::~Aip31068_i2c(){}

void Aip31068_i2c::updateStep() { update(); }

void Aip31068_i2c::initialize()
{
    TwiModule::initialize();

    m_controlByte = 0;
    m_phase = 3;

    Hd44780_Base::init();
}

void Aip31068_i2c::stamp()
{
    setMode( TWI_SLAVE );
}

void Aip31068_i2c::voltChanged()             // Called when clock Pin changes
{
    TwiModule::voltChanged();
    if( m_i2cState == I2C_STOP ) m_phase = 3;
}

void Aip31068_i2c::startWrite() { m_phase = 0; }

void Aip31068_i2c::readByte()
{
    if( m_phase == 0 )           // Control byte: Co, RS
    {
        m_phase++;
        m_controlByte = m_rxReg;
    }
    else if( m_phase == 1 )      // Data byte
    {
        if( m_controlByte & 0x80 ) m_phase = 0; // Co = 1: another control byte follows, Co = 0: only data bytes until Stop

        int data = m_rxReg;
        int rs = m_controlByte & 0x40;

        if( checkBusy() )        // Busy flag can't be read by I2C
        {
            if( rs ) writeData( data );
            else     proccessCommand( data );
        }
    }
    TwiModule::readByte();
}

void Aip31068_i2c::showPins( bool show )
{
    m_pinSda->setVisible( show );
    m_clkPin->setVisible( show );
}

void Aip31068_i2c::contextMenu( QGraphicsSceneContextMenuEvent* event, QMenu* menu )
{
    QAction* openSerMon = menu->addAction( m_theme->icon(":/terminal.svg"),tr("Open I2C Monitor.") );
    QObject::connect( openSerMon, &QAction::triggered, [=](){ slotOpenMon(); } );

    menu->addSeparator();
    Component::contextMenu( event, menu );
}

void Aip31068_i2c::slotOpenMon()
{
    openMonitor( idLabel(), 0 );
}
