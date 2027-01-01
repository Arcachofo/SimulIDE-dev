/***************************************************************************
 *   Copyright (C) 2021 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "piccomparator.h"
#include "datautils.h"
#include "e_mcu.h"
#include "mcupin.h"
#include "mcuvref.h"

PicComp* PicComp::createComparator( eMcu* mcu, QString name, int type ) // Static
{
    switch( type ){
        case 01: return new PicComp01( mcu, name );
        case 02: return new PicComp02( mcu, name );
        case 03: return new PicComp03( mcu, name );
        case 11: return new PicComp11( mcu, name );
        case 12: return new PicComp12( mcu, name );
        case 40: return new PicComp18( mcu, name );
        default: return nullptr;
    }
}

PicComp::PicComp( eMcu* mcu, QString name )
       : McuComp( mcu, name )
{
    m_inv = false;
}
PicComp::~PicComp(){}

void PicComp::setup()
{
    McuVref* vref = m_mcu->vrefModule();
    if( vref ) vref->addCallBack( this, true ); // Vref Module will update vref if changed.
}

void PicComp::initialize()
{
    McuComp::initialize();
    m_pinP = nullptr;
    m_pinN = nullptr;
    m_pinOut = nullptr;
    m_enabled = false;
}

void PicComp::voltChanged()
{
    if( !m_enabled ) return;

    double vRef = m_fixVref ? m_vref : m_pinP->getVoltage();
    bool compOut = vRef > m_pinN->getVoltage() ;
    if( m_inv ) compOut = !compOut;

    if( m_compOut != compOut )
    {
        m_compOut = compOut;
        m_interrupt->raise();
        if( m_pinOut ) m_pinOut->setOutState( m_compOut );

        if( m_compOut ) setRegBits( m_COUT );
        else            clearRegBits( m_COUT );
    }
}

void PicComp::connect( McuPin* pinN, McuPin* pinP, McuPin* pinOut )
{
    if( pinN != m_pinN )
    {
        if( m_pinN ) m_pinN->changeCallBack( this, false );
        if( pinN )   pinN->changeCallBack( this, true );
        m_pinN = pinN;
    }
    if( pinP != m_pinP )
    {
        if( m_pinP ) m_pinP->changeCallBack( this, false );
        if( pinP )   pinP->changeCallBack( this, true );
        m_pinP = pinP;
    }
    if( pinOut != m_pinOut )
    {
        if( m_pinOut ) m_pinOut->controlPin( false, false );
        if( pinOut )   pinOut->controlPin( true, false );

        m_pinOut = pinOut;
    }
    if( m_pinN ) voltChanged(); // Update Comparator state
}

//-------------------------------------------------------------
// Type 0: 16f627 comparators  --------------------------------

PicComp0::PicComp0( eMcu* mcu, QString name )
        : PicComp( mcu, name )
{
    m_cis = false;
}
PicComp0::~PicComp0(){}

void PicComp0::setup()
{
    PicComp::setup();

    m_CM  = getRegBits("CM0,CM1,CM2", m_mcu );
    m_CIS = getRegBits("CIS", m_mcu );
}

void PicComp0::configureA( uint8_t newCMCON )
{
    m_cis = getRegBitsBool( newCMCON, m_CIS );
    m_inv = getRegBitsBool( newCMCON, m_CINV );

    uint8_t mode = getRegBitsVal( newCMCON, m_CM );
    if( mode != m_mode )
    {
        m_mode = mode;
        m_fixVref = false;
        m_enabled = true;
        setMode( mode );
    }
    voltChanged();
}

//-------------------------------------------------------------
// Type 01: 16f627 comparator 1 -------------------------------

PicComp01::PicComp01( eMcu* mcu, QString name )
         : PicComp0( mcu, name )
{
}
PicComp01::~PicComp01(){}

void PicComp01::setup()
{
    PicComp0::setup();

    m_CINV = getRegBits("C1INV", m_mcu );
    m_COUT = getRegBits("C1OUT", m_mcu );
}

void PicComp01::setMode( uint8_t mode )
{
    McuPin* pinN = m_cis ? m_pins[1] : m_pins[0];

    switch ( mode ) {
        case 0: m_enabled = false; connect( m_pins[0], m_pins[1], nullptr   ); break;
        case 1:                    connect( pinN     , m_pins[2], nullptr   ); break;
        case 2: m_fixVref = true;  connect( pinN     , nullptr  , nullptr   ); break;
        case 3:                    connect( m_pins[0], m_pins[2], nullptr   ); break;
        case 4:                    connect( m_pins[0], m_pins[1], nullptr   ); break;
        case 5: m_enabled = false; connect( nullptr  , nullptr  , nullptr   ); break;
        case 6:                    connect( m_pins[0], m_pins[2], m_pins[1] ); break;
        case 7: m_enabled = false; connect( nullptr  , nullptr  , nullptr   ); break;
    }
}

//-------------------------------------------------------------
// Type 02: 16f627 comparator 2 -------------------------------

PicComp02::PicComp02( eMcu* mcu, QString name )
         : PicComp0( mcu, name )
{
}
PicComp02::~PicComp02(){}

void PicComp02::setup()
{
    PicComp0::setup();

    m_CINV = getRegBits("C2INV", m_mcu );
    m_COUT = getRegBits("C2OUT", m_mcu );
}

void PicComp02::setMode( uint8_t mode )
{
    McuPin* pinN = m_cis ? m_pins[1] : m_pins[0];

    switch ( mode ) {
        case 0: m_enabled = false;
        case 1:                    connect( m_pins[0], m_pins[1], nullptr      ); break;
        case 2: m_fixVref = true;  connect( pinN     , nullptr     , nullptr      ); break;
        case 3:                                                                // Fallthrough
        case 4:                                                                // Fallthrough
        case 5:                    connect( m_pins[0], m_pins[1], m_pins[2] ); break;
        case 6:                    connect( m_pins[0], m_pins[1], nullptr      ); break;
        case 7: m_enabled = false; connect( nullptr     , nullptr     , nullptr      ); break;
    }
}

//-------------------------------------------------------------
// Type 01: 16f629 comparator ---------------------------------

PicComp03::PicComp03( eMcu* mcu, QString name )
         : PicComp0( mcu, name )
{
}
PicComp03::~PicComp03(){}

void PicComp03::setup()
{
    PicComp0::setup();

    m_CINV = getRegBits("CINV", m_mcu );
    m_COUT = getRegBits("COUT", m_mcu );
}

void PicComp03::setMode( uint8_t mode )
{
    McuPin* pinO = nullptr;
    McuPin* pinN = m_cis ? m_pins[1] : m_pins[0];

    switch ( mode ) {
        case 0: m_enabled = false; connect( m_pins[0], m_pins[1], nullptr      ); break;
        case 1:                    connect( m_pins[0], m_pins[1], m_pins[2] ); break;
        case 2:                    connect( m_pins[0], m_pins[1], nullptr      ); break;
        case 3: m_fixVref = true;  connect( m_pins[0], nullptr     , m_pins[2] ); break;
        case 4: m_fixVref = true;  connect( m_pins[0], nullptr     , nullptr      ); break;
        case 5:                                             pinO = m_pins[2];  // Fallthrough
        case 6: m_fixVref = true;  connect( pinN     , nullptr     , pinO      ); break;
        case 7: m_enabled = false; connect( nullptr     , nullptr     , nullptr      ); break;
    }
}

//-------------------------------------------------------------
// Type 1: 16f88x comparators  --------------------------------

PicComp1::PicComp1( eMcu* mcu, QString name )
        : PicComp( mcu, name )
{
}
PicComp1::~PicComp1(){}

void PicComp1::setup()
{
    PicComp::setup();

    QString n = m_name.right(1); // name="Comp01" => n="1"

    m_CxON = getRegBits("C"+n+"ON", m_mcu );
    m_COUT = getRegBits("C"+n+"OUT", m_mcu );
    m_CxOE = getRegBits("C"+n+"OE", m_mcu );
    m_CINV = getRegBits("C"+n+"POL", m_mcu );
    m_CxR  = getRegBits("C"+n+"R", m_mcu );
    m_CxCH = getRegBits("C"+n+"CH0,C"+n+"CH1", m_mcu );
}

void PicComp1::configureA( uint8_t newCMxCON0 )
{
    if( newCMxCON0 == m_mode ) return;
    m_mode = newCMxCON0;

    m_enabled = getRegBitsBool( newCMxCON0, m_CxON );
    if( !m_enabled )
    {
        connect( nullptr, nullptr, nullptr );
        return;
    }
    bool OE = getRegBitsBool( newCMxCON0, m_CxOE );
    McuPin* pinOut = OE ? m_pins[5] : nullptr;

    m_inv     = getRegBitsBool( newCMxCON0, m_CINV );
    m_fixVref = getRegBitsBool( newCMxCON0, m_CxR );

    uint8_t channel = getRegBitsVal( newCMxCON0, m_CxCH );
    connect( m_pins[channel], m_pins[4], pinOut );
}

//-------------------------------------------------------------
// Type 11: 16f88x comparator 1 -------------------------------

PicComp11::PicComp11( eMcu* mcu, QString name )
         : PicComp1( mcu, name )
{

}
PicComp11::~PicComp11(){}

void PicComp11::configureC( uint8_t newSRCON )
{

}

//-------------------------------------------------------------
// Type 12: 16f88x comparator 2 -------------------------------

PicComp12::PicComp12( eMcu* mcu, QString name )
         : PicComp1( mcu, name )
{

}
PicComp12::~PicComp12(){}

void PicComp12::configureB( uint8_t newCM2CON1 )
{

}

void PicComp12::configureC( uint8_t newSRCON )
{

}

//-------------------------------------------------------------
// Type 20: 16f1826 comparators  ------------------------------

PicComp20::PicComp20( eMcu* mcu, QString name )
         : PicComp( mcu, name )
{

}
PicComp20::~PicComp20(){}

void PicComp20::configureA( uint8_t newCMxCON0 )
{

}

void PicComp20::configureB( uint8_t newCMxCON1 )
{

}

//-------------------------------------------------------------
// Type 40: 18F4520 comparators -------------------------------

PicComp18::PicComp18( eMcu* mcu, QString name )
         : PicComp( mcu, name )
{
    m_n = name.right(1).toInt();
    m_cvrCfg = 0;
    for( int i=0; i<6; ++i ) m_RA[i] = nullptr;
}
PicComp18::~PicComp18(){}

void PicComp18::setup()
{
    for( int i=0; i<6; ++i ) m_RA[i] = m_mcu->getMcuPin( "PORTA"+QString::number(i) );

    QString n = QString::number( m_n );
    m_CM    = getRegBits( "CM0,CM1,CM2", m_mcu );
    m_CIS   = getRegBits( "CIS", m_mcu );
    m_CINV  = getRegBits( "C"+n+"INV", m_mcu );
    m_COUT  = getRegBits( "C"+n+"OUT", m_mcu );
    m_CVR   = getRegBits( "CVR0,CVR1,CVR2,CVR3", m_mcu );
    m_CVREN = getRegBits( "CVREN", m_mcu );
    m_CVRR  = getRegBits( "CVRR", m_mcu );
    m_CVRSS = getRegBits( "CVRSS", m_mcu );
}

void PicComp18::configureA( uint8_t newCMCON ) // CMCON written (watcher runs before the store)
{
    uint8_t mode = getRegBitsVal( newCMCON, m_CM );
    bool cis = getRegBitsBool( newCMCON, m_CIS );
    m_inv = getRegBitsBool( newCMCON, m_CINV );

    bool en = false, fix = false, out = false;
    McuPin* pinN = nullptr;
    McuPin* pinP = nullptr;
    McuPin* pinO = nullptr;

    if( m_n == 1 )  // C1: VIN- RA0 (RA3 if CIS in mode 6), VIN+ RA3, output RA4
    {
        switch( mode ){
            case 1: en = true; out = true; break; // One independent comparator with output
            case 2: en = true;             break; // Two independent comparators
            case 3: en = true; out = true; break; // Two independent comparators with outputs
            case 4: en = true;             break; // Two common reference comparators
            case 5: en = true; out = true; break; // Two common reference comparators with outputs
            case 6: en = true; fix = true; break; // Four inputs multiplexed: VIN+ = CVREF
            default:                       break;
        }
        if( en ){
            pinN = (mode == 6 && cis) ? m_RA[3] : m_RA[0];
            pinP = fix ? nullptr : m_RA[3];
            pinO = out ? m_RA[4] : nullptr;
        }
    }
    else            // C2: VIN- RA1 (RA2 if CIS in mode 6), VIN+ RA2 (indep) or RA3 (common), output RA5
    {
        switch( mode ){
            case 2: en = true;             break;
            case 3: en = true; out = true; break;
            case 4: en = true;             break;
            case 5: en = true; out = true; break;
            case 6: en = true; fix = true; break;
            default:                       break;
        }
        if( en ){
            pinN = (mode == 6 && cis) ? m_RA[2] : m_RA[1];
            pinP = fix ? nullptr : ( (mode == 2 || mode == 3) ? m_RA[2] : m_RA[3] );
            pinO = out ? m_RA[5] : nullptr;
        }
    }

    m_enabled = en;
    m_fixVref = fix;
    connect( pinN, pinP, pinO ); // Calls voltChanged() when enabled
    if( !en ) m_compOut = false;

    // Keep this comparator's output bit in the value the watcher is about to store.
    int v = (m_mcu->m_regOverride >= 0) ? m_mcu->m_regOverride : newCMCON;
    v = m_compOut ? (v | m_COUT.mask) : (v & ~m_COUT.mask);
    m_mcu->m_regOverride = v;
}

void PicComp18::configureB( uint8_t newCVRCON ) // CVRCON written
{
    m_cvrCfg = newCVRCON;
    if( m_enabled && m_fixVref ) voltChanged();
}

void PicComp18::voltChanged()
{
    if( !m_enabled ) return;
    if( m_fixVref ) m_vref = cvrefVoltage();

    bool out = compare();
    if( out != m_compOut )
    {
        m_compOut = out;
        writeRegBits( m_COUT, out ); // Used by the callbacks of this interrupt
        if( m_interrupt ) m_interrupt->raise();
        if( m_pinOut ) m_pinOut->setOutState( m_compOut );
    }
    writeRegBits( m_COUT, m_compOut );
}

bool PicComp18::compare()
{
    double vP = m_fixVref ? m_vref : m_pinP->getVoltage();
    bool out = vP > m_pinN->getVoltage();
    return m_inv ? !out : out;
}

// CVREF: CVRR=1: VRSRC*CVR/24; CVRR=0: VRSRC/4 + VRSRC*CVR/32.
// VRSRC = VDD-VSS, or VREF+ - VREF- when CVRSS=1.
double PicComp18::cvrefVoltage()
{
    if( !getRegBitsBool( m_cvrCfg, m_CVREN ) ) return 0;

    double vRange = m_mcu->vdd();
    if( getRegBitsBool( m_cvrCfg, m_CVRSS ) && m_RA[3] && m_RA[2] )
        vRange = m_RA[3]->getVoltage() - m_RA[2]->getVoltage();

    uint8_t cvr = getRegBitsVal( m_cvrCfg, m_CVR );
    if( getRegBitsBool( m_cvrCfg, m_CVRR ) ) return vRange*cvr/24.0;
    return vRange/4.0 + vRange*cvr/32.0;
}
