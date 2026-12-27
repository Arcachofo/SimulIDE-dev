/***************************************************************************
 *   Copyright (C) 2016 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <math.h>

#include "hd44780.h"
#include "itemlibrary.h"
#include "connector.h"
#include "simulator.h"
#include "iopin.h"
#include "utils.h"

#include "boolprop.h"
#include "intprop.h"

#define tr(str) simulideTr("Hd44780",str)

Component* Hd44780::construct( QString type, QString id )
{ return new Hd44780( type, id ); }

LibraryItem* Hd44780::libraryItem()
{
    return new LibraryItem(
        "Hd44780",
        "Displays",
        "hd44780.png",
        "Hd44780",
        Hd44780::construct );
}

Hd44780::Hd44780( QString type, QString id )
       : Hd44780_Base( type, id )
       , eElement( id+"-eElement" )
{
    m_pin.resize( 11 );

    m_pinRS = new IoPin( 270, QPoint( 16, 8 ), id+"-PinRS", 0, this, input );
    initPuPin( 0, "RS", m_pinRS );

    m_pinRW = new IoPin( 270, QPoint( 24, 8 ), id+"-PinRW", 0, this, input );
    initPuPin( 1, "RW", m_pinRW );

    m_pinEn = new IoPin( 270, QPoint( 32, 8 ), id+"-PinEn", 0, this, input );
    m_pinEn->setLabelText("En");
    m_pin[2] = m_pinEn;
    
    m_dataPin.resize( 8 );
    
    for( int i=0; i<8; i++ )
    {
        m_dataPin[i] = new IoPin( 270, QPoint( 40+i*8, 8), id+"-dataPin"+QString::number(i), 0, this, input );
        initPuPin( i+3, "D"+QString::number(i), m_dataPin[i] );
    }
    Simulator::self()->addToUpdateList( this );
    
    Hd44780::initialize();

    addPropGroup( { tr("Main"), {
        new IntProp <Hd44780>("Rows", tr("Rows"), ""
                             , this, &Hd44780::rows, &Hd44780::setRows ,0,"uint" ),

        new IntProp <Hd44780>("Cols", tr("Columns"), ""
                             , this, &Hd44780::cols, &Hd44780::setCols ,0,"uint"  ),

        new BoolProp<Hd44780>("StrictBusy", tr("Ignore commands while busy"), ""
                             , this, &Hd44780::strictBusy, &Hd44780::setStrictBusy ),
    }, groupNoCopy} );
}
Hd44780::~Hd44780(){}

void Hd44780::updateStep() { update(); }

void Hd44780::initialize()
{
    Hd44780_Base::init();

    m_reading  = false;
    m_readByte = 0;
    m_ignore   = false;
    releaseBus();
}

void Hd44780::stamp()
{
    m_pinEn->changeCallBack( this );// Register for clk changes callback
    m_pinRW->changeCallBack( this );// Data pins must be released if RW goes Low

    bool rwWarning = !m_pinRW->isConnected(); // Pullup keeps it High: always reading
    m_pinRW->warning( rwWarning );
    if( rwWarning ) qDebug() << "    Warning!!"<<idLabel()<<"RW pin not connected: nothing can be written. Connect it to Gnd if not used\n";
}

void Hd44780::voltChanged()             // Called when clock Pin changes 
{
    bool enable = m_pinEn->getInpState();
    bool read   = m_pinRW->getInpState();

    if( enable )                                      // Clk Pin is High
    {
        if( !m_lastClock )                            // Rising edge
        {
            m_reading = read;
            if( read ) driveBus();
        }
        else if( m_reading && !read ) releaseBus();
        m_lastClock = true;
        return;
    }else{                                             // Clk Pin is Low
        if( m_lastClock == false ) return;         // Not a Falling edge
        m_lastClock = false;
    }
    if( m_reading || read )                        // End of Read cycle
    {
        bool done = m_dataLength == 8 || m_nibble == 1;
        if( m_dataLength == 4 ) m_nibble = 1-m_nibble;

        if( m_reading ) releaseBus();
        if( m_reading && done && m_readRS && (!m_strictBusy || checkBusy()) )
        {
            updtAddress();
            setBusy( m_dataTime );
        }
        m_reading = false;
        return;
    }
    if( m_dataLength == 8 || m_nibble == 0 ) m_ignore = !checkBusy();
                                   // We Had  a Falling Edge: Read input
    if( m_dataLength == 8 )                                // 8 bit mode
    {
        m_input = 0;
        
        for( int pin=0; pin<8; pin++ )
            if( m_dataPin[pin]->getInpState() )
                m_input += pow( 2, pin );
    }
    else{                                                  // 4 bit mode
        if( m_nibble == 0 )                          // Read high nibble
        {
            m_input = 0;
            
            for( int pin=4; pin<8; pin++ )
                if( m_dataPin[pin]->getInpState() )
                    m_input += pow( 2, pin );
                    
            m_nibble = 1;
            return;
        }else{                                         // Read low nibble
            for( int pin=4; pin<8; pin++ )
                if( m_dataPin[pin]->getInpState() )
                    m_input += pow( 2, (pin-4) );
                    
            m_nibble = 0;
    }   }

    if( m_ignore ) return;

    // Write: Get RS state: data or command
    if( m_pinRS->getInpState() ) writeData( m_input );
    else                         proccessCommand( m_input );
}

void Hd44780::runEvent() // Instruction finished while reading Busy flag
{
    if( m_reading && !m_readRS && (m_dataLength == 8 || m_nibble == 0) ) driveBus();
}

void Hd44780::driveBus() // Read cycle: output data while Enable is High
{
    if( m_dataLength == 8 || m_nibble == 0 )
    {
        m_readRS   = m_pinRS->getInpState();
        m_readByte = m_readRS ? readData() : readBusy();
    }
    if( !m_readRS && isBusy() ) // Busy flag must change if Enable is still High when instruction finishes
    {
        Simulator::self()->cancelEvents( this );
        Simulator::self()->addEvent( m_busyEnd-Simulator::self()->circTime(), this );
    }
    uint8_t data = m_readByte;
    if( m_dataLength == 4 && m_nibble == 1 ) data <<= 4;  // Low nibble in D4-D7

    for( int i=(m_dataLength == 8) ? 0 : 4; i<8; i++ )
    {
        m_dataPin[i]->setOutState( data & 1<<i );
        m_dataPin[i]->setPinMode( output );
    }
}

void Hd44780::releaseBus()
{
    for( IoPin* pin : m_dataPin ) pin->setPinMode( input );
}

uint8_t Hd44780::readData()
{
    return m_writeDDRAM ? m_DDram[m_DDaddr] : m_CGram[m_CGaddr];
}

uint8_t Hd44780::readBusy() // Busy flag in bit 7, address counter in bits 0-6
{
    uint8_t busy = isBusy() ? 0x80 : 0;

    if( !m_writeDDRAM ) return busy | m_CGaddr;

    if( m_lineLength == 40 && m_DDaddr > 39 ) return busy | (m_DDaddr+24); // Second line starts at 0x40
    return busy | m_DDaddr;
}

void Hd44780::updtAddress() // Data was read: update address counter (reading doesn't shift the display)
{
    if( m_writeDDRAM )
    {
        m_DDaddr += m_direction;
        if( m_DDaddr > 79 ) m_DDaddr = 0;
        if( m_DDaddr < 0  ) m_DDaddr = 79;
    }
    else if( ++m_CGaddr > 63 ) m_CGaddr = 0;
}

void Hd44780::initPuPin( int n, QString l, IoPin* pin )
{
    pin->setLabelText( l );
    pin->setOutHighV( 5 );
    pin->setPullup( 1e5 );
    m_pin[n] = pin;
}

void Hd44780::showPins( bool show )
{
    m_pinRS->setVisible( show );
    m_pinRW->setVisible( show );
    m_pinEn->setVisible( show );
    
    for( int i=0; i<8; i++ ) m_dataPin[i]->setVisible( show );
}
