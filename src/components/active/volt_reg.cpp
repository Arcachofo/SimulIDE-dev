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

static const double regAdmit = 1e4;  // Output admitance: 0.1 mOhm
static const double leakAdm  = 1e-9; // Avoid a floating output
static const double currTol  = 1e-6; // Avoid jumping between regions at the limit
static const double gndVolt  = 1;    // Ground current is complete from this voltage at input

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
    setNumEpins( 10 ); // 3: out<-in, 4: out<-ref, 5: in<-out, 6: in<-ref, 7: ref<-out, 8-9: ground current

    for( int i=3; i<7; ++i ) m_ePin[i]->setCircuitPin( m_ePin[i<5 ? 1 : 0] ); // Current animation
    m_ePin[8]->setCircuitPin( m_ePin[0] );
    m_ePin[9]->setCircuitPin( m_ePin[2] );

    m_connected = false;
    m_region    = reg_off;
    m_gndRegion = gnd_off;

    m_dropOut    = 0.7;
    m_maxCurrent = 0;
    m_gndCurrent = 0;

    Simulator::self()->addToUpdateList( this );

    addPropGroup( { tr("Main"), {
        new DoubProp<VoltReg>("Voltage", tr("Output Voltage"),"V"
                             , this, &VoltReg::outVolt, &VoltReg::setOutVolt ),

        new DoubProp<VoltReg>("Dropout", tr("Dropout Voltage"),"V"
                             , this, &VoltReg::dropOut, &VoltReg::setDropOut ),

        new DoubProp<VoltReg>("MaxCurrent", tr("Maximum Current"),"A"
                             , this, &VoltReg::maxCurrent, &VoltReg::setMaxCurrent ),

        new DoubProp<VoltReg>("GndCurrent", tr("Ground Current"),"mA"
                             , this, &VoltReg::gndCurrent, &VoltReg::setGndCurrent )
    },0 } );

    setShowProp("Voltage");
    setPropStr( "Voltage", "1.2" );
}
VoltReg::~VoltReg(){}

void VoltReg::initialize()
{
    m_region    = reg_off;
    m_gndRegion = gnd_off;
}

void VoltReg::stamp()
{
    for( int i=3; i<10; ++i ) m_ePin[i]->setEnode( nullptr );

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
    if( in != ref )
    {
        m_ePin[8]->setEnode( in );
        m_ePin[9]->setEnode( ref );
        m_ePin[8]->setEnodeComp( ref );
        m_ePin[9]->setEnodeComp( in );
        m_ePin[8]->createCurrent();
        m_ePin[9]->createCurrent();
    }
    stampRegion();
    stampGndCurrent();
}

void VoltReg::updateStep()
{
    if( !m_changed ) return;
    m_changed = false;

    if( !m_connected ) return;
    stampRegion();
    stampGndCurrent();
    voltChanged(); // Region can change even if no voltage changes
}

void VoltReg::voltChanged() // Called when any pin node change volt
{
    if( !m_connected ) return;

    region_t region = getRegion();
    if( region != m_region )
    {
        m_region = region;
        stampRegion();
        Simulator::self()->notCorverged();
    }
    gnd_t gndRegion = getGndRegion();
    if( gndRegion != m_gndRegion )
    {
        m_gndRegion = gndRegion;
        stampGndCurrent();
        Simulator::self()->notCorverged();
    }
}

VoltReg::region_t VoltReg::getRegion() // Region for the actual voltages
{
    double outVolt = m_ePin[1]->getVoltage();

    // Output current needed to reach each voltage. The lowest one is the valid one
    double regulate = regAdmit*( m_ePin[2]->getVoltage()+m_vRef    - outVolt );
    double dropout  = regAdmit*( m_ePin[0]->getVoltage()-m_dropOut - outVolt );
    double limit    = m_maxCurrent > 0 ? m_maxCurrent : 1e12;

    switch( m_region )
    {
        case reg_off:       // Current only goes from input to output
            if( qMin( regulate, dropout ) < currTol ) return reg_off;
            break;
        case reg_regulate:  // First check input: it can be too low for this current
            if( dropout  < regulate-currTol ) return reg_dropout;
            if( regulate < -currTol         ) return reg_off;
            if( regulate > limit+currTol    ) return reg_limit;
            return reg_regulate;
        case reg_dropout:
            if( dropout  < -currTol         ) return reg_off;
            if( regulate < dropout-currTol  ) return reg_regulate;
            if( dropout  > limit+currTol    ) return reg_limit;
            return reg_dropout;
        case reg_limit:
            if( qMin( regulate, dropout ) > limit-currTol ) return reg_limit;
            break;
    }
    return dropout < regulate ? reg_dropout : reg_regulate;
}

VoltReg::gnd_t VoltReg::getGndRegion()
{
    if( m_gndCurrent == 0 ) return gnd_off;

    double volt = m_ePin[0]->getVoltage()-m_ePin[2]->getVoltage();
    double tol  = 1e-9;

    if( volt < (m_gndRegion == gnd_off ? tol : -tol) ) return gnd_off;
    if( volt > gndVolt+(m_gndRegion == gnd_on ? -tol : tol) ) return gnd_on;
    return gnd_start;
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
        current =-regAdmit*m_dropOut;
    }
    else                                    // Off or limit: current doesn't depend on voltages
    {
        admOut  = leakAdm;
        outIn   =-leakAdm;
        outRef  = leakAdm;
        if( m_region == reg_limit ) current = m_maxCurrent;
    }
    m_ePin[0]->stampAdmitance( admIn );
    m_ePin[1]->stampAdmitance( admOut );

    double single[4] = { outIn, outRef, inOut, inRef };
    for( int i=0; i<4; ++i ) if( m_ePin[i+3]->isConnected() ) m_ePin[i+3]->stampSingAdm( single[i] );

    m_ePin[0]->stampCurrent(-current );
    m_ePin[1]->stampCurrent( current );
}

void VoltReg::stampGndCurrent() // From input to ref
{
    if( !m_ePin[8]->isConnected() ) return;

    double adm     = (m_gndRegion == gnd_start) ? m_gndCurrent/gndVolt : 0; // Grows with input voltage
    double current = (m_gndRegion == gnd_on   ) ? m_gndCurrent : 0;

    m_ePin[8]->stampAdmitance( adm );
    m_ePin[9]->stampAdmitance( adm );
    m_ePin[8]->stampCurrent(-current );
    m_ePin[9]->stampCurrent( current );
}

void VoltReg::setDropOut( double v )
{
    m_dropOut = qMax( 0.0, v );
    m_changed = true;
}

void VoltReg::setMaxCurrent( double c )
{
    m_maxCurrent = qMax( 0.0, c );
    m_changed = true;
}

void VoltReg::setGndCurrent( double c )
{
    m_gndCurrent = qMax( 0.0, c );
    m_changed = true;
}

void VoltReg::paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w )
{
    Component::paint( p, o, w );
    p->drawRect( m_area );

    Component::paintSelected( p );
}
