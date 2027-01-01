/***************************************************************************
 *   Copyright (C) 2023 by Santiago González                               *
 *                                                                         *
 ***( see copyright.txt file at root folder )*******************************/

#include "picintosc.h"
#include "datautils.h"
#include "regwatcher.h"
#include "simulator.h"
#include "mcupin.h"
#include "e_mcu.h"
#include "mcu.h"


PicIntOsc* PicIntOsc::createIntOsc( eMcu* mcu, QString name, QString type )
{
    if     ( type == ""   ) return new PicIntOsc( mcu, name );   // 16F876
    else if( type == "00" ) return new PicIntOsc00( mcu, name ); //
    else if( type == "01" ) return new PicIntOsc01( mcu, name ); // 16F627
    else if( type == "02" ) return new PicIntOsc02( mcu, name ); // 16F1825
    else if( type == "03" ) return new PicIntOsc03( mcu, name ); // 10F2xx
    else if( type == "04" ) return new PicIntOsc04( mcu, name ); // 12F50x
    else if( type == "18" ) return new PicIntOsc18( mcu, name ); // 18F4520
    return nullptr;
}

PicIntOsc::PicIntOsc( eMcu* mcu, QString name )
         : McuIntOsc( mcu, name )
{
    m_cfgWordCtrl = true;

    m_intOscFreq = 4*1e6; // 4 MHz (default)
}
PicIntOsc::~PicIntOsc(){}

void PicIntOsc::addClocked( eMcu* mcu, PicClocked* module )
{
    PicIntOsc* intOsc = dynamic_cast<PicIntOsc*>( mcu->intOsc() );
    if( intOsc && !intOsc->m_clocked.contains( module ) ) intOsc->m_clocked.append( module );
}

void PicIntOsc::setClock( double freq )
{
    uint64_t psInst = m_mcu->psInst();
    m_mcu->setFreq( freq );
    m_psInst = m_mcu->psInst()/2;

    if( m_mcu->psInst() == psInst ) return;
    for( PicClocked* module : m_clocked ) module->clockChanged();
}

void PicIntOsc::stamp()
{
    m_configFreq = m_mcu->freq();
    m_psInst = m_mcu->psInst()/2;
    if( m_cfgWordCtrl ) McuIntOsc::stamp();
}

void PicIntOsc::setPin( int n, McuPin* p )
{
    if     ( n == 0 ) m_clkOutPin = m_clkPin[0] = p; // RA6 16F886
    else if( n == 1 ) m_clkInPin  = m_clkPin[1] = p; // RA7 16F886
    else if( n == 2 ) m_clkOutPin = p;               // Ktal2 16F876
}

// -------------------------------------------

PicIntOsc00::PicIntOsc00( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
}
PicIntOsc00::~PicIntOsc00(){}

void PicIntOsc00::setup()
{
    m_SCS  = getRegBits("SCS", m_mcu );
    m_IRCF = getRegBits("IRCF0,IRCF1,IRCF2", m_mcu );
}

void PicIntOsc00::configureA( uint8_t newOSCCON )
{
    uint8_t ircf = getRegBitsVal( newOSCCON, m_IRCF );
    switch( ircf ) {
        case 0: m_intOscFreq = 31*1e3;  break; // 31  kHz (LFINTOSC)
        case 1: m_intOscFreq = 125*1e3; break; // 125 kHz
        case 2: m_intOscFreq = 250*1e3; break; // 250 kHz
        case 3: m_intOscFreq = 500*1e3; break; // 500 kHz
        case 4: m_intOscFreq = 1*1e6;   break; // 1 MHz
        case 5: m_intOscFreq = 2*1e6;   break; // 2 MHz
        case 6: m_intOscFreq = 4*1e6;   break; // 4 MHz (default)
        case 7: m_intOscFreq = 8*1e6;   break; // 8 MHz
    }
    m_cfgWordCtrl = !getRegBitsBool( newOSCCON, m_SCS );

    freqChanged();
}

bool PicIntOsc00::freqChanged()
{
    bool intOsc = !m_cfgWordCtrl || m_clkInIO; // Not controlled by CONFIG1 or controlled and set to INTOSC
    double freq = intOsc ? m_intOscFreq : m_mcu->component()->uiFreq();
    setClock( freq );
    //QString msg = intOsc ? "Internal" : "External";
    //qDebug() << msg<< "Clock"<< freq << "Hz" <<"\n";
    return true;
}

// -------------------------------------------

PicIntOsc01::PicIntOsc01( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
}
PicIntOsc01::~PicIntOsc01(){}

void PicIntOsc01::setup()
{
    m_OSCF = getRegBits("OSCF", m_mcu );
}

void PicIntOsc01::configureA( uint8_t newOSCCON )
{
    bool oscf = getRegBitsBool(  newOSCCON, m_OSCF );
    m_intOscFreq = oscf ? 4*1e6 : 48*1e3;

    freqChanged();
}

bool PicIntOsc01::freqChanged()
{
    double freq = m_clkInIO ? m_intOscFreq : m_mcu->component()->uiFreq(); // Not controlled by CONFIG1 or controlled and set to INTOSC
    setClock( freq );
    return true;
}

// -------------------------------------------

PicIntOsc02::PicIntOsc02( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
}
PicIntOsc02::~PicIntOsc02(){}

void PicIntOsc02::setup()
{
    m_SCS    = getRegBits("SCS0,SCS1", m_mcu );
    m_IRCF   = getRegBits("IRCF0,IRCF1,IRCF2,IRCF3", m_mcu );
    m_SPLLEN = getRegBits("SPLLEN", m_mcu );
}

void PicIntOsc02::configureA( uint8_t newOSCCON )
{
    uint8_t ircf = getRegBitsVal( newOSCCON, m_IRCF );
    switch( ircf ) {
        case  0: // Fallthrough
        case  1: m_intOscFreq = 31*1e3;    break; // 31  kHz
        case  2: // Fallthrough
        case  3: m_intOscFreq = 31.25*1e3; break; // 31.25 kHz
        case  5: m_intOscFreq = 125*1e3;   break; // 125 kHz
        case  6: m_intOscFreq = 250*1e3;   break; // 250 kHz
        case  7: m_intOscFreq = 500*1e3;   break; // 500 kHz
        case  8: m_intOscFreq = 250*1e3;   break; // 250 kHz
        case  9: m_intOscFreq = 500*1e3;   break; // 500 kHz
        case 10: m_intOscFreq = 500*1e3;   break; // 500 kHz
        case 11: m_intOscFreq = 1*1e6;     break; // 1 MHz
        case 12: m_intOscFreq = 2*1e6;     break; // 2 MHz
        case 13: m_intOscFreq = 4*1e6;     break; // 4 MHz (default)
        case 14:{                                 // 8 MHz or 32 MHz HF(see Section 5.2.2.1 “HFINTOSC”)
            double mult = m_multiplier;                                           // PLL enabled in cfg word?
            if( mult == 1 ) mult = getRegBitsBool( newOSCCON, m_SPLLEN ) ? 4 : 1; // PLL set by SPLLEN bit
            m_intOscFreq = 8*1e6*mult;
        } break;
        case 15: m_intOscFreq = 16*1e6;    break; // 16 MHz
    }
    uint8_t scs = getRegBitsVal( newOSCCON, m_SCS );
    m_cfgWordCtrl = (scs == 0);

    freqChanged();
}

bool PicIntOsc02::freqChanged()
{
    bool intOsc = !m_cfgWordCtrl || m_clkInIO; // Not controlled by CONFIG1 or controlled and set to INTOSC
    double freq = intOsc ? m_intOscFreq : m_mcu->component()->uiFreq();

    setClock( freq );
    return true;
}

// -------------------------------------------

PicIntOsc03::PicIntOsc03( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
}
PicIntOsc03::~PicIntOsc03(){}

void PicIntOsc03::initialize()
{
    m_intOscFreq = 4*1e6*m_multiplier;
    setClock( m_intOscFreq );
}

// -------------------------------------------

PicIntOsc04::PicIntOsc04( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
}
PicIntOsc04::~PicIntOsc04(){}

void PicIntOsc04::initialize()
{
    double freq = m_clkInIO ? 4*1e6 : m_mcu->component()->uiFreq();
    setClock( freq );
}

// -------------------------------------------

PicIntOsc18::PicIntOsc18( eMcu* mcu, QString name )
           : PicIntOsc( mcu, name )
{
    m_ircf   = 4;
    m_scs    = 0;
    m_pllen  = false;
    m_intsrc = false;
}
PicIntOsc18::~PicIntOsc18(){}

void PicIntOsc18::setup()
{
    m_SCS    = getRegBits("SCS0,SCS1", m_mcu );
    m_IRCF   = getRegBits("IRCF0,IRCF1,IRCF2", m_mcu );
    m_IOFS   = getRegBits("IOFS", m_mcu );
    m_OSTS   = getRegBits("OSTS", m_mcu );
    m_PLLEN  = getRegBits("PLLEN", m_mcu );
    m_INTSRC = getRegBits("INTSRC", m_mcu );
    m_T1OSCEN = getRegBits("T1OSCEN", m_mcu );

    watchRegNames( "OSCCON", R_READ, this, &PicIntOsc18::readOSCCON, m_mcu );
}

void PicIntOsc18::configureA( uint8_t newOSCCON )
{
    m_ircf = getRegBitsVal( newOSCCON, m_IRCF );
    m_scs  = getRegBitsVal( newOSCCON, m_SCS );

    if( m_scs == 1 && !getRegBitsBool( m_T1OSCEN ) ) m_scs = 0; // Timer1 oscillator must be enabled
    m_cfgWordCtrl = (m_scs == 0);

    freqChanged();
}

void PicIntOsc18::readOSCCON( uint8_t val ) // Status bits: oscillators are ready at once
{
    bool primary = m_scs == 0;
    bool intOsc  = m_scs > 1 || (primary && m_clkInIO);

    val &= ~(m_IOFS.mask | m_OSTS.mask);
    if( primary && !m_clkInIO )            val |= m_OSTS.mask;
    if( intOsc && (m_ircf || m_intsrc) )   val |= m_IOFS.mask;
    m_mcu->m_regOverride = val;
}

void PicIntOsc18::configureB( uint8_t newOSCTUNE )
{
    m_pllen  = getRegBitsBool( newOSCTUNE, m_PLLEN );
    m_intsrc = getRegBitsBool( newOSCTUNE, m_INTSRC );
    freqChanged();
}

bool PicIntOsc18::freqChanged()
{
    double freq = 0;
    if( m_scs == 1 ) freq = 32768;                      // Secondary: Timer1 oscillator
    else if( m_scs > 1 || m_clkInIO )                   // Internal oscillator block
    {
        if( m_ircf ) freq = 8*1e6/(1<<(7-m_ircf));      // 125 kHz to 8 MHz
        else         freq = m_intsrc ? 31250 : 31*1e3;
        if( m_scs == 0 && m_pllen && m_ircf > 5 ) freq *= 4; // PLL: 4 and 8 MHz, internal oscillator as primary
    }
    else freq = m_mcu->component()->uiFreq()*m_multiplier; // HSPLL: x4

    setClock( freq );
    return true;
}
