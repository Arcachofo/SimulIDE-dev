/***************************************************************************
 *   Copyright (C) 2012 by Santiago González                               *
 *                                                                         *
 *   License: AGPL-3.0                                                     *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include <QtMath>

#include "voltmeter.h"
#include "itemlibrary.h"
#include "simulator.h"
#include "e-pin.h"

#include "stringprop.h"

#define tr(str) simulideTr("Voltimeter",str)

Component* Voltimeter::construct( QString type, QString id )
{ return new Voltimeter( type, id ); }

LibraryItem* Voltimeter::libraryItem()
{
    return new LibraryItem(
        tr("Voltmeter"),
        "Meters",
        "voltimeter.png",
        "Voltimeter",
        Voltimeter::construct);
}

Voltimeter::Voltimeter( QString type, QString id )
    : Meter( type, id )
{
    m_unit = "V";
    m_acMode = false;
    setResistance( high_imp );
    m_display.setText( " 0.000\n V");

    Voltimeter::initialize();

    QString modes = "DC,AC;"+tr("DC")+","+tr("AC");

    addPropGroup( { tr("Main"), {
        new StrProp<Voltimeter>("Mode", tr("Mode"), modes
                              , this, &Voltimeter::mode, &Voltimeter::setMode,0,"enum" ),
    },0 } );
}
Voltimeter::~Voltimeter(){}

void Voltimeter::setMode( QString m )
{
    m_acMode = ( m == "AC" );
    update();
}

void Voltimeter::initialize()
{
    Meter::initialize();

    m_lastVolt = 0;
    m_lastTime = 0;

    m_accum    = 0;
    m_accumSq  = 0;
    m_vMin     = 0;
    m_vMax     = 0;
    m_winStart = 0;

    m_fAccum   = 0;
    m_fAccumSq = 0;
    m_fMin     = 0;
    m_fMax     = 0;
    m_fStart   = 0;

    m_ref         = 0;
    m_hyst        = 0;
    m_above       = false;
    m_synced      = false;
    m_lastCross   = 0;
    m_period      = 0;

    m_haveRead    = false;
    m_firstWindow = true;
    m_reading     = 0;
    m_readRange   = 0;
}

void Voltimeter::stamp()          // Called at Simulation Start
{
    Meter::stamp();

    // Every node change is reported to us so the integrals below are exact: the
    // voltage is piecewise constant between callbacks, so summing V.dt over the
    // intervals is the true mean, not a sampling approximation of it.
    m_ePin[0]->changeCallBack( this );
    m_ePin[1]->changeCallBack( this );

    Voltimeter::initialize();

    m_lastVolt  = instantValue();
    m_lastTime  = Simulator::self()->circTime();
    m_winStart  = m_lastTime;
    m_fStart    = m_lastTime;
    m_ref       = m_lastVolt;
    m_vMin = m_vMax = m_fMin = m_fMax = m_lastVolt;
    m_dispValue = m_lastVolt;
}

void Voltimeter::voltChanged()
{
    accumulate( Simulator::self()->circTime() );
}

void Voltimeter::updateStep()
{
    uint64_t now = Simulator::self()->circTime();
    accumulate( now );

    double fSpan = (double)( now-m_fStart );
    double volt;

    if( !m_acMode ) // DC Mode: always use frame mean m_fAccum/fSpan
    {
        if( fSpan > 0 ) volt  = m_fAccum / fSpan;
        else            volt  = m_lastVolt;
    }
    else // AC Mode
    {
        bool periodic = m_period > 0 && ( now-m_lastCross ) < 2*m_period+minWindow;

        if( periodic && m_haveRead ) volt  = m_reading;
        else if( fSpan > 0 ) volt = reading( m_fAccum, m_fAccumSq, fSpan );
        else volt  = 0.0;
    }

    m_fAccum   = 0;
    m_fAccumSq = 0;
    m_fMin = m_fMax = m_lastVolt;
    m_fStart = now;

    if( volt != m_dispValue ){
        m_dispValue = volt;
        Meter::updateStep();
    }
}

void Voltimeter::accumulate( uint64_t now )
{
    if( now > m_lastTime )
    {
        double dt = (double)( now-m_lastTime );
        double sq = m_lastVolt*m_lastVolt*dt;

        m_accum    += m_lastVolt*dt;
        m_accumSq  += sq;
        m_fAccum   += m_lastVolt*dt;
        m_fAccumSq += sq;
    }
    m_lastTime = now;

    double volt = instantValue();
    m_lastVolt  = volt;

    if( volt < m_vMin ) m_vMin = volt;
    if( volt > m_vMax ) m_vMax = volt;
    if( volt < m_fMin ) m_fMin = volt;
    if( volt > m_fMax ) m_fMax = volt;

    // A rising crossing of the reference band ends a period. The band keeps
    // solver noise on a DC node from being read as a very fast wave.
    if( m_above ){ if( volt < m_ref-m_hyst ) m_above = false; return; }
    if( volt <= m_ref+m_hyst ) return;

    m_above = true;

    if( m_synced )
    {
        m_period = now-m_lastCross;
        m_lastCross = now;
        if( now-m_winStart >= minWindow ) closeWindow( now ); // Whole periods only
    }
    else{                                  // Align the window on this first crossing
        m_synced    = true;
        m_period    = 0;
        m_lastCross = now;
        closeWindow( now );
    }
}

void Voltimeter::closeWindow( uint64_t now )
{
    double span = (double)( now-m_winStart );

    if( span > 0 )
    {
        double mean = m_accum/span;

        if( m_firstWindow )
        {
            m_firstWindow = false; // Discard startup window without setting m_haveRead
        }
        else
        {
            m_reading   = reading( m_accum, m_accumSq, span );
            m_readRange = qMax( qFabs( mean ), m_vMax-m_vMin );
            m_haveRead  = true;
        }

        // Track the signal with the reference and the dead band, so the crossing
        // test keeps working as the level or the amplitude moves.
        m_ref  = ( m_vMax+m_vMin )/2;
        m_hyst = ( m_vMax-m_vMin )/20;
    }
    m_accum   = 0;
    m_accumSq = 0;
    m_vMin = m_vMax = m_lastVolt;
    m_winStart = now;
}

double Voltimeter::reading( double accum, double accumSq, double span )
{
    double mean = accum/span;
    if( !m_acMode ) return mean;

    return qSqrt( qMax( 0.0, accumSq/span-mean*mean ) ); // RMS of the AC component
}

double Voltimeter::instantValue()
{
    return m_ePin[0]->getVoltage()-m_ePin[1]->getVoltage();
}

// Pin-to-pin voltage as it stands right now, with no dependency on when
// updateStep() last ran. This is deliberately the un-averaged value: a testbench
// wants the circuit state at the moment it asks, while the on-canvas display
// wants the meter-like reading produced by updateStep().
/// double Voltimeter::liveValue()
/// {
///     return instantValue();
/// }
