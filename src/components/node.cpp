/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>
#include <QDebug>

#include "node.h"
#include "connector.h"
#include "circuit.h"

#include "doubleprop.h"
#include "pointprop.h"
#include "pin.h"

Node::Node( QString type, QString id )
    : Component( type, id )
{
    setZValue( 101 );

    m_color = QColor( Qt::black );
    m_isBus = false;

    m_pin.resize( 3 );
    for( int i=0; i<3; i++ )
    {
        m_pin[i] = new Pin( 90*i, QPoint(0,0), id+"-"+QString::number(i), i, this );
        m_pin[i]->setLength( 0 );
    }
    remPropGroup( "CompGraphic" );
    addPropGroup( { "CompGraphic", {
new PointProp <Component>( "Pos","","",this, &Component::position, &Component::setPosition )
    },0} );
}
Node::~Node(){}

void Node::pinMessage( int rem ) // Called by pin
{
    if     ( rem == 1 ){ if( !Circuit::self()->deleting() ) checkRemove(); } // Clearing Circuit: no joins
    else if( rem == 2 ) // Propagate Is Bus
    {
        for( int i=0; i<3; i++) m_pin[i]->setIsBus( true );
        m_isBus = true;
}   }

void Node::registerEnode( eNode* enode, int n )
{
    enode->addNodeComp( this );
    for( int i=0; i<3; i++ )
        if( m_pin[i]->conPin() ) m_pin[i]->registerPinsW( enode, n );
}

bool Node::hasCurrents() // calculate current when 2 pins already have current
{
    int noCurrent = -1;
    int currents = 0;
    double current = 0;
    for( int i=0; i<3; i++ )
    {
        Pin* conPin = m_pin[i]->conPin();
        if( conPin && conPin->hasCurrent() )
        {
            double curr = conPin->getCurrent();
            m_pin[i]->setHasCurrent( true );
            m_pin[i]->setCurrent( -curr );
            currents ++;
            current += curr;
        }
        else noCurrent = i;
    }
    if( currents == 2 )
    {
        m_pin[noCurrent]->setHasCurrent( true );
        m_pin[noCurrent]->setCurrent( current );
        currents = 3;
    }
    //if( currents == 3 ) m_color = Qt::black;
    //else                m_color = Qt::red;
    return currents == 3;
}

bool Node::checkRemove() // Only remove if there are less than 3 connectors
{
    int con[2] = { 0, 0 };
    int conectors = 0;
    int conecteds = 0;

    for( int i=0; i<3; i++ )
    {
        Connector* co = m_pin[i]->connector();
        if( co )
        {
            Pin* coPin = m_pin[i]->conPin();
            if( coPin->component() == this ) // Connector betwen 2 Pins of this node
            {
                co->setStartPin( nullptr );
                co->setEndPin( nullptr );
                Circuit::self()->removeConnector( co );
                continue;
            }
            if( conecteds == 0 ) { conecteds++; con[0] = i; }
            else con[1] = i;
            conectors++;
    }   }
    if( conectors < 3 )
    {
        if( conectors == 2) joinConns( con[0], con[1] );  // 2 Conn
        else                m_pin[con[0]]->removeConnector();

        Circuit::self()->removeNode( this );
        return true;
    }
    else return false;
}

void Node::joinConns( int c0, int c1 )
{
    Pin* pin0 = m_pin[c0];
    Pin* pin1 = m_pin[c1];

    Connector* con0 = pin0->connector();
    Connector* con1 = pin1->connector();
    if( !con0 || !con1 ) return;

    if( pin1->conPin() != pin0 )
    {
        Connector* con = new Connector( "Connector", "Connector-"+Circuit::self()->newConnectorId(), pin0->conPin() );
        con->animate( con0->m_animate );
        con->setColor( con0->color() );
        Circuit::self()->conList()->append( con );

        QStringList list0 = con0->pointList();
        QStringList list1 = con1->pointList();
        QStringList plist;

        if( pin0 == con0->startPin() ){
            while( !list0.isEmpty() )
            {
                QString p2 = list0.takeLast();
                plist.append(list0.takeLast());
                plist.append(p2);
        }   }
        else while( !list0.isEmpty() ) plist.append( list0.takeFirst() );

        if( pin1 == con1->endPin() ){
            while( !list1.isEmpty() )
            {
                QString p2 = list1.takeLast();
                plist.append(list1.takeLast());
                plist.append(p2);
        }   }
        else while( !list1.isEmpty() ) plist.append( list1.takeFirst() );

        con->setPointList( plist );
        con->closeCon( pin1->conPin() );
        if( this->isSelected() ) con->setSelected( true );
    }
    con0->setStartPin( nullptr );
    con0->setEndPin( nullptr );
    Circuit::self()->removeConnector( con0 );

    con1->setStartPin( nullptr );
    con1->setEndPin( nullptr );
    Circuit::self()->removeConnector( con1 );
}

void Node::setHidden( bool hid, bool , bool )
{
    m_hidden = hid;

    for( Pin* pin : m_pin ) pin->setVisible( !hid );
    this->setVisible( !hid );
}

QColor Node::wireColor()
{
    QList<QColor> colors;
    for( int i=0; i<3; ++i )
    {
        Connector* con = m_pin[i]->connector();
        if( con && con->color().isValid() ) colors.append( con->color() );
    }
    for( int i=0; i<colors.size(); ++i )
        for( int j=i+1; j<colors.size(); ++j )
            if( colors[i] == colors[j] ) return colors[i];

    return QColor();
}

void Node::paint( QPainter* p, const QStyleOptionGraphicsItem* option, QWidget* widget )
{
    if( m_hidden ) return;

    //p->setBrush( Qt::blue );
    //p->drawRect( boundingRect() );

    Component::paint( p, option, widget );

    QColor c = wireColor();
    if( c.isValid() )
    {
        p->setPen( QPen( c, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin ) );
        p->setBrush( c );
    }

    if( m_isBus ) p->drawEllipse( QPointF(0,0), 1.8, 1.8  );
    else          p->drawEllipse( QPointF(0,0), 1.5, 1.5 );

    Component::paintSelected( p );
}
