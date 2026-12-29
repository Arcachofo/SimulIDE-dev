/***************************************************************************
 *   Copyright (C) 2025 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>
#include <QMenu>

#include "oledcontroller.h"
#include "simulator.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "iopin.h"

#include "doubleprop.h"
#include "stringprop.h"
#include "boolprop.h"
#include "intprop.h"

#define tr(str) simulideTr("OledController",str)

OledController::OledController( QString type, QString id )
              : Component( type, id )
              , TwiModule( id )
{
    m_graphical = true;

    m_rotate = false;

    m_width  = 0; // setWidth() and setHeight() do nothing if value doesn't change
    m_height = 0;
    m_rows   = 0;

    m_pin.resize( 2 );
    m_pin[0] = m_clkPin = new IoPin( 270, QPoint(-48, 48), id+"-PinSck", 0, this, openCo );
    m_clkPin->setLabelText("SCL");
    TwiModule::setSclPin( m_clkPin );

    m_pin[1] = m_pinSda = new IoPin( 270, QPoint(-40, 48), id+"-PinSda", 0, this, openCo );
    m_pinSda->setLabelText("SDA");
    TwiModule::setSdaPin( m_pinSda );

    Simulator::self()->addToUpdateList( this );

    setShowId( true );

    reset();
}
OledController::~OledController(){}

void OledController::initialize()
{
    TwiModule::initialize();

    clearDDRAM();
    reset() ;
    OledController::updateStep();
}

void OledController::stamp()
{
    setMode( TWI_SLAVE );
}

void OledController::updateStep()
{
    update();
    updateScroll();
}

uint64_t OledController::scrollPeriod() // Time in ps between scroll steps
{
    double frame = 54.0*(m_mr+1)*m_cdr/370e3; // Frame time in seconds, typical Fosc = 370 kHz
    return frame*m_scrollStep*1e12;
}

void OledController::startScroll()
{
    m_scroll = true;
    m_nextScroll = Simulator::self()->circTime()+scrollPeriod();
}

void OledController::updateScroll() // Do all steps pending at current simulation time
{
    if( !m_scroll ) return;

    uint64_t circTime = Simulator::self()->circTime();
    while( m_nextScroll <= circTime )
    {
        scrollStep();
        m_nextScroll += scrollPeriod();
    }
}

void OledController::scrollStep()
{
    int maxX = m_width-1;
    bool scrollRight = false;
    if( m_scrollV ) scrollRight = m_scrollDir == 1;
    else            scrollRight = m_scrollDir == 2;

    for( int row=m_scrollStartY; row<=m_scrollEndY; row++ )
    {
        int dy = row;

        if( scrollRight )
        {
            uint8_t end = m_DDRAM[maxX][dy];
            for( int col=maxX; col>0; --col ) m_DDRAM[col][dy] = m_DDRAM[col-1][dy];
            m_DDRAM[0][dy] = end;
        }else{
            uint8_t start = m_DDRAM[0][dy];
            for( int col=0; col<maxX; ++col ) m_DDRAM[col][dy] = m_DDRAM[col+1][dy];
            m_DDRAM[maxX][dy] = start;
        }
    }
    if( !m_scrollV ) return;

    for( int col=0; col<m_width; ++col )
    {
        uint64_t ramCol = 0;

        for( int row=m_scrollEndY; row>=m_scrollStartY; row-- )
        {
            ramCol <<= 8;
            ramCol |= m_DDRAM[col][row];
        }
        if( ramCol == 0 ) continue;

        uint8_t nBits = (m_scrollEndY-m_scrollStartY+1)*8;
        uint64_t mask = (1ULL << m_vScrollOffset) - 1;

        uint64_t upper = (ramCol & mask) << (nBits-m_vScrollOffset);
        uint64_t lower = ramCol >> m_vScrollOffset ;
        ramCol = upper | lower;

        for( int row=m_scrollStartY; row<=m_scrollEndY; row++ )
        {
            m_DDRAM[col][row] = ramCol & 0xFF;
            ramCol >>= 8;
        }
    }
}

void OledController::reset()
{
    m_cdr  = 1;
    m_mr   = (m_height > 64) ? 127 : 63;
    //m_fosc = 370000;
    //m_frm  = m_fosc/(m_cdr*54*m_mr);

    m_addrX  = 0;
    m_addrY  = 0;
    m_startX = 0;
    m_endX   = m_width-1;
    m_startY = 0;
    m_endY   = m_rows-1;

    m_scroll   = false;
    m_scrollV  = false;
    m_scrollDir = false;
    m_scrollStartY = 0;
    m_scrollEndY   = 7;
    m_scrollStep   = 5;
    m_vScrollOffset = 0;
    m_nextScroll = 0;

    m_dispOffset = 0;
    m_ramOffset = 0;
    m_readBytes = 0;

    m_dispOn   = false;
    m_dispFull = false;
    m_dispInv  = false;
    m_scanInv  = false;
    m_remap    = false;

    m_addrMode = PAGE_ADDR_MODE;
}

void OledController::startWrite()
{
    m_start = 1;
}

void OledController::readByte()
{
    TwiModule::readByte();

    updateScroll(); // Pending scroll steps must be done before changing anything

    if( m_start )  // Read Control byte
    {
        m_start = 0;
        if( (m_rxReg & 0b00111111) != 0 ){
            qDebug() << "OledController::readByte Control Byte Error";
            //return;
        }
        m_Co    = m_rxReg & 0b10000000;
        m_data  = m_rxReg & 0b01000000;
    }
    else if( m_data )      writeData();
    else if( m_readBytes ) parameter();
    else                   proccessCommand();

    if( !m_readBytes ) m_start = m_Co; // If Co bit then next byte should be Control Byte
}

void OledController::writeData()
{
    m_DDRAM[m_addrX][m_addrY] = m_rxReg;

    if( m_addrMode & VERT_ADDR_MODE )
    {
        m_addrY++;
        if( m_addrY > m_endY ){
            m_addrY = m_startY;
            if( m_addrMode != VERT_ADDR_MODE ) return;
            m_addrX++;
            if( m_addrX > m_endX ) m_addrX = m_startX;
        }
    }else{
        m_addrX++;
        if( m_addrX > m_endX ){
            m_addrX = m_startX;
            if( m_addrMode != HORI_ADDR_MODE ) return;
            m_addrY++;
            if( m_addrY > m_endY ) m_addrY = m_startY;
        }
    }
}

void OledController::clearDDRAM()
{
    for( int col=0; col<m_width; col++ )
        for( uint8_t &byte : m_DDRAM[col] ) byte = 0;
}

void OledController::setColorStr( QString color )
{
    m_dColor = color;

    if( color == "White"  ) m_foreground = QColor(245, 245, 245);
    if( color == "Blue"   ) m_foreground = QColor(200, 200, 255);
    if( color == "Yellow" ) m_foreground = QColor(245, 245, 100);

    if( m_showVal && (m_showProperty == "Color") ) setValLabelText( color );
}

void OledController::setWidth( int w )
{
    if     ( w > m_maxWidth ) w = m_maxWidth;
    else if( w < 32         ) w = 32;
    if( m_width == w ) return;
    m_width = w;
    updateSize();
}

void OledController::setHeight( int h )
{
    if( h > m_height ) h += 8;
    if     ( h > m_maxHeight ) h = m_maxHeight;
    else if( h < 16          ) h = 16;

    h = (h/8)*8;
    if( m_height == h ) return;

    m_rows = h/8;
    m_lineMask = (h > 64) ? 0x7F : 0x3F;
    m_rowMask  = (h > 64) ? 0x0F : 0x07;
    m_height = h;
    updateSize();
}

void OledController::setSize( int w, int h )
{
    if( Simulator::self()->isRunning() ) CircuitWidget::self()->powerCircOff();

    m_maxWidth = w;
    m_maxHeight = h;
    setWidth( w );
    setHeight( h );

    m_DDRAM.resize( m_width, std::vector<uint8_t>(m_rows, 0) );
}

void OledController::updateSize()
{
    m_area = QRectF( -70, -m_height/2-16, m_width+12, m_height+24 );

    m_clkPin->setPos( QPoint(-48, m_height/2+16) );
    m_clkPin->isMoved();
    m_pinSda->setPos( QPoint(-40, m_height/2+16) );
    m_pinSda->isMoved();

    Circuit::self()->update();
}

void OledController::contextMenu( QGraphicsSceneContextMenuEvent* event, QMenu* menu )
{
    QAction* openSerMon = menu->addAction( m_theme->icon(":/terminal.svg"),tr("Open I2C Monitor.") );
    QObject::connect( openSerMon, &QAction::triggered, [=](){ slotOpenMon(); } );

    menu->addSeparator();
    Component::contextMenu( event, menu );
}

void OledController::slotOpenMon()
{
    openMonitor( idLabel(), 0 );
}

void OledController::paint( QPainter* p, const QStyleOptionGraphicsItem*, QWidget* )
{
    QPen pen( Qt::black, 1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin );
    p->setPen( pen );

    p->setBrush( QColor( 50, 70, 100 ) );
    p->drawRoundedRect( m_area, 2, 2 );

    if( !m_dispOn ) p->fillRect(-64,-m_height/2-10, m_width, m_height, Qt::black );
    else if( m_dispFull ) p->fillRect(-64,-m_height/2-10, m_width, m_height, m_foreground );
    else{
        QImage img( m_width*3, m_height*3, QImage::Format_RGB32 );
        QPainter painter;
        painter.begin( &img );
        painter.fillRect( 0, 0, m_width*3, m_height*3, Qt::black );

        int ramLines = m_DDRAM[0].size()*8;
        int lastRow  = qMin( (int)m_mr, m_height-1 );      // Multiplex Ratio: last row driven

        for( int row=0; row<=lastRow; row++ )
        {
            int ramY = (row+m_ramOffset) % ramLines;       // Display Start Line
            int page = ramY/8;
            uint8_t mask = 1<<(ramY%8);

            int screenY = m_scanInv ? lastRow-row-m_dispOffset : row+m_dispOffset;
            screenY %= m_height;
            if( screenY < 0 ) screenY += m_height;
            if( m_rotate ) screenY = m_height-1-screenY;

            for( int col=0; col<m_width; col++ )
            {
                bool pixel = m_DDRAM[col][page] & mask;
                if( pixel == m_dispInv ) continue;         // Pixel Off

                int screenX = m_remap ? m_width-1-col : col;
                if( m_rotate ) screenX = m_width-1-screenX;

                painter.fillRect( screenX*3, screenY*3, 3, 3, m_foreground );
            }
        }
        painter.end();
        p->drawImage( QRectF(-64,-m_height/2-10, m_width, m_height), img );
    }
    Component::paintSelected( p );
}
