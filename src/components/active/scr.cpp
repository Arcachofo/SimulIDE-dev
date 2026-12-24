/***************************************************************************
 *   Copyright (C) 2022 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>

#include <QtMath>

#include "scr.h"
#include "itemlibrary.h"
#include "simulator.h"
#include "circuit.h"
#include "e-diode.h"
#include "e-node.h"
#include "pin.h"

#include "doubleprop.h"

#define tr(str) simulideTr("SCR",str)

Component* SCR::construct( QString type, QString id )
{ return new SCR( type, id ); }

LibraryItem* SCR::libraryItem()
{
    return new LibraryItem(
        tr("SCR"),
        "Rectifiers",
        "scr.png",
        "SCR",
        SCR::construct );
}

SCR::SCR( QString type, QString id )
     : Component( type, id )
     , eElement( id )
{
    m_area = QRectF(-10,-8, 20, 16 );
    setLabelPos(-12,-30, 0 );

    m_holdCurr = 0.0082;
    m_trigCurr = 0.01;
    m_gateRes  = 100;

    m_pin.resize( 3 );
    m_pin[0] = new Pin( 180, QPoint(-16, 0 ), id+"-lPin", 0, this);
    m_pin[1] = new Pin( 0,   QPoint( 16, 0 ), id+"-rPin", 1, this);
    m_pin[2] = new Pin( 0,   QPoint( 16, 8 ), id+"-gPin", 2, this);
    m_pin[2]->setPinAngle(-40 );
    m_pin[2]->setLength( 12 );

    setNumEpins( 4 );

    // Pin0--diode1--ePin0--midEnode--ePin1--resistor--Pin1
    // Pin2-------------------------resistGa--ePin2---|
    m_diode = new eDiode( id+"-dio1" );
    m_diode->setEpin( 0, m_pin[0] );
    m_diode->setEpin( 1, m_ePin[0] );
    m_diode->setModel( "Diode Default" );

    m_resistor = new eResistor( m_elmId+"-resistorA");
    m_resistor->setEpin( 0, m_ePin[1] );
    m_resistor->setEpin( 1, m_pin[1] );

    m_resistGa = new eResistor( m_elmId+"-resistorC");
    m_resistGa->setEpin( 0, m_pin[2] );
    m_resistGa->setEpin( 1, m_ePin[2] );
    m_ePin[2]->setCircuitPin( m_pin[1] );

    Simulator::self()->addToUpdateList( this );

    addPropGroup( { tr("Main"), {
        new DoubProp<SCR>("GateRes", tr("Gate Resistance"), "Ω"
                         , this, &SCR::gateRes, &SCR::setGateRes ),

        new DoubProp<SCR>("TrigCurr", tr("Trigger Current"), "mA"
                         , this, &SCR::trigCurr, &SCR::setTrigCurr ),

        new DoubProp<SCR>("HoldCurr", tr("Holding Current"), "mA"
                         , this, &SCR::holdCurr, &SCR::setHoldCurr )
    },0 } );
}
SCR::~SCR()
{
    delete m_diode;
    delete m_resistor;
    delete m_resistGa;
}

void SCR::initialize()
{
    m_midEnode = new eNode( m_elmId+"-mideNode");
}

void SCR::stamp()
{
    // Pin0--diode1--ePin0--midEnode--ePin1--resistor--Pin1
    // Pin2-------------------------resistGa--ePin2---|
    m_state = false;
    m_offTime  = 0;
    m_offCount = 0;

    eNode* nodeA = m_pin[0]->getEnode();
    eNode* nodeC = m_pin[1]->getEnode();
    eNode* nodeG = m_pin[2]->getEnode();

    //m_diode->getEpin(0)->setEnode( nodeA );
    m_diode->getEpin(1)->setEnode( m_midEnode );

    m_resistor->getEpin(0)->setEnode( m_midEnode );
    m_resistGa->getEpin(1)->setEnode( nodeC );

    if( nodeA ) nodeA->addToNoLinList( this );
    if( nodeC ) nodeC->addToNoLinList( this );
    if( nodeG ) nodeG->addToNoLinList( this );

    m_resistor->setResistance( 10e5 );
    m_resistGa->setResistance( m_gateRes );
}

void SCR::updateStep()
{
    if( !m_changed ) return;
    m_changed = false;

    m_resistGa->setResistance( m_gateRes );
    voltChanged();
}

void SCR::voltChanged()
{
    double anodCurr = m_resistor->current();
    double gateCurr = m_resistGa->current();
    if( gateCurr < 0 ) gateCurr = 0;          // Reverse Gate current can't turn it off

    bool state;
    if( m_state ) state = gateCurr*m_holdCurr + anodCurr*m_trigCurr > m_trigCurr*m_holdCurr;
    else          state = gateCurr > m_trigCurr; // Leakage current can't trigger it

    if( m_state == state ) return;

    uint64_t time = Simulator::self()->circTime();
    if( m_offTime != time ) { m_offTime = time; m_offCount = 0; }
    if( !state && ++m_offCount > 10 ) return; // Trigger and Holding currents can't agree: keep it On

    m_state = state;
    m_resistor->setResistance( state ? 0.0105 : 10e5 );
}

void SCR::paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w )
{
    Component::paint( p, o, w );

    p->setBrush( QColor( *m_foreColor ) );

 static const QPointF points[3] = {
        QPointF( 7, 0 ),
        QPointF(-8,-7 ),
        QPointF(-8, 7 )              };
    p->drawPolygon(points, 3);

    QPen pen = p->pen();
    pen.setWidth( 3 );
    p->setPen( pen );
    p->drawLine( 7, -6, 7, 6 );

    Component::paintSelected( p );
}
