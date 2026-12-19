/***************************************************************************
 *   Copyright (C) 2016 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>
#include <QGraphicsProxyWidget>

#include "push.h"
#include "itemlibrary.h"
#include "circuitwidget.h"
#include "circuit.h"
#include "simulator.h"
#include "pin.h"
#include "custombutton.h"

#include "stringprop.h"
#include "boolprop.h"
#include "intprop.h"

#define tr(str) simulideTr("Push",str)

Component* Push::construct( QString type, QString id )
{ return new Push( type, id ); }

LibraryItem* Push::libraryItem()
{
    return new LibraryItem(
        tr("Push"),
        "Switches",
        "push.png",
        "Push",
        Push::construct);
}

Push::Push( QString type, QString id )
    : PushBase( type, id )
{
    m_smd     = false;
    m_hidArea = false;

    m_area = QRectF(-11,-9, 22, 11 );
    m_proxy->setPos(-8, 4 );

    SetupSwitches( 1, 1 );

    QString variants = "Normal,SMD;"+tr("Normal")+","+tr("SMD");

    addPropGroup( { tr("Main"), {
        new StrProp <Push>("Variant", tr("Variant"), variants
                          , this, &Push::variant, &Push::setVariant, 0,"enum" ),

        new BoolProp<Push>("Norm_Close", tr("Normally Closed"), ""
                          , this, &Push::nClose, &Push::setNClose ),

        new BoolProp<Push>("DT", tr("Double Throw"), ""
                          , this, &Push::dt, &Push::setDt, propNoCopy ),

        new IntProp <Push>("Poles", tr("Poles"), ""
                          , this, &Push::poles, &Push::setPoles, propNoCopy,"uint" ),

        new StrProp <Push>("Key", tr("Key"), ""
                          , this, &Push::key, &Push::setKey ),
    }, 0} );
}
Push::~Push(){}

void Push::stamp()
{
    if( m_ButHidden ) return;

    setSwitch( m_nClose );
}

void Push::SetupSwitches( int poles, int throws )
{
    if( Simulator::self()->isRunning() )  CircuitWidget::self()->powerCircOff();

    m_area = QRectF( -12, 8-16*poles, 24, 16*poles-4 );

    for( uint i=0; i<m_switches.size(); i++ ) delete m_switches[i];
    for( uint i=0; i<m_pin.size();  i++ ) deletePin( m_pin[i] );

    m_numPoles = poles;
    m_numthrows = throws;

    m_switches.resize( poles*throws );
    m_pin.resize( poles*throws*2 );

    int pinN = 0;
    for( int i=0; i<poles; i++ )              // Create Resistors
    {
        Pin* pin;

        for( int j=0; j<throws; j++ )
        {
            int tN = i*throws+j;
            QString reid = m_id+"-switch"+QString::number(tN);
            m_switches[ tN ] = new eResistor( reid );

            QPoint pinpos = QPoint(-16,-4*m_pin0-16*i-8*j);
            pin = new Pin( 180, pinpos, m_id+"-pinP"+QString::number(pinN), 0, this);
            pin->setFlag( QGraphicsItem::ItemStacksBehindParent, false ); // draw Pins on top
            m_pin[pinN] = pin;
            m_switches[ tN ]->setEpin( 0, pin );
            pinN++;

            pinpos = QPoint( 16,-4*m_pin0-16*i-8*j);
            pin = new Pin( 0, pinpos, reid+"pinN", 1, this);
            pin->setFlag( QGraphicsItem::ItemStacksBehindParent, false ); // draw Pins on top
            m_pin[pinN] = pin;
            m_switches[ tN ]->setEpin( 1, pin );
            pinN++;
        }
    }
    if( m_smd ) updateGeometry();
    Circuit::self()->update();
}

void Push::setPoles( int poles )
{
    if( m_smd ) poles = 1;
    MechContact::setPoles( poles );
}

void Push::setDt( bool dt )
{
    if( m_smd ) dt = false;
    MechContact::setDt( dt );
}

void Push::setVariant( QString v )
{
    bool smd = ( v == "SMD" );
    if( smd == m_smd ) return;
    m_smd = smd;

    if( m_smd ){
        setDt( false );
        setPoles( 1 );
    }
    m_button->setRound( m_smd );

    updateGeometry();
    update();
}

void Push::setHidden( bool hid, bool hidArea, bool hidLabel )
{
    m_hidArea = hidArea;
    SwitchBase::setHidden( hid, hidArea, hidLabel );
    if( m_smd ) updateGeometry();
}

void Push::updateGeometry()
{
    prepareGeometryChange();

    if( m_smd )
    {
        m_button->setMaximumSize( 11, 11 );
        m_button->setMinimumSize( 11, 11 );
        m_button->resize( 10, 10 );
        m_proxy->setPos(-5.5,-5.5 );
        m_proxy->setTransformOriginPoint( m_proxy->boundingRect().center() );

        if( !m_hidArea ) m_area = QRectF(-8,-8, 16, 16 );
        //for( Pin* pin : m_pin ) if( pin ) pin->setLength( 6 );
    }else{
        m_button->setMinimumSize( 0, 0 );
        m_button->setMaximumSize( 16, 16 );
        m_button->resize( 16, 16 );
        m_proxy->setPos(-8, 4 );
        m_proxy->setTransformOriginPoint( m_proxy->boundingRect().center() );

        if( !m_hidArea ){
            if( m_hidden ) m_area = QRectF(-6, 6, 12, 12 );
            else           m_area = QRectF( -11, 8-16*m_numPoles, 22, 16*m_numPoles-4 );
        }
        //for( Pin* pin : m_pin ) if( pin ) pin->setLength( 8 );
    }
}

void Push::paint( QPainter* p, const QStyleOptionGraphicsItem* option, QWidget* widget )
{
    if( m_smd ){
        //if( m_hidArea ) return;
        Component::paint( p, option, widget );
        paintSmd( p );
        Component::paintSelected( p );
        return;
    }
    if( m_hidden ) return;

    Component::paint( p, option, widget );
    
    QPen pen = p->pen();
    pen.setWidth(3);
    //QPen pen( QColor( *m_foreColor), 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin );
    p->setPen(pen);

    for( int i=0; i<m_numPoles; i++ )                           // Draw Switches
    {
        int offset = 16*i;
        if( m_closed ) p->drawLine(-9,-2-offset, 9,-2-offset );
        else           p->drawLine(-9,-6-offset, 9,-6-offset );
    }
    if( m_numPoles > 1 )
    {
        pen.setStyle(Qt::DashLine);
        pen.setWidth(1);
        p->setPen(pen);
        p->drawLine(-0, 4-4*m_pin0, 0,-3*m_pin0-16*m_numPoles+4 );
    }
    Component::paintSelected( p );
}

void Push::paintSmd( QPainter* p )
{
    p->setRenderHint( QPainter::Antialiasing );

    if( !m_hidArea ){ // Metal tabs (hide in Subcircuits)
        p->setPen( QPen( QColor( 120, 110, 90 ), 0.5 ) );
        p->setBrush( QColor( 205, 195, 170 ) );
        p->drawRect( QRectF(-10,-1.5, 3, 3 ) );
        p->drawRect( QRectF( 7,-1.5, 3, 3 ) );
    }
    // Metal top plate
    p->setPen( QPen( QColor( 10, 10, 10 ), 0.6 ) );
    p->setBrush( QColor( 190, 190, 185 ) );
    p->drawRoundedRect( QRectF(-7.0,-7.0, 14, 14 ), 1, 1 );

    // Corner dots
    p->setPen( Qt::NoPen );
    p->setPen( QPen( QColor( 30, 30, 30 ), 0.6 ) );
    p->setBrush( QColor( 30, 30, 30 ) );
    p->drawEllipse( QPointF(-5.2,-5.2 ), 1, 1 );
    p->drawEllipse( QPointF( 5.2,-5.2 ), 1, 1 );
    p->drawEllipse( QPointF(-5.2, 5.2 ), 1, 1 );
    p->drawEllipse( QPointF( 5.2, 5.2 ), 1, 1 );
}
