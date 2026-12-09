/***************************************************************************
 *   Copyright (C) 2026 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>
#include <QDebug>

#include "esp8266pin.h"
#include "qemumodule.h"
#include "simulator.h"

// PERIPHS_IO_MUX bits (NONOS eagle_soc.h).
#define IOMUX_OE         (1u << 0)
#define IOMUX_PULLUP     (1u << 7)
#define IOMUX_FUNC_SHIFT 4

// GPIO function label, as used in the IO_MUX tables.
static const QString GpioLabel = "GPIO";

Esp8266Pin::Esp8266Pin( int i, QString id, QemuDevice* mcu, IoPin* dummyPin )
          : IoPin( 0, QPoint(0,0), mcu->getId()+"-"+id, i, mcu, input )
{
    m_pinLabel   = id;
    m_pullResist = 4.5e4; // Nominal ESP8266 weak pull-up. 45k

    m_dummyPin = dummyPin;
    m_gpioFunc = NoGpioFunc;
    m_iomuxIndex = -1;

    m_pullUp  = false;
    m_iomuxOe = false;
    m_portOut = false;
    m_portDir = false;
    m_openDrain = false;

    for( int f=0; f<IoMuxFuncCount; ++f ) m_iomuxFuncs[f] = { nullptr, nullptr, "---" };
}
Esp8266Pin::~Esp8266Pin() {}

void Esp8266Pin::stamp()
{
    IoPin::stamp();

    m_portOut  = 0;
    m_portDir  = 0;

    int func = m_iomuxIndex;
    m_iomuxIndex = NoGpioFunc;
    if( func > NoGpioFunc ) selectIoMuxFunc( func );

    setPullup( m_pullUp ? m_pullResist : 0 );
}

void Esp8266Pin::updateStep() // Runs in the GUI update loop (see Simulator::updateStep)
{
    IoPin::updateStep();

    if( m_iomuxIndex < 0 ) return;

    const funcPin& fp = m_iomuxFuncs[m_iomuxIndex];
    Pin::setLabelText( fp.label );

    bool active = gpioSelected() || fp.pinPointer;
    Pin::setLabelColor( active ? QColor( 255, 255, 100 ) : QColor( 100, 100, 100 ) );
}

bool Esp8266Pin::gpioSelected() const
{
    // Pads without IO_MUX (GPIO16) are always controlled by GPIO/RTC registers.
    return m_gpioFunc == NoGpioFunc || m_iomuxIndex == m_gpioFunc;
}

void Esp8266Pin::setOutState( bool high ) // Output driven by a peripheral
{
    if( gpioSelected() ) return;
    setPinState( high );
}

void Esp8266Pin::scheduleState( bool high, uint64_t time ) // Output driven by a peripheral
{
    if( gpioSelected() ) return;
    IoPin::scheduleState( high, time );
}

void Esp8266Pin::setPortState( bool high ) // GPIO_OUT register
{
    m_portOut = high;
    if( gpioSelected() ) setPinState( high );
}

void Esp8266Pin::setPortDir( bool output ) // GPIO_ENABLE register
{
    m_portDir = output;
    if( gpioSelected() ) applyGpioConfig();
}

void Esp8266Pin::setOpenDrain( bool od ) // GPIO_PIN PAD_DRIVER bit
{
    if( m_openDrain == od ) return;
    m_openDrain = od;
    if( gpioSelected() ) applyGpioConfig();
}

void Esp8266Pin::applyGpioConfig() // Apply GPIO register configuration to the pad
{
    if( !m_portDir )      IoPin::setPinMode( input );
    else if( m_openDrain ) IoPin::setPinMode( openCo ); // Output high releases the line
    else                  IoPin::setPinMode( output );
    setPinState( m_portOut );
}

void Esp8266Pin::setPinState( bool high ) // Set output level
{
    m_outState = m_nextState = high;

    if( m_inverted ) high = !high;

    switch( m_pinMode )
    {
        case undef_mode: return;
        case input:
            break;
        case output:
            m_outVolt = high ? m_outHighV : m_outLowV;
            ePin::stampCurrent( m_outVolt*m_admit );
            break;
        case openCo:
            m_gndAdmit = high ? 1/1e8 : 1/m_outputImp;
            updtState();
            break;
        default: return;
    }
}

void Esp8266Pin::setIoMuxFuncs( QList<funcPin> functions ) // Set IO_MUX functions for this pad
{
    for( int i=0; i<functions.size() && i<IoMuxFuncCount; ++i )
    {
        funcPin fp = functions.at(i);
        if( fp.label == GpioLabel )
        {
            m_gpioFunc = i;
            fp.label = m_pinLabel;
        }
        else if( fp.label.isEmpty() ) fp.label = m_pinLabel;

        m_iomuxFuncs[i] = fp;
    }
}

void Esp8266Pin::selectIoMuxFunc( uint8_t func ) // Select IO_MUX function
{
    if( func >= IoMuxFuncCount )
    {
        qDebug() << this->pinId() << "Selected func ERROR" << func;
        return;
    }
    if( func == m_iomuxIndex ) return;

    // Detach previous peripheral from this pad.
    // The peripheral module is not disconnected: a UART module
    // disconnect would disable the whole UART, including its other pad.
    if( m_iomuxIndex >= 0 )
    {
        funcPin& old = m_iomuxFuncs[m_iomuxIndex];
        if( old.pinPointer && *old.pinPointer == this && m_dummyPin )
            *old.pinPointer = m_dummyPin;
    }

    m_iomuxIndex = func;
    const funcPin& fp = m_iomuxFuncs[func];

    // Label text and colour are updated in updateStep(), on the GUI side.
    // Qt label calls must not run on the simulation thread.
    Simulator::self()->addToUpdateList( this );

    //qDebug() << this->pinId() << "Selected func"<< func << m_iomuxFuncs[func].label;

    if( func == m_gpioFunc )
    {
        applyGpioConfig();
        return;
    }

    // Peripheral function: pad starts as input. The peripheral sets the
    // direction it needs in connected() (e.g. UART TX -> output).
    IoPin::setPinMode( input );

    if( fp.pinPointer ) *fp.pinPointer = this;
    if( fp.module ) fp.module->connected( true );
}

void Esp8266Pin::initIoMuxReg( uint32_t value )
{
    m_iomuxIndex = ( (value >> IOMUX_FUNC_SHIFT) & 0x3 )
                | ( ((value >> 8) & 0x1) << 2 );

    m_iomuxOe = (value & IOMUX_OE) != 0;

    m_pullUp = (value & IOMUX_PULLUP) != 0;
}

void Esp8266Pin::writeIoMuxReg( uint32_t value ) // PERIPHS_IO_MUX_*_U write
{
    // PULLUP bit 7   : weak pull-up
    // FUNC bits 4-5  : function bits 0-1
    // FUNC bit 8     : function bit 2
    // OE bit 0       : stored in m_iomuxOe, NOT used for direction.
    //                  The SDK never sets it for UART/SPI, and the peripheral
    //                  sets the pad direction itself. Documented for later.
    // Other bits (SLEEP_OE, PULLUP2, sleep) are not modeled.

    m_iomuxOe = (value & IOMUX_OE) != 0;
    cfgPullup( (value & IOMUX_PULLUP) != 0 );

    uint8_t func = ( (value >> IOMUX_FUNC_SHIFT) & 0x3 )
                 | ( ((value >> 8) & 0x1) << 2 );
    selectIoMuxFunc( func );
}

void Esp8266Pin::cfgPullup( bool on )
{
    if( m_pullUp == on ) return;
    m_pullUp = on;
    setPullup( on ? m_pullResist : 0 );
}

void Esp8266Pin::paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w )
{
    if( !isVisible() ) return;
    Pin::paint( p, o, w );

    if( !m_pullUp ) return;
    if( m_pinMode > openCo ) return;

    // Draw pull-up dot
    p->setBrush( QColor( 255, 180, 0 ) );

    QPen pen = p->pen();
    pen.setWidthF( 0 );
    p->setPen( pen );
    int start = (m_length > 4) ? m_length-4.5 : 3.5;
    QRectF rect( start+0.6, -1.5, 3, 3 );
    p->drawEllipse( rect );
}
