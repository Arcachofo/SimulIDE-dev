/***************************************************************************
 *   Copyright (C) 2018 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QtMath>
#include <QPainter>

#include "volt_reg.h"
#include "connector.h"
#include "simulator.h"
#include "itemlibrary.h"
#include "pin.h"
#include "e-node.h"

#include "doubleprop.h"

#define tr(str) simulideTr("VoltReg",str)

static const double regAdmit = 1e4; // Output admitance: 0.1 mOhm
static const double dropVolt = 0.7; // Minimum voltage between input and output
static const double tol      = 1e-10; // Avoid jumping between regions at the limit: 1 uA

Component* VoltReg::construct( QString type, QString id )
{ return new VoltReg( type, id ); }

LibraryItem* VoltReg::libraryItem()
{
    return new LibraryItem(
        tr("Volt. Regulator"),
        "Other Active",
        "voltreg.png",
        "VoltReg",
        VoltReg::construct );
}

VoltReg::VoltReg( QString type, QString id )
       : Component( type, id )
       , eElement( id )
{
    m_area = QRect( -11, -8, 22, 19 );

    setValLabelPos( 15, 12, 0 );
    
    m_pin.resize( 3 );
    m_ePin.resize( 3 );

    m_ePin[0] = m_pin[0] = new Pin( 180, QPoint( -16, 0 ), id+"-input", 0, this, 5 );
    m_pin[0]->setLabelText( "I" );
    m_pin[0]->setLabelColor( QColor( 0, 0, 0 ) );

    m_ePin[1] = m_pin[1] = new Pin( 0, QPoint( 16, 0 ), id+"-output", 1, this, 5 );
    m_pin[1]->setLabelText( "O" );
    m_pin[1]->setLabelColor( QColor( 0, 0, 0 ) );

    m_ePin[2] = m_pin[2] = new Pin( 270, QPoint( 0, 16 ), id+"-ref", 2, this );
    m_pin[2]->setLength(5);
    m_pin[2]->setLabelText("R");
    m_pin[2]->setLabelColor( QColor( 0, 0, 0 ) );

    // Helper ePins to stamp one-way dependencies between pins
    setNumEpins( 8 ); // 3: out<-in, 4: out<-ref, 5: in<-out, 6: in<-ref, 7: ref<-out

    for( int i=3; i<7; ++i ) m_ePin[i]->setCircuitPin( m_ePin[i<5 ? 1 : 0] ); // Current animation

    m_connected = false;
    m_region = reg_off;

    Simulator::self()->addToUpdateList( this );

    addPropGroup( { tr("Main"), {
        new DoubProp<VoltReg>("Voltage", tr("Output Voltage"),"V"
                             , this, &VoltReg::outVolt, &VoltReg::setOutVolt )
    },0 } );

    setShowProp("Voltage");
    setPropStr( "Voltage", "1.2" );
}
VoltReg::~VoltReg(){}

void VoltReg::initialize()
{
    m_region = reg_off;
}

void VoltReg::stamp()
{
    for( int i=3; i<8; ++i ) m_ePin[i]->setEnode( nullptr );

    eNode* in  = m_ePin[0]->getEnode();
    eNode* out = m_ePin[1]->getEnode();
    eNode* ref = m_ePin[2]->getEnode();

    m_connected = m_ePin[0]->isConnected()
               && m_ePin[1]->isConnected()
               && m_ePin[2]->isConnected()
               && in != out && ref != out;

    if( !m_connected ) return;

    in->addToNoLinList( this );
    out->addToNoLinList( this );
    ref->addToNoLinList( this );

    m_ePin[0]->setEnodeComp( out );
    m_ePin[1]->setEnodeComp( in );
    m_ePin[0]->createCurrent();
    m_ePin[1]->createCurrent();

    eNode* row[5] = { out, out, in , in , ref };
    eNode* col[5] = { in , ref, out, ref, out }; // ref<-out is always 0, but they must be solved together
    for( int i=0; i<5; ++i )
    {
        if( row[i] == col[i] ) continue;
        m_ePin[i+3]->setEnode( row[i] );
        m_ePin[i+3]->addSingAdm( col[i], 0 );
    }
    stampRegion();
}

void VoltReg::updateStep()
{
    if( !m_changed ) return;
    m_changed = false;

    if( m_connected ) stampRegion();
}

void VoltReg::voltChanged() // Called when any pin node change volt
{
    if( !m_connected ) return;

    region_t region = getRegion();
    if( region == m_region ) return; // Converged: the matrix already solved the output

    m_region = region;
    stampRegion();
    Simulator::self()->notCorverged();
}

VoltReg::region_t VoltReg::getRegion() // Region for the actual voltages
{
    double outVolt  = m_ePin[1]->getVoltage();
    double regulate = m_ePin[2]->getVoltage() + m_vRef;
    double dropout  = m_ePin[0]->getVoltage() - dropVolt;

    if( m_region == reg_off ) // Current only goes from input to output
    {
        if( outVolt > qMin( regulate, dropout )-tol ) return reg_off;
        return dropout < regulate ? reg_dropout : reg_regulate;
    }
    if( m_region == reg_regulate )
    {
        if( dropout < regulate-tol ) return reg_dropout;
        return outVolt > regulate+tol ? reg_off : reg_regulate;
    }
    if( outVolt > dropout+tol ) return reg_off;
    return dropout > regulate+tol ? reg_regulate : reg_dropout;
}

void VoltReg::stampRegion()
{
    double admIn = 0, admOut = 0;           // Admitance between input and output
    double outIn = 0, outRef = 0;           // Dependency of output on: in, ref
    double inOut = 0, inRef  = 0;           // Dependency of input on: out, ref
    double current = 0;                     // From input to output

    if( m_region == reg_regulate )          // Output is a voltage source: ref + m_vRef
    {
        admOut  = regAdmit;                 // Input provides the same current
        outIn   =-regAdmit;                 // Input voltage doesn't affect output
        outRef  = regAdmit;
        inOut   = regAdmit;
        inRef   =-regAdmit;
        current = regAdmit*m_vRef;
    }
    else if( m_region == reg_dropout )      // Output is: input - dropVolt
    {
        admIn   = regAdmit;
        admOut  = regAdmit;
        current =-regAdmit*dropVolt;
    }
    else                                    // Off: only avoid a floating output
    {
        admOut  = 1e-9;
        outIn   =-1e-9;
        outRef  = 1e-9;
    }
    m_ePin[0]->stampAdmitance( admIn );
    m_ePin[1]->stampAdmitance( admOut );

    double single[4] = { outIn, outRef, inOut, inRef };
    for( int i=0; i<4; ++i ) if( m_ePin[i+3]->isConnected() ) m_ePin[i+3]->stampSingAdm( single[i] );

    m_ePin[0]->stampCurrent(-current );
    m_ePin[1]->stampCurrent( current );
}

void VoltReg::paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w )
{
    Component::paint( p, o, w );
    p->drawRect( m_area );

    Component::paintSelected( p );
}
