/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QPainter>

#include <QtMath>

#include "op_amp.h"
#include "itemlibrary.h"
#include "propdialog.h"
#include "connector.h"
#include "simulator.h"
#include "e-node.h"
#include "iopin.h"

#include "doubleprop.h"
#include "boolprop.h"

#define tr(str) simulideTr("OpAmp",str)

Component* OpAmp::construct( QString type, QString id )
{ return new OpAmp( type, id ); }

LibraryItem* OpAmp::libraryItem()
{
    return new LibraryItem(
        tr("OpAmp"),
        "Other Active",
        "opamp.png",
        "opAmp",
        OpAmp::construct );
}

OpAmp::OpAmp( QString type, QString id )
     : Component( type, id )
     , eElement( id )
{
    m_area = QRect(-18, -8*2, 36, 8*2*2 );
    setLabelPos(-16,-32, 0);

    m_pin.resize( 5 );
    m_pin[0] = m_inputP = new IoPin( 180, QPoint(-16-8,-8), id+"-inputNinv", 0, this, input );
    m_pin[0]->setFontSize( 9 );
    m_pin[0]->setSpace( 1.7 );
    m_pin[0]->setLabelText("+");
    m_pin[0]->setLabelColor( Qt::red );

    m_pin[1] = m_inputN = new IoPin( 180, QPoint(-16-8, 8), id+"-inputInv", 1, this, input );
    m_pin[1]->setFontSize( 9 );
    m_pin[1]->setSpace( 1.7 );
    m_pin[1]->setLabelText("–");  // U+2013
    m_pin[1]->setLabelColor( QColor( 0, 0, 0 ) );

    m_output = new IoPin( 0, QPoint( 16+8, 0), id+"-output",   2, this, source );
    m_pin[2] = m_output;

    m_pin[3] = new Pin( 90, QPoint(0,-16), id+"-powerPos", 3, this );
    m_pin[3]->setFontSize( 9 );
    m_pin[3]->setSpace( 1.7 );
    m_pin[3]->setLabelText("+");
    m_pin[3]->setLabelColor( Qt::red );

    m_pin[4] = new Pin( 270, QPoint(0, 16), id+"-powerNeg", 4, this );
    m_pin[4]->setFontSize( 9 );
    m_pin[4]->setSpace( 1.7 );
    m_pin[4]->setLabelText("–");  // U+2013
    m_pin[4]->setLabelColor( QColor( 0, 0, 0 ) );
    
    // Helper ePins to stamp the dependency of the output on pins 0, 1, 3 and 4,
    setNumEpins( 8 ); // 0-3 at output node, 4-7 at pin 0, 1, 3, 4 nodes

    m_switchPins = false;
    setPowerPins( false );

    m_gain = 1000;
    m_outImp = low_imp;
    m_voltPosDef = 5;
    m_voltNegDef = 0;

    Simulator::self()->addToUpdateList( this );

    addPropGroup( { tr("Main"), {
        new DoubProp<OpAmp>("Gain", tr("Gain"),""
                           , this, &OpAmp::gain, &OpAmp::setGain ),

        new DoubProp<OpAmp>("Out_Imped", tr("Output Impedance"),"Ω"
                           , this, &OpAmp::outImp, &OpAmp::setOutImp )
    },0 } );

    addPropGroup( { tr("Supply"), {
        new BoolProp<OpAmp>("Power_Pins", tr("Use Supply Pins"),""
                           , this, &OpAmp::powerPins, &OpAmp::setPowerPins, propNoCopy ),

        new BoolProp<OpAmp>("Switch_Pins", tr("Switch Supply Pins"),""
                           , this, &OpAmp::switchPins, &OpAmp::setSwitchPins, propNoCopy ),

        new DoubProp<OpAmp>("Volt_Pos", tr("V+"),"V"
                           , this, &OpAmp::voltPos,&OpAmp::setVoltPos ),

        new DoubProp<OpAmp>("Volt_Neg", tr("V-"),"V"
                           , this, &OpAmp::voltNeg, &OpAmp::setVoltNeg ),
    },0 } );
}
OpAmp::~OpAmp(){}

void OpAmp::initialize()
{
    m_region     = reg_none;
    m_lastRegion = reg_none;
    m_returns    = 0;
}

void OpAmp::stamp()
{
    if( !m_output->isConnected() ) return;

    eNode* outNode = m_output->getEnode();

    for( int i=0; i<4; ++i ) // V+in, V-in, V+, V-
    {
        m_ePin[i]->setEnode( nullptr );
        m_ePin[i+4]->setEnode( nullptr );

        if( i > 1 && !m_powerPins ) continue;

        eNode* node = m_pin[i<2 ? i : i+1]->getEnode();
        if( !node ) continue;

        node->addToNoLinList( this );
        if( node == outNode ) continue; // Goes to output admitance

        m_ePin[i]->setEnode( outNode );
        m_ePin[i]->addSingAdm( node, 0 );
        m_ePin[i+4]->setEnode( node );       // The output doesn't affect this node,
        m_ePin[i+4]->addSingAdm( outNode, 0 ); // but both must be solved together
    }
    outNode->addToNoLinList( this );

    m_output->createCurrent();
    m_output->setImpedance( m_outImp );

    Simulator::self()->addEvent( 1, this ); // Set the region even if no voltage changes
}

void OpAmp::runEvent()
{
    if( m_region == reg_none ) setRegion( reg_low );
    else                       voltChanged(); // First region could be wrong and not change any voltage: check again
}

void OpAmp::updateStep()
{
    if( !m_changed ) return;
    m_changed = false;

    stampRegion();
}

void OpAmp::voltChanged() // Called when any pin node change volt
{
    if( !m_output->isConnected() ) return;

    region_t region = getRegion();

    if( region == m_region ) // Converged: the matrix already solved the output
    {
        m_lastRegion = reg_none;
        m_returns = 0;
        return;
    }
    if( m_region == reg_linear && region == m_lastRegion ) // Returning to the same saturation
    {
        if( ++m_returns > 1 ) // Positive feedback: linear region is not stable, go to the other side
        {
            region = (region == reg_high) ? reg_low : reg_high;
            m_returns = 0;
        }
    }
    setRegion( region );
}

OpAmp::region_t OpAmp::getRegion() // Region for the actual voltages
{
    if( m_region == reg_none ) return reg_low; // Always start here

    double voltPos = m_powerPins ? m_pin[3]->getVoltage() : m_voltPosDef;
    double voltNeg = m_powerPins ? m_pin[4]->getVoltage() : m_voltNegDef;

    double out = m_gain*(m_inputP->getVoltage()-m_inputN->getVoltage());
    double tol = 1e-6 + m_gain*1e-12; // Avoid jumping between regions at the limit

    if( m_region == reg_linear )
    {
        if( out > voltPos+tol ) return reg_high;
        if( out < voltNeg-tol ) return reg_low;
        return reg_linear;
    }
    bool keep = (m_region == reg_high) ? out > voltPos-tol
                                       : out < voltNeg+tol;

    return keep ? m_region : reg_linear; // Always try the linear region before going to the other side
}

void OpAmp::setRegion( region_t region )
{
    m_lastRegion = m_region;
    m_region = region;
    stampRegion();
    Simulator::self()->notCorverged();
}

void OpAmp::stampRegion() // Output: voltage source depending on inputs or supply
{
    if( !m_output->isConnected() || m_region == reg_none ) return;

    double admit = 1/m_outImp;
    double source[4] = { 0, 0, 0, 0 }; // Dependency on: V+in, V-in, V+, V-
    double current = 0;

    if( m_region == reg_linear )
    {
        source[0] = admit*m_gain;
        source[1] =-admit*m_gain;
    }
    else if( m_powerPins ) source[m_region == reg_high ? 2 : 3] = admit;
    else current = admit*(m_region == reg_high ? m_voltPosDef : m_voltNegDef);

    double outAdmit = admit;
    for( int i=0; i<4; ++i )
    {
        if( i > 1 && !m_powerPins ) break;

        if( m_ePin[i]->isConnected() ) m_ePin[i]->stampSingAdm( source[i] );
        else if( m_pin[i<2 ? i : i+1]->getEnode() == m_output->getEnode() ) outAdmit -= source[i];
    }
    m_output->stampAdmitance( outAdmit );
    m_output->stampCurrent( current );
}

void OpAmp::setOutImp( double imp )
{
    if( imp < low_imp ) imp = low_imp;
    m_outImp = imp;
    m_changed = true;
    if( !Simulator::self()->isRunning() ) updateStep();
}

void OpAmp::setPowerPins( bool set )
{
    m_pin[3]->setEnabled( set );
    m_pin[3]->setVisible( set );
    m_pin[4]->setEnabled( set );
    m_pin[4]->setVisible( set );
    
    if( !set )
    {
        m_pin[3]->removeConnector();
        m_pin[4]->removeConnector();
    }
    m_powerPins = set;
    updtProperties();
}

void OpAmp::setSwitchPins( bool s )
{
    m_switchPins = s;
    int angleP = s ? 270 :  90;
    int angleN = s ?  90 : 270;
    qreal yP   = s ?  16 : -16;
    qreal yN   = s ? -16 :  16;

    m_pin[3]->setPinAngle( angleP );
    m_pin[3]->setY( yP );
    m_pin[4]->setPinAngle( angleN );
    m_pin[4]->setY( yN );
}

void OpAmp::updtProperties()
{
    if( !m_propDialog ) return;
    m_propDialog->showProp("Volt_Pos", !m_powerPins );
    m_propDialog->showProp("Volt_Neg", !m_powerPins );
    m_propDialog->showProp("Switch_Pins", m_powerPins );
    m_propDialog->adjustWidgets();
}

void OpAmp::slotProperties()
{
    Component::slotProperties();
    updtProperties();
}

QPainterPath OpAmp::shape() const
{
    QPainterPath path;
    
    QVector<QPointF> points;
    
    points << QPointF(-16,-16 )
           << QPointF(-16, 16 )
           << QPointF( 16,  1 )
           << QPointF( 16, -1 );
        
    path.addPolygon( QPolygonF(points) );
    path.closeSubpath();
    return path;
}

void OpAmp::paint( QPainter* p, const QStyleOptionGraphicsItem* o, QWidget* w )
{
    Component::paint( p, o, w );

    QPen pen = p->pen();
    pen.setWidth(2);
    p->setPen(pen);

 static const QPointF points[4] = {
        QPointF(-16,-16 ),
        QPointF(-16, 16 ),
        QPointF( 16,  1 ),
        QPointF( 16, -1 )            };

    p->drawPolygon(points, 4);

    Component::paintSelected( p );
}
